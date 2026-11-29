// AutoVoxEx - motor de afinacion automatica (monofonico, para voz).
//
//  1. Detector de tono YIN sobre la señal decimada (~24 kHz).
//  2. Cuantizador a la escala elegida (con histeresis para que no "salte" entre notas).
//  3. Cambio de tono por dos lecturas de una linea de retardo con fundido cruzado.
//     La ventana se ajusta a un multiplo del periodo de la voz, asi las dos lecturas
//     van en fase y el resultado suena limpio.
//  4. Aprendizaje de tonalidad: acumula las notas cantadas y estima tono y modo.
//
// Solo usa la libreria estandar de C++ (nada de JUCE).
#pragma once

#include "Effects.h"

#include <array>
#include <atomic>
#include <cmath>
#include <vector>

namespace avx
{
constexpr int kNumScales = 8;

// Mascara de grados permitidos (bit i = i semitonos sobre la tonica)
inline unsigned scaleMask (int idx) noexcept
{
    static constexpr unsigned masks[kNumScales] = {
        (1u << 0) | (1u << 2) | (1u << 3) | (1u << 5) | (1u << 7) | (1u << 8) | (1u << 10),   // 0 menor natural
        (1u << 0) | (1u << 2) | (1u << 4) | (1u << 5) | (1u << 7) | (1u << 9) | (1u << 11),   // 1 mayor
        (1u << 0) | (1u << 2) | (1u << 3) | (1u << 5) | (1u << 7) | (1u << 8) | (1u << 11),   // 2 menor armonica
        (1u << 0) | (1u << 1) | (1u << 3) | (1u << 5) | (1u << 7) | (1u << 8) | (1u << 10),   // 3 frigio
        (1u << 0) | (1u << 2) | (1u << 3) | (1u << 5) | (1u << 7) | (1u << 9) | (1u << 10),   // 4 dorico
        (1u << 0) | (1u << 3) | (1u << 5) | (1u << 7) | (1u << 10),                           // 5 pentatonica menor
        (1u << 0) | (1u << 2) | (1u << 4) | (1u << 7) | (1u << 9),                            // 6 pentatonica mayor
        0xFFFu                                                                                // 7 cromatica
    };
    if (idx < 0) idx = 0;
    if (idx >= kNumScales) idx = kNumScales - 1;
    return masks[idx];
}

class PitchCorrector
{
public:
    struct Params
    {
        int   keyRoot  = 0;        // 0 = C ... 11 = B
        int   scale    = 0;        // ver scaleMask()
        float retuneMs = 12.0f;    // 0 = instantaneo (efecto "hard tune")
        float amount   = 1.0f;     // 0..1
        float refHz    = 440.0f;
    };

    //--------------------------------------------------------------------------
    void prepare (double sr)
    {
        sampleRate = sr;
        decim = std::max (1, (int) std::lround (sr / 24000.0));
        srD   = sr / (double) decim;
        tauMin = std::max (2, (int) std::floor (srD / 950.0));
        tauMax = (int) std::ceil (srD / 65.0);
        lpA    = (float) (1.0 - std::exp (-2.0 * kPi * 2500.0 / sr));

        ring.assign ((size_t) kRingSize, 0.0f);
        frame.assign ((size_t) (kWinD + tauMax + 8), 0.0f);
        diff.assign ((size_t) (tauMax + 2), 0.0f);
        cmnd.assign ((size_t) (tauMax + 2), 0.0f);

        const int sz = nextPow2 ((int) (0.07 * sr) + 16);
        bufL.assign ((size_t) sz, 0.0f);
        bufR.assign ((size_t) sz, 0.0f);
        bufMask = sz - 1;

        wNom    = (float) (0.026 * sr);
        wMin    = (float) (0.012 * sr);
        wMax    = (float) (0.045 * sr);
        latency = (int) std::lround (0.5 * (double) wNom + (double) kMinDelay);

        voicedAtt = timeToCoeff (3.0, sr);
        voicedRel = timeToCoeff (15.0, sr);
        hopSeconds = (float) ((double) kHopD * (double) decim / sr);

        reset();
        setParams (params);
    }

    void reset()
    {
        std::fill (ring.begin(), ring.end(), 0.0f);
        std::fill (bufL.begin(), bufL.end(), 0.0f);
        std::fill (bufR.begin(), bufR.end(), 0.0f);
        lp1 = lp2 = 0.0f;
        decimCount = hopCount = 0;
        ringWrite = 0;
        wr = 0;

        W = wTarget = wNom;
        phase = 0.5f * W;
        corrSmooth = corrTarget = 0.0f;
        voicedGain = voicedTarget = 0.0f;

        voiced = false; hasLast = false; missCount = 0; pendCount = 0; medCount = 0; medPos = 0;
        curTarget = kNoTarget;
        detectedMidi.store (-1.0f);
        correctedMidi.store (-1.0f);
    }

    void setParams (const Params& p)
    {
        params = p;
        retuneK = timeToCoeff ((double) p.retuneMs, sampleRate);
    }

    // Latencia fija que hay que declarar al host
    int getLatencySamples() const noexcept { return latency; }

    //--------------------------------------------------------------------------
    void process (float* l, float* r, int n) noexcept
    {
        for (int i = 0; i < n; ++i)
        {
            const float inL = l[i], inR = r[i];

            pushDetectorSample (0.5f * (inL + inR));       // puede actualizar corrTarget / voicedTarget / wTarget

            corrSmooth += retuneK * (corrTarget - corrSmooth);
            const float ratio = std::exp2 (corrSmooth * (1.0f / 12.0f));

            voicedGain += (voicedTarget - voicedGain) * (voicedTarget > voicedGain ? voicedAtt : voicedRel);

            W += std::clamp (wTarget - W, -kWSlew, kWSlew);
            while (phase >= W) phase -= W;
            while (phase < 0.0f) phase += W;

            bufL[(size_t) wr] = inL;
            bufR[(size_t) wr] = inR;

            // Dos lecturas separadas media ventana; los pesos suman siempre 1
            const float d1 = phase;
            float d2 = d1 + 0.5f * W;
            if (d2 >= W) d2 -= W;
            const float s  = std::sin ((float) kPi * d1 / W);
            const float w1 = s * s, w2 = 1.0f - w1;

            const float shL = w1 * readCubic (bufL, bufMask, wr, d1 + kMinDelay) + w2 * readCubic (bufL, bufMask, wr, d2 + kMinDelay);
            const float shR = w1 * readCubic (bufR, bufMask, wr, d1 + kMinDelay) + w2 * readCubic (bufR, bufMask, wr, d2 + kMinDelay);

            // Camino sin cambio de tono (consonantes, silencios, cantidad = 0): solo retardo
            const float plainD = 0.5f * W + kMinDelay;
            const float plL = readCubic (bufL, bufMask, wr, plainD);
            const float plR = readCubic (bufR, bufMask, wr, plainD);

            l[i] = plL + voicedGain * (shL - plL);
            r[i] = plR + voicedGain * (shR - plR);

            float dp = 1.0f - ratio;                        // ratio > 1 sube el tono
            if (voicedTarget < 0.5f)
                dp += std::clamp (0.5f * W - phase, -kIdleDrift, kIdleDrift);
            phase += dp;

            wr = (wr + 1) & bufMask;
        }
    }

    //--------------------------------------------------------------------------
    // Telemetria para la interfaz (se puede leer desde cualquier hilo)
    float getDetectedMidi() const noexcept  { return detectedMidi.load (std::memory_order_relaxed); }   // -1 = sin voz
    float getCorrectedMidi() const noexcept { return correctedMidi.load (std::memory_order_relaxed); }

    // Aprendizaje de tonalidad
    void startLearning() noexcept
    {
        for (auto& h : hist) h.store (0.0f);
        learnedFrames.store (0.0f);
        learning.store (true);
    }
    void  stopLearning() noexcept        { learning.store (false); }
    bool  isLearning() const noexcept    { return learning.load(); }
    float getLearnedSeconds() const noexcept { return learnedFrames.load() * hopSeconds; }
    void  getHistogram (float* out12) const noexcept { for (int i = 0; i < 12; ++i) out12[i] = hist[(size_t) i].load(); }

    // Estima tonica y modo con los perfiles de Krumhansl-Schmuckler
    static bool estimateKey (const float* h, int& root, bool& minor, float& confidence)
    {
        static const double majorP[12] = { 6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88 };
        static const double minorP[12] = { 6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17 };

        double total = 0.0;
        for (int i = 0; i < 12; ++i) total += (double) h[i];
        if (total < 1.0) return false;

        const double meanH = total / 12.0;
        double bestCorr = -2.0;
        int bestRoot = 0;
        bool bestMinor = false;

        for (int r = 0; r < 12; ++r)
        {
            for (int mode = 0; mode < 2; ++mode)
            {
                const double* prof = mode == 0 ? majorP : minorP;
                double meanP = 0.0;
                for (int i = 0; i < 12; ++i) meanP += prof[i];
                meanP /= 12.0;

                double num = 0.0, dh = 0.0, dp = 0.0;
                for (int i = 0; i < 12; ++i)
                {
                    const double a = (double) h[(r + i) % 12] - meanH;
                    const double b = prof[i] - meanP;
                    num += a * b;
                    dh  += a * a;
                    dp  += b * b;
                }
                const double corr = (dh > 0.0 && dp > 0.0) ? num / std::sqrt (dh * dp) : 0.0;
                if (corr > bestCorr) { bestCorr = corr; bestRoot = r; bestMinor = (mode == 1); }
            }
        }

        root = bestRoot;
        minor = bestMinor;
        confidence = (float) bestCorr;
        return true;
    }

private:
    //--------------------------------------------------------------------------
    static constexpr int   kHopD = 128;            // salto del detector (muestras decimadas)
    static constexpr int   kWinD = 512;            // ventana de integracion de YIN
    static constexpr int   kRingSize = 4096;
    static constexpr int   kHoldFrames = 8;
    static constexpr int   kNoTarget = -1000;
    static constexpr float kMinDelay = 2.0f;
    static constexpr float kWSlew = 0.02f;
    static constexpr float kIdleDrift = 0.05f;
    static constexpr float kSilenceRms = 5.0e-4f;
    static constexpr float kYinThreshold = 0.15f;
    static constexpr float kYinFallback = 0.30f;

    void pushDetectorSample (float x) noexcept
    {
        lp1 += lpA * (x - lp1);
        lp2 += lpA * (lp1 - lp2);

        if (++decimCount >= decim)
        {
            decimCount = 0;
            ring[(size_t) ringWrite] = lp2;
            ringWrite = (ringWrite + 1) & (kRingSize - 1);

            if (++hopCount >= kHopD)
            {
                hopCount = 0;
                analyse();
            }
        }
    }

    void analyse() noexcept
    {
        const int need = kWinD + tauMax + 1;
        for (int i = 0; i < need; ++i)
            frame[(size_t) i] = ring[(size_t) ((ringWrite - need + i + kRingSize) & (kRingSize - 1))];

        double energy = 0.0;
        for (int i = 0; i < need; ++i) energy += (double) frame[(size_t) i] * (double) frame[(size_t) i];
        if ((float) std::sqrt (energy / (double) need) < kSilenceRms)
        {
            onDetection (false, 0.0f, 0.0f);
            return;
        }

        // Funcion de diferencia
        const float* x = frame.data();
        for (int tau = 1; tau <= tauMax; ++tau)
        {
            const float* y = x + tau;
            float sum = 0.0f;
            for (int j = 0; j < kWinD; ++j) { const float t = x[j] - y[j]; sum += t * t; }
            diff[(size_t) tau] = sum;
        }

        // Diferencia media acumulada normalizada
        cmnd[0] = 1.0f;
        float running = 0.0f;
        for (int tau = 1; tau <= tauMax; ++tau)
        {
            running += diff[(size_t) tau];
            cmnd[(size_t) tau] = running > 1.0e-12f ? diff[(size_t) tau] * (float) tau / running : 1.0f;
        }

        // Umbral absoluto: primer valle por debajo del umbral
        int found = -1;
        for (int tau = tauMin; tau < tauMax; ++tau)
        {
            if (cmnd[(size_t) tau] < kYinThreshold)
            {
                while (tau + 1 < tauMax && cmnd[(size_t) tau + 1] < cmnd[(size_t) tau]) ++tau;
                found = tau;
                break;
            }
        }

        if (found < 0)
        {
            int best = tauMin;
            for (int tau = tauMin + 1; tau < tauMax; ++tau)
                if (cmnd[(size_t) tau] < cmnd[(size_t) best]) best = tau;
            if (cmnd[(size_t) best] > kYinFallback) { onDetection (false, 0.0f, 0.0f); return; }
            found = best;
        }

        const float conf = 1.0f - cmnd[(size_t) found];

        // Interpolacion parabolica
        float tauF = (float) found;
        if (found > 1 && found < tauMax)
        {
            const float x0 = cmnd[(size_t) found - 1], x1 = cmnd[(size_t) found], x2 = cmnd[(size_t) found + 1];
            const float den = x0 + x2 - 2.0f * x1;
            if (std::abs (den) > 1.0e-9f) tauF += std::clamp (0.5f * (x0 - x2) / den, -1.0f, 1.0f);
        }

        const float f0 = (float) (srD / (double) tauF);
        if (f0 < 60.0f || f0 > 1000.0f) { onDetection (false, 0.0f, 0.0f); return; }

        onDetection (true, f0, conf);
    }

    int quantise (float midi) const noexcept
    {
        const unsigned mask = scaleMask (params.scale);
        const int base = (int) std::floor (midi);

        int best = kNoTarget;
        float bestDist = 1.0e9f;
        for (int n = base - 3; n <= base + 4; ++n)
        {
            const int deg = (((n - params.keyRoot) % 12) + 12) % 12;
            if (! (mask & (1u << deg))) continue;
            const float dist = std::abs (midi - (float) n);
            if (dist < bestDist) { bestDist = dist; best = n; }
        }

        // Histeresis: no cambiar de nota hasta que la voz este claramente mas cerca de la nueva
        if (curTarget != kNoTarget && best != curTarget)
        {
            const int deg = (((curTarget - params.keyRoot) % 12) + 12) % 12;
            if ((mask & (1u << deg)) && std::abs (midi - (float) curTarget) < bestDist + 0.3f)
                best = curTarget;
        }
        return best;
    }

    void onDetection (bool valid, float f0, float conf) noexcept
    {
        bool accepted = false;
        float midi = 0.0f;

        if (valid && conf >= 0.5f)
        {
            const float raw = 69.0f + 12.0f * std::log2 (f0 / params.refHz);

            // Rechazo de saltos de octava aislados: un salto grande debe repetirse 2 veces
            if (hasLast && std::abs (raw - lastMidi) > 6.0f)
            {
                if (pendCount > 0 && std::abs (raw - pendMidi) < 1.0f) { accepted = true; pendCount = 0; medCount = 0; }
                else                                                   { pendMidi = raw; pendCount = 1; }
            }
            else
            {
                accepted = true;
                pendCount = 0;
            }

            if (accepted)
            {
                med[(size_t) medPos] = raw;
                medPos = (medPos + 1) % 3;
                if (medCount < 3) ++medCount;

                if (medCount < 3) midi = raw;
                else
                {
                    const float a = med[0], b = med[1], c = med[2];
                    midi = std::max (std::min (a, b), std::min (std::max (a, b), c));    // mediana de 3
                }
            }
        }

        if (accepted)
        {
            lastMidi = midi;
            hasLast = true;
            missCount = 0;
            voiced = true;

            const int target = quantise (midi);
            curTarget = target;
            corrTarget = ((float) target - midi) * params.amount;
            voicedTarget = params.amount > 0.001f ? 1.0f : 0.0f;

            if (params.amount > 0.001f)
            {
                const float f = params.refHz * std::exp2 ((midi - 69.0f) / 12.0f);
                const float T0 = (float) sampleRate / f;
                const int cycles = std::max (1, (int) std::lround (wNom / (2.0f * T0)));
                wTarget = std::clamp (2.0f * (float) cycles * T0, wMin, wMax);
            }

            detectedMidi.store (midi, std::memory_order_relaxed);
            correctedMidi.store (midi + corrSmooth, std::memory_order_relaxed);

            if (learning.load (std::memory_order_relaxed) && conf > 0.8f)
            {
                const int pc = (((int) std::lround (midi)) % 12 + 12) % 12;
                hist[(size_t) pc].store (hist[(size_t) pc].load() + 1.0f);
                learnedFrames.store (learnedFrames.load() + 1.0f);
            }
        }
        else if (++missCount > kHoldFrames)
        {
            voiced = false;
            hasLast = false;
            pendCount = 0;
            medCount = 0;
            curTarget = kNoTarget;
            corrTarget = 0.0f;
            corrSmooth = 0.0f;
            voicedTarget = 0.0f;
            detectedMidi.store (-1.0f, std::memory_order_relaxed);
            correctedMidi.store (-1.0f, std::memory_order_relaxed);
        }
    }

    //--------------------------------------------------------------------------
    Params params;
    double sampleRate = 48000.0, srD = 24000.0;
    int decim = 2, tauMin = 25, tauMax = 370, latency = 0;
    float lpA = 0.3f, retuneK = 1.0f, voicedAtt = 0.1f, voicedRel = 0.01f, hopSeconds = 0.005f;

    // detector
    std::vector<float> ring, frame, diff, cmnd;
    float lp1 = 0.0f, lp2 = 0.0f;
    int ringWrite = 0, decimCount = 0, hopCount = 0;

    // estado del seguimiento de tono
    bool voiced = false, hasLast = false;
    int missCount = 0, pendCount = 0, medCount = 0, medPos = 0, curTarget = kNoTarget;
    float lastMidi = 0.0f, pendMidi = 0.0f;
    std::array<float, 3> med { { 0.0f, 0.0f, 0.0f } };
    float corrTarget = 0.0f, corrSmooth = 0.0f, voicedTarget = 0.0f, voicedGain = 0.0f;

    // cambio de tono
    std::vector<float> bufL, bufR;
    int bufMask = 0, wr = 0;
    float W = 1250.0f, wTarget = 1250.0f, wNom = 1250.0f, wMin = 600.0f, wMax = 2200.0f, phase = 625.0f;

    // telemetria + aprendizaje
    std::atomic<float> detectedMidi { -1.0f }, correctedMidi { -1.0f };
    std::atomic<bool>  learning { false };
    std::atomic<float> learnedFrames { 0.0f };
    std::array<std::atomic<float>, 12> hist {};
};

} // namespace avx
