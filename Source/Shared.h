// AutoVoxEx - identificadores de parametros, nombres y presets (compartido por DSP e interfaz).
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>

namespace avx
{
// Texto con acentos (los .cpp estan en UTF-8)
inline juce::String T (const char* utf8) { return juce::String::fromUTF8 (utf8); }

namespace pid
{
inline constexpr const char* gate    = "gate";
inline constexpr const char* key     = "key";
inline constexpr const char* scale   = "scale";
inline constexpr const char* tune    = "tune";
inline constexpr const char* speed   = "speed";
inline constexpr const char* deess   = "deess";
inline constexpr const char* comp    = "comp";
inline constexpr const char* hpf     = "hpf";
inline constexpr const char* body    = "body";
inline constexpr const char* pres    = "presence";
inline constexpr const char* air     = "air";
inline constexpr const char* drive   = "drive";
inline constexpr const char* doubler = "doubler";
inline constexpr const char* echo    = "echo";
inline constexpr const char* echoDiv = "echodiv";
inline constexpr const char* echoFb  = "echofb";
inline constexpr const char* reverb  = "reverb";
inline constexpr const char* revSize = "revsize";
inline constexpr const char* revPre  = "revpre";
inline constexpr const char* out     = "out";
}

inline juce::StringArray keyNames()
{
    return { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
}

// El orden coincide con scaleMask() en PitchCorrector.h
inline juce::StringArray scaleNames()
{
    return { T ("Menor"), T ("Mayor"), T ("Menor armónica"), T ("Frigio"), T ("Dórico"),
             T ("Pent. menor"), T ("Pent. mayor"), T ("Cromática") };
}

inline juce::StringArray echoDivNames() { return { "1/4", "1/8", "1/8 .", "1/16", "1/4 ." }; }
inline constexpr float kEchoBeats[5] = { 1.0f, 0.5f, 0.75f, 0.25f, 1.5f };

//==============================================================================
//  Presets (no tocan la tonalidad: esa es de cada cancion)
struct Preset
{
    const char* name;
    float gate, tune, speed, deess, comp, hpf, body, pres, air, drive,
          doubler, echo, echoFb, reverb, revSize, revPre, out;
    int echoDiv;
};

inline const std::array<Preset, 6>& presets()
{
    static const std::array<Preset, 6> list = { {
        //  nombre                    gate  tune  speed deess comp  hpf  body pres air  drive dbl   echo  fb    rev   size  pre  out  div
        { "Reggaeton Limpio",         -60,  0.80f, 25,  0.50f, 0.45f, 90, 0.0f, 2.5f, 3.0f, 0.15f, 0.25f, 0.12f, 0.30f, 0.12f, 0.45f, 25, 0.0f, 2 },
        { "Trap Melódico (Hard Tune)", -55,  1.00f,  0,  0.60f, 0.55f,110,-1.0f, 3.0f, 4.0f, 0.20f, 0.35f, 0.20f, 0.40f, 0.20f, 0.60f, 40, 0.0f, 4 },
        { "Perreo Oscuro",            -55,  0.90f,  8,  0.45f, 0.65f,100, 2.0f, 1.5f, 1.0f, 0.45f, 0.30f, 0.15f, 0.35f, 0.18f, 0.70f, 30, 0.0f, 1 },
        { "Dembow Radio",             -60,  0.70f, 35,  0.55f, 0.60f, 80, 1.0f, 4.0f, 5.0f, 0.25f, 0.20f, 0.08f, 0.25f, 0.10f, 0.35f, 15, 0.0f, 1 },
        { "Voz Natural",              -70,  0.35f, 40,  0.40f, 0.30f, 80, 0.0f, 1.5f, 2.0f, 0.05f, 0.10f, 0.05f, 0.25f, 0.08f, 0.40f, 20, 0.0f, 1 },
        { "Ambiente Espacial",        -55,  1.00f,  4,  0.50f, 0.50f,110, 0.0f, 2.5f, 4.0f, 0.10f, 0.50f, 0.35f, 0.50f, 0.40f, 0.85f, 60, 0.0f, 4 },
    } };
    return list;
}

} // namespace avx
