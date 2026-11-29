# AutoVoxEx

Cadena vocal automática para **reggaeton y trap**, en un solo plugin **VST3 de 64 bits para Windows** (pensado para FL Studio).

Voz → puerta de ruido → **afinación automática por escala** → de-esser → EQ de voz → compresor → calor (saturación) → doble de voz → eco sincronizado al tempo → reverb → salida.

## Conseguir el instalador (AutoVoxEx-Setup.exe)

No hace falta instalar Visual Studio ni nada: GitHub lo compila por ti.

1. Crea una cuenta gratis en <https://github.com> y un **repositorio nuevo** (público).
2. En el repositorio pulsa **Add file → Upload files** y arrastra **todo el contenido** de esta carpeta (incluida la carpeta `.github`). Pulsa **Commit changes**.
3. Espera unos 10-15 minutos (pestaña **Actions**: círculo amarillo = compilando, tic verde = listo).
4. En la página principal del repositorio, a la derecha, entra en **Releases** → descarga **AutoVoxEx-Setup.exe**.
5. Ejecútalo (si Windows SmartScreen avisa: *Más información → Ejecutar de todos modos*; es porque el instalador no está firmado digitalmente).

El instalador copia el plugin a `C:\Program Files\Common Files\VST3`. Para quitarlo: *Configuración → Aplicaciones → AutoVoxEx → Desinstalar*.

### FL Studio
1. **Options → Manage plugins → Find installed plugins**.
2. Busca **AutoVoxEx** (Installed → Effects; si no sale, *Refresh* y marca "Verify plugins").
3. Cárgalo en una pista del **Mixer**, primer slot del inserto de tu voz.

### Alternativa: compilar en tu PC
Instala Visual Studio 2022 (o posterior) con *Desarrollo para el escritorio con C++*, **CMake** y **Git**, y haz doble clic en `build_windows.bat`.

## Cómo usarlo (rápido)
1. Elige un **preset** arriba (*Reggaeton Limpio*, *Trap Melódico (Hard Tune)*, *Perreo Oscuro*, *Dembow Radio*, *Voz Natural*, *Ambiente Espacial*).
2. Indica la **tonalidad** de tu beat. Si no la sabes: reproduce la voz, pulsa **ESCUCHAR TONALIDAD**, deja sonar 10 s o más y pulsa **DETENER Y APLICAR**.
3. Ajusta **AFINACIÓN** (cuánto corrige) y **VELOCIDAD** (`HARD` = efecto trap robótico; 15–30 ms = natural).
4. Termina con **DOBLE**, **ECO** y **REVERB**. El eco sigue el BPM del proyecto.

El visor muestra la voz original (cian) y la corregida (magenta) sobre las notas de tu escala.

## Cosas importantes
- **Latencia:** el afinador añade ~13 ms; el plugin se lo comunica a FL Studio, que lo compensa solo.
- **Solo voz sola (monofónica).** No sirve para acordes ni mezclas completas.
- Graba la voz **seca** (sin reverb ni eco previos) para mejores resultados.
- Los presets no cambian la tonalidad: esa es de cada canción.

## Para desarrolladores
- C++17 + [JUCE](https://juce.com) 8.0.17 (se descarga solo). Si vas a **vender** el plugin, revisa la licencia comercial de JUCE.
- `Source/DSP/` no depende de JUCE. Tests: `g++ -std=c++17 -O2 -ISource Tests/dsp_tests.cpp -o tests && ./tests`.
