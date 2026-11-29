// AutoVoxEx - utilidades DSP y efectos de la cadena vocal.
// Solo usa la libreria estandar de C++ (nada de JUCE) para poder probarlo aparte.
#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

namespace avx
{
constexpr double kPi = 3.14159265358979323846;

inline float dbToGain (float db) noexcept { return std::pow (10.0f, db * 0.05f); }
inline float gainToDb (float g) noexcept  { return 20.0f * std::log10 (std::max (g, 1.0e-9f)); }

// Coeficiente de suavizado de un polo (y += k * (objetivo - y))
inline float timeToCoeff (double ms, double sr) noexcept
{
    if (ms <= 0.0) return 1.0f;
    return (float) (1.0 - std::exp (-1.0 / (0.001 * ms * sr)));
}

// Coeficiente de caida (env *= k)
inline float decayCoeff (double ms, double sr) noexcept
{
    if (ms <= 0.0) return 0.0f;
    return (float) std::exp (-1.0 / (0.001 * ms * sr));
}

inline int nextPow2 (int v) noexcept
{
    int p = 1;
    while (p < v) p <<= 1;
    return p;
}

// Lectura de una linea de retardo. writeIdx = posicion donde se acaba de escribir
// la muestra actual (retardo 0).
inline float readLinear (const std::vector<float>& buf, int mask, int writeIdx, float delay) noexcept
{
    const int   di = (int) delay;
    const float fr = delay - (float) di;
    const float a  = buf[(size_t) ((writeIdx - di) & mask)];
    const float b  = buf[(size_t) ((writeIdx - di - 1) & mask)];
    return a + fr * (b - a);
}

// Interpolacion cubica (Catmull-Rom). Requiere delay >= 2.
inline float readCubic (const std::vector<float>& buf, int mask, int writeIdx, float delay) noexcept
{
    const int   di = (int) delay;
    const float t  = delay - (float) di;
    const float y0 = buf[(size_t) ((writeIdx - di + 1) & mask)];
    const float y1 = buf[(size_t) ((writeIdx - di)     & mask)];
    const float y2 = buf[(size_t) ((writeIdx - di - 1) & mask)];
    const float y3 = buf[(size_t) ((writeIdx - di - 2) & mask)];
    const float c1 = 0.5f * (y2 - y0);
    const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
    const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
    return ((c3 * t + c2) * t + c1) * t + y1;
}

//==============================================================================
class Smoother
{
public:
    void prepare (double sr, double ms) noexcept { coeff = timeToCoeff (ms, sr); }
    void reset (float v) noexcept               { current = target = v; }
    void setTarget (float t) noexcept           { target = t; }
    float next() noexcept                       { current += coeff * (target - current); return current; }
    float getCurrent() const noexcept           { return current; }
    float getTarget() const noexcept            { return target; }

private:
    float current = 0.0f, target = 0.0f, coeff = 1.0f;
};

//==============================================================================
//  Filtros biquad (formulas de R. Bristow-Johnson)
struct BiquadCoeffs { double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0; };

struct BiquadState
{
    double z1 = 0.0, z2 = 0.0;
    void reset() noexcept { z1 = z2 = 0.0; }
    inline float process (const BiquadCoeffs& c, float x) noexcept
    {
        const double in  = (double) x;
        const double out = c.b0 * in + z1;
        z1 = c.b1 * in - c.a1 * out + z2;
        z2 = c.b2 * in - c.a2 * out;
        return (float) out;
    }
};

inline BiquadCoeffs makeHighPass (double sr, double freq, double q = 0.70710678)
{
    freq = std::clamp (freq, 10.0, sr * 0.45);
    const double w0 = 2.0 * kPi * freq / sr, cw = std::cos (w0), alpha = std::sin (w0) / (2.0 * q);
    const double a0 = 1.0 + alpha;
    BiquadCoeffs c;
    c.b0 = (1.0 + cw) * 0.5 / a0;
    c.b1 = -(1.0 + cw) / a0;
    c.b2 = c.b0;
    c.a1 = -2.0 * cw / a0;
    c.a2 = (1.0 - alpha) / a0;
    return c;
}

inline BiquadCoeffs makeBandPass (double sr, double freq, double q)
{
    freq = std::clamp (freq, 10.0, sr * 0.45);
    const double w0 = 2.0 * kPi * freq / sr, cw = std::cos (w0), alpha = std::sin (w0) / (2.0 * q);
    const double a0 = 1.0 + alpha;
    BiquadCoeffs c;
    c.b0 = alpha / a0;
    c.b1 = 0.0;
    c.b2 = -alpha / a0;
    c.a1 = -2.0 * cw / a0;
    c.a2 = (1.0 - alpha) / a0;
    return c;
}

inline BiquadCoeffs makePeak (double sr, double freq, double q, double gainDb)
{
    freq = std::clamp (freq, 10.0, sr * 0.45);
    const double A = std::pow (10.0, gainDb / 40.0);
    const double w0 = 2.0 * kPi * freq / sr, cw = std::cos (w0), alpha = std::sin (w0) / (2.0 * q);
    const double a0 = 1.0 + alpha / A;
    BiquadCoeffs c;
    c.b0 = (1.0 + alpha * A) / a0;
    c.b1 = -2.0 * cw / a0;
    c.b2 = (1.0 - alpha * A) / a0;
    c.a1 = -2.0 * cw / a0;
    c.a2 = (1.0 - alpha / A) / a0;
    return c;
}

inline BiquadCoeffs makeHighShelf (double sr, double freq, double gainDb)
{
    freq = std::clamp (freq, 10.0, sr * 0.45);
    const double A = std::pow (10.0, gainDb / 40.0);
    const double w0 = 2.0 * kPi * freq / sr, cw = std::cos (w0), sw = std::sin (w0);
    const double alpha = sw / std::sqrt (2.0);                 // pendiente S = 1
    const double tsa = 2.0 * std::sqrt (A) * alpha;
    const double a0 = (A + 1.0) - (A - 1.0) * cw + tsa;
    BiquadCoeffs c;
    c.b0 = A * ((A + 1.0) + (A - 1.0) * cw + tsa) / a0;
    c.b1 = -2.0 * A * ((A - 1.0) + (A + 1.0) * cw) / a0;
    c.b2 = A * ((A + 1.0) + (A - 1.0) * cw - tsa) / a0;
    c.a1 = 2.0 * ((A - 1.0) - (A + 1.0) * cw) / a0;
    c.a2 = ((A + 1.0) - (A - 1.0) * cw - tsa) / a0;
    return c;
}

//==============================================================================
//  Puerta de ruido (stereo enlazada)
class NoiseGate
{
public:
    void prepare (double sr)
    {
        envDecay    = decayCoeff (15.0, sr);
        attackK     = timeToCoeff (1.0, sr);
        releaseK    = timeToCoeff (70.0, sr);
        holdSamples = (int) (0.08 * sr);
        reset();
    }

    void reset() noexcept { env = 0.0f; gain = 1.0f; hold = 0; open = true; }

    void setThresholdDb (float db) noexcept
    {
        enabled  = db > -79.5f;
        openThr  = dbToGain (db);
        closeThr = dbToGain (db - 4.0f);
    }

    void process (float* l, float* r, int n) noexcept
    {
        for (int i = 0; i < n; ++i)
        {
            if (enabled)
            {
                const float a = std::max (std::abs (l[i]), std::abs (r[i]));
                env = std::max (a, env * envDecay);

                if (env > openThr)       { open = true; hold = holdSamples; }
                else if (env < closeThr) { if (hold > 0) --hold; else open = false; }
            }
            else
                open = true;

            const float target = open ? 1.0f : kFloorGain;
            gain += (target - gain) * (target > gain ? attackK : releaseK);
            l[i] *= gain;
            r[i] *= gain;
        }
    }

private:
    static constexpr float kFloorGain = 0.0158f;     // -36 dB
    float envDecay = 0.99f, attackK = 0.1f, releaseK = 0.001f;
    float env = 0.0f, gain = 1.0f, openThr = 0.0f, closeThr = 0.0f;
    int holdSamples = 3000, hold = 0;
    bool open = true, enabled = false;
};

//==============================================================================
//  De-esser: compara la energia de la banda de sibilantes con la total
class DeEsser
{
public:
    void prepare (double sr)
    {
        bp     = makeBandPass (sr, 6500.0, 1.1);
        decay  = decayCoeff (30.0, sr);
        attK   = timeToCoeff (0.4, sr);
        relK   = timeToCoeff (25.0, sr);
        reset();
    }

    void reset() noexcept { st[0].reset(); st[1].reset(); bandEnv = fullEnv = 0.0f; g = 1.0f; }
    void setAmount (float a) noexcept { amount = std::clamp (a, 0.0f, 1.0f); }

    void process (float* l, float* r, int n) noexcept
    {
        if (amount < 0.001f && g > 0.9999f)
            return;

        for (int i = 0; i < n; ++i)
        {
            const float bl = st[0].process (bp, l[i]);
            const float br = st[1].process (bp, r[i]);

            bandEnv = std::max (0.5f * (std::abs (bl) + std::abs (br)), bandEnv * decay);
            fullEnv = std::max (0.5f * (std::abs (l[i]) + std::abs (r[i])), fullEnv * decay);

            const float ratio  = fullEnv > 1.0e-5f ? bandEnv / fullEnv : 0.0f;
            const float over   = std::clamp ((ratio - 0.35f) / 0.4f, 0.0f, 1.0f);
            const float target = 1.0f - 0.8f * amount * over;
            g += (target - g) * (target < g ? attK : relK);

            l[i] -= (1.0f - g) * bl;
            r[i] -= (1.0f - g) * br;
        }
    }

private:
    BiquadCoeffs bp;
    BiquadState st[2];
    float decay = 0.99f, attK = 0.1f, relK = 0.001f;
    float bandEnv = 0.0f, fullEnv = 0.0f, g = 1.0f, amount = 0.0f;
};

//==============================================================================
//  EQ de voz: corte de graves + cuerpo (220 Hz) + presencia (3.2 kHz) + aire (10 kHz)
class VocalEQ
{
public:
    void prepare (double sr)
    {
        sampleRate = sr;
        lastHpf = lastBody = lastPres = lastAir = 1.0e9f;
        for (auto& ch : st) for (auto& s : ch) s.reset();
    }

    void set (float hpfHz, float bodyDb, float presDb, float airDb)
    {
        if (hpfHz  != lastHpf)  { cHpf  = makeHighPass (sampleRate, hpfHz);                  lastHpf  = hpfHz; }
        if (bodyDb != lastBody) { cBody = makePeak (sampleRate, 220.0, 0.9, bodyDb);         lastBody = bodyDb; }
        if (presDb != lastPres) { cPres = makePeak (sampleRate, 3200.0, 0.9, presDb);        lastPres = presDb; }
        if (airDb  != lastAir)  { cAir  = makeHighShelf (sampleRate, 10000.0, airDb);        lastAir  = airDb; }
    }

    void process (float* l, float* r, int n) noexcept
    {
        for (int i = 0; i < n; ++i)
        {
            float x = l[i], y = r[i];
            x = st[0][0].process (cHpf,  x);  y = st[1][0].process (cHpf,  y);
            x = st[0][1].process (cBody, x);  y = st[1][1].process (cBody, y);
            x = st[0][2].process (cPres, x);  y = st[1][2].process (cPres, y);
            x = st[0][3].process (cAir,  x);  y = st[1][3].process (cAir,  y);
            l[i] = x;
            r[i] = y;
        }
    }

private:
    double sampleRate = 48000.0;
    BiquadCoeffs cHpf, cBody, cPres, cAir;
    BiquadState st[2][4];
    float lastHpf = 1.0e9f, lastBody = 1.0e9f, lastPres = 1.0e9f, lastAir = 1.0e9f;
};

//==============================================================================
//  Compresor de voz con un solo mando (0..1): umbral, ratio y make-up salen del mando
class Compressor
{
public:
    void prepare (double sr)
    {
        atk = decayCoeff (3.0, sr);
        rel = decayCoeff (90.0, sr);
        reset();
    }

    void reset() noexcept { grState = 0.0f; lastGR = 0.0f; }

    void setAmount (float a) noexcept
    {
        a = std::clamp (a, 0.0f, 1.0f);
        thresholdDb = -6.0f - 24.0f * a;
        ratio       = 1.0f + 4.5f * a;
        makeupDb    = 0.5f * (-thresholdDb) * (1.0f - 1.0f / ratio);
        active      = a > 0.001f;
    }

    float getGainReductionDb() const noexcept { return lastGR; }      // positivo = reduccion

    void process (float* l, float* r, int n) noexcept
    {
        if (! active) { grState = 0.0f; lastGR = 0.0f; return; }

        constexpr float knee = 8.0f;
        float maxGr = 0.0f;

        for (int i = 0; i < n; ++i)
        {
            const float level   = std::max (std::abs (l[i]), std::abs (r[i]));
            const float levelDb = 20.0f * std::log10 (level + 1.0e-9f);
            const float over    = levelDb - thresholdDb;

            float gr;                                   // dB (<= 0)
            if (2.0f * over < -knee)                gr = 0.0f;
            else if (2.0f * std::abs (over) <= knee) { const float t = over + knee * 0.5f; gr = (1.0f / ratio - 1.0f) * t * t / (2.0f * knee); }
            else                                     gr = (1.0f / ratio - 1.0f) * over;

            if (gr < grState) grState = atk * grState + (1.0f - atk) * gr;
            else              grState = rel * grState + (1.0f - rel) * gr;

            maxGr = std::min (maxGr, grState);
            const float gain = dbToGain (grState + makeupDb);
            l[i] *= gain;
            r[i] *= gain;
        }
        lastGR = -maxGr;
    }

private:
    float atk = 0.99f, rel = 0.999f, grState = 0.0f, lastGR = 0.0f;
    float thresholdDb = 0.0f, ratio = 1.0f, makeupDb = 0.0f;
    bool active = false;
};

//==============================================================================
//  Saturacion suave (tanh) con nivel compensado
class Saturator
{
public:
    void prepare (double sr) { drive.prepare (sr, 30.0); drive.reset (0.0f); }
    void setDrive (float d) noexcept { drive.setTarget (std::clamp (d, 0.0f, 1.0f)); }

    void process (float* l, float* r, int n) noexcept
    {
        for (int i = 0; i < n; ++i)
        {
            const float d = drive.next();
            if (d < 0.0005f) continue;

            const float g    = 1.0f + 7.0f * d * d;
            const float wet  = std::min (1.0f, d * 2.0f);
            const float norm = kRef / std::tanh (g * kRef);

            l[i] = l[i] * (1.0f - wet) + wet * norm * std::tanh (g * l[i]);
            r[i] = r[i] * (1.0f - wet) + wet * norm * std::tanh (g * r[i]);
        }
    }

private:
    static constexpr float kRef = 0.3f;
    Smoother drive;
};

//==============================================================================
//  Doblaje de voz: dos retardos cortos modulados que se abren a izquierda y derecha
class Doubler
{
public:
    void prepare (double sr)
    {
        sampleRate = sr;
        const int size = nextPow2 ((int) (0.1 * sr) + 8);
        buf.assign ((size_t) size, 0.0f);
        mask = size - 1;
        w = 0;
        hpA = (float) (1.0 - std::exp (-2.0 * kPi * 200.0 / sr));
        hpState = 0.0f;
        ph1 = 0.0;
        ph2 = 0.37;
        inc1 = 0.31 / sr;
        inc2 = 0.23 / sr;
        amt.prepare (sr, 30.0);
        amt.reset (0.0f);
    }

    void setAmount (float a) noexcept { amt.setTarget (std::clamp (a, 0.0f, 1.0f)); }

    void process (float* l, float* r, int n) noexcept
    {
        const float sr = (float) sampleRate;
        for (int i = 0; i < n; ++i)
        {
            const float mono = 0.5f * (l[i] + r[i]);
            hpState += hpA * (mono - hpState);
            buf[(size_t) w] = mono - hpState;

            const float a = amt.next();
            if (a > 0.0005f)
            {
                const float d1 = (0.019f + 0.0016f * (float) std::sin (2.0 * kPi * ph1)) * sr;
                const float d2 = (0.027f + 0.0020f * (float) std::sin (2.0 * kPi * ph2)) * sr;
                const float v1 = readLinear (buf, mask, w, d1);
                const float v2 = readLinear (buf, mask, w, d2);
                l[i] += a * 0.8f * (v1 + 0.25f * v2);
                r[i] += a * 0.8f * (v2 + 0.25f * v1);
            }

            ph1 += inc1; if (ph1 >= 1.0) ph1 -= 1.0;
            ph2 += inc2; if (ph2 >= 1.0) ph2 -= 1.0;
            w = (w + 1) & mask;
        }
    }

private:
    double sampleRate = 48000.0, ph1 = 0.0, ph2 = 0.0, inc1 = 0.0, inc2 = 0.0;
    std::vector<float> buf;
    int mask = 0, w = 0;
    float hpA = 0.0f, hpState = 0.0f;
    Smoother amt;
};

//==============================================================================
//  Eco ping-pong sincronizado al tempo, con filtro en las repeticiones
class PingPongDelay
{
public:
    void prepare (double sr)
    {
        sampleRate = sr;
        const int size = nextPow2 ((int) (4.0 * sr) + 16);
        bufL.assign ((size_t) size, 0.0f);
        bufR.assign ((size_t) size, 0.0f);
        mask = size - 1;
        maxDelay = (float) (size - 16);
        lpA = (float) (1.0 - std::exp (-2.0 * kPi * 4500.0 / sr));
        hpA = (float) (1.0 - std::exp (-2.0 * kPi * 180.0 / sr));
        timeK = timeToCoeff (80.0, sr);
        mixS.prepare (sr, 30.0);
        reset();
    }

    void reset() noexcept
    {
        std::fill (bufL.begin(), bufL.end(), 0.0f);
        std::fill (bufR.begin(), bufR.end(), 0.0f);
        w = 0;
        delaySmooth = -1.0f;
        lpL = lpR = hpL = hpR = 0.0f;
        mixS.reset (0.0f);
    }

    void setParams (float mix, float delaySamples, float feedback) noexcept
    {
        mixS.setTarget (std::clamp (mix, 0.0f, 1.0f));
        delayTarget = std::clamp (delaySamples, 64.0f, maxDelay);
        fb = std::clamp (feedback, 0.0f, 0.92f);
    }

    void process (float* l, float* r, int n) noexcept
    {
        if (delaySmooth < 0.0f) delaySmooth = delayTarget;

        for (int i = 0; i < n; ++i)
        {
            delaySmooth += timeK * (delayTarget - delaySmooth);

            const float outL = readLinear (bufL, mask, w, delaySmooth);
            const float outR = readLinear (bufR, mask, w, delaySmooth);

            // las repeticiones pierden graves y agudos para quedarse "detras" de la voz
            lpL += lpA * (outL - lpL);  hpL += hpA * (lpL - hpL);  const float fL = lpL - hpL;
            lpR += lpA * (outR - lpR);  hpR += hpA * (lpR - hpR);  const float fR = lpR - hpR;

            const float in = 0.5f * (l[i] + r[i]);
            bufL[(size_t) w] = in + fb * fR;
            bufR[(size_t) w] = fb * fL;

            const float m = mixS.next();
            l[i] += m * outL;
            r[i] += m * outR;

            w = (w + 1) & mask;
        }
    }

private:
    double sampleRate = 48000.0;
    std::vector<float> bufL, bufR;
    int mask = 0, w = 0;
    float maxDelay = 1000.0f, delayTarget = 1000.0f, delaySmooth = -1.0f, timeK = 0.001f;
    float fb = 0.3f, lpA = 0.5f, hpA = 0.01f, lpL = 0.0f, lpR = 0.0f, hpL = 0.0f, hpR = 0.0f;
    Smoother mixS;
};

//==============================================================================
//  Retardo fijo en muestras (pre-delay de la reverb)
class FixedDelay
{
public:
    void prepare (int maxSamples)
    {
        const int size = nextPow2 (maxSamples + 4);
        buf.assign ((size_t) size, 0.0f);
        mask = size - 1;
        w = 0;
        delay = 0;
    }

    void reset() noexcept { std::fill (buf.begin(), buf.end(), 0.0f); w = 0; }
    void setDelay (int d) noexcept { delay = std::clamp (d, 0, mask - 1); }

    float process (float x) noexcept
    {
        buf[(size_t) w] = x;
        const float y = buf[(size_t) ((w - delay) & mask)];
        w = (w + 1) & mask;
        return y;
    }

private:
    std::vector<float> buf;
    int mask = 0, w = 0, delay = 0;
};

} // namespace avx
