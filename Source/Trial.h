// AutoVoxEx - prueba gratuita de 3 dias (solo se usa en la version DEMO).
//
//  - La primera vez que se carga el plugin se guarda la fecha de inicio.
//  - Se guarda firmada en un archivo (y, en Windows, tambien en el registro de usuario),
//    asi que reinstalar o borrar solo uno de los dos sitios no reinicia la prueba.
//  - Si los datos estan manipulados o el reloj del sistema se retrasa, la prueba se da por terminada.
//
//  Limite honesto: esto es una proteccion ligera, sin servidor. Alguien con ganas puede saltarsela
//  (borrando archivo y registro a la vez). Para una demo de plugin es lo habitual.
#pragma once

#include <juce_core/juce_core.h>
#include <atomic>
#include <cstdint>
#include <string>

#ifndef AUTOVOXEX_DEMO
 #define AUTOVOXEX_DEMO 0
#endif

#ifndef AUTOVOXEX_BUY_URL
 #define AUTOVOXEX_BUY_URL "https://tu-tienda.example"
#endif

namespace avx
{
class Trial
{
public:
    static constexpr int kDays = 3;
    static constexpr juce::int64 kDurationMs   = (juce::int64) kDays * 24 * 60 * 60 * 1000;
    static constexpr juce::int64 kClockSlackMs = 2LL * 60 * 60 * 1000;       // tolerancia de ajustes de reloj
    static constexpr juce::int64 kWriteEveryMs = 10LL * 60 * 1000;

    explicit Trial (juce::File storageFile, bool useWindowsRegistry = false)
        : file (std::move (storageFile)), useRegistry (useWindowsRegistry)
    {
        refresh (juce::Time::currentTimeMillis());
    }

    // Instancia real del plugin
    static Trial& get()
    {
       #if JUCE_WINDOWS
        constexpr bool registry = true;
       #else
        constexpr bool registry = false;
       #endif
        static Trial instance (juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                                   .getChildFile ("AutoVoxEx").getChildFile ("avxd.dat"),
                               registry);
        return instance;
    }

    //--------------------------------------------------------------------------
    // Baratas y seguras desde el hilo de audio (no tocan disco)
    bool isExpired() const noexcept { return isExpiredAt (juce::Time::currentTimeMillis()); }

    bool isExpiredAt (juce::int64 now) const noexcept
    {
        if (tampered.load()) return true;

        const auto first = firstRun.load();
        if (first <= 0) return true;
        if (now < lastSeen.load() - kClockSlackMs) return true;             // reloj retrasado
        return now - first >= kDurationMs;
    }

    juce::int64 getRemainingMs() const noexcept { return getRemainingMsAt (juce::Time::currentTimeMillis()); }

    juce::int64 getRemainingMsAt (juce::int64 now) const noexcept
    {
        if (isExpiredAt (now)) return 0;
        return juce::jmax<juce::int64> (0, kDurationMs - (now - firstRun.load()));
    }

    //--------------------------------------------------------------------------
    // Accede a disco: solo desde el hilo de mensajes
    void refresh (juce::int64 now)
    {
        const juce::String fileText = file.existsAsFile() ? file.loadFileAsString().trim() : juce::String();
        juce::String regText;
       #if JUCE_WINDOWS
        if (useRegistry) regText = juce::WindowsRegistry::getValue (kRegistryValue).trim();
       #endif

        juce::int64 fa = 0, la = 0, fb = 0, lb = 0;
        const bool okFile = parse (fileText, fa, la);
        const bool okReg  = parse (regText, fb, lb);

        juce::int64 first = now, last = now;
        bool mustWrite = false;

        if (okFile || okReg)
        {
            first = (okFile && okReg) ? juce::jmin (fa, fb) : (okFile ? fa : fb);
            last  = (okFile && okReg) ? juce::jmax (la, lb) : (okFile ? la : lb);
            mustWrite = ! okFile || (useRegistry && ! okReg);               // reparar el que falte o este alterado
        }
        else if (fileText.isNotEmpty() || regText.isNotEmpty())
        {
            tampered.store (true);                                          // hay datos, pero alterados
            return;
        }
        else
            mustWrite = true;                                               // primera ejecucion

        last = juce::jmax (last, now);                                      // si el reloj retrocede, "last" se mantiene

        firstRun.store (first);
        lastSeen.store (last);

        if (mustWrite || now - lastWritten >= kWriteEveryMs)
        {
            write (first, last);
            lastWritten = now;
        }
    }

    //--------------------------------------------------------------------------
    static juce::String makeRecord (juce::int64 first, juce::int64 last)
    {
        return "AVXD1:" + juce::String (first) + ":" + juce::String (last) + ":" + sign (first, last);
    }

    static juce::String formatRemaining (juce::int64 ms)
    {
        const juce::int64 mins = (ms + 59999) / 60000;                      // redondea hacia arriba
        const juce::int64 d = mins / 1440, h = (mins % 1440) / 60, m = mins % 60;

        if (d > 0) return juce::String (d) + " d " + juce::String (h) + " h";
        if (h > 0) return juce::String (h) + " h " + juce::String (m) + " min";
        return juce::String (juce::jmax<juce::int64> (1, m)) + " min";
    }

private:
    static constexpr const char* kRegistryValue = "HKEY_CURRENT_USER\\Software\\AutoVoxEx\\Demo\\t";

    static juce::String sign (juce::int64 first, juce::int64 last)
    {
        const std::string s = "avx-demo-v1|" + std::to_string ((long long) first) + "|"
                              + std::to_string ((long long) last) + "|k7Qz";
        std::uint64_t h = 1469598103934665603ULL;                           // FNV-1a
        for (unsigned char c : s) { h ^= c; h *= 1099511628211ULL; }
        return juce::String::toHexString ((juce::int64) h);
    }

    static bool parse (const juce::String& text, juce::int64& first, juce::int64& last)
    {
        if (text.isEmpty()) return false;

        const auto t = juce::StringArray::fromTokens (text, ":", "");
        if (t.size() != 4 || t[0] != "AVXD1") return false;

        const juce::int64 f = t[1].getLargeIntValue();
        const juce::int64 l = t[2].getLargeIntValue();
        if (f <= 0 || l < f || t[3] != sign (f, l)) return false;

        first = f;
        last = l;
        return true;
    }

    void write (juce::int64 first, juce::int64 last) const
    {
        const auto record = makeRecord (first, last);
        file.getParentDirectory().createDirectory();
        file.replaceWithText (record);
       #if JUCE_WINDOWS
        if (useRegistry) juce::WindowsRegistry::setValue (kRegistryValue, record);
       #endif
    }

    juce::File file;
    bool useRegistry = false;
    std::atomic<juce::int64> firstRun { 0 }, lastSeen { 0 };
    std::atomic<bool> tampered { false };
    juce::int64 lastWritten = 0;
};

} // namespace avx
