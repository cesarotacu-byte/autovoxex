# AutoVoxEx

Cadena vocal automática para **reggaeton y trap**, en un solo plugin **VST3 de 64 bits para Windows** (pensado para FL Studio).

Voz → puerta de ruido → **afinación automática por escala** → de-esser → EQ de voz → compresor → calor (saturación) → doble de voz → eco sincronizado al tempo → reverb → salida.

## Dos versiones: DEMO y COMPLETA

| | Demo | Completa |
|---|---|---|
| Instalador | `AutoVoxEx-Demo-Setup.exe` | `AutoVoxEx-Setup.exe` |
| Nombre en FL Studio | AutoVoxEx Demo | AutoVoxEx |
| Funciones | todas | todas |
| Duración | **3 días** desde el primer uso; después da silencio y muestra un cartel con el botón *Comprar* | sin límite |

Se pueden tener instaladas las dos a la vez. Reinstalar la demo **no** reinicia los 3 días (la fecha se guarda firmada en un archivo y en el registro de Windows de ese usuario). Es una protección ligera, sin servidor: está pensada para frenar el uso casual, no para detener a alguien decidido.

### Antes de repartir la demo: pon tu enlace de compra
En `CMakeLists.txt`, cambia esta línea por el enlace de tu tienda (el botón *Comprar* de la demo abre esa dirección):

```cmake
set(AUTOVOXEX_BUY_URL "https://tu-tienda.example" CACHE STRING "...")
```

## Cómo se generan los instaladores

GitHub los compila solos cada vez que subes cambios al repositorio (pestaña **Actions**, tarda ~10-15 min):

- **Demo** → se guarda como archivo descargable en la ejecución de Actions y se publica en **Releases**.
- **Completa** → se guarda en la ejecución de Actions **solo si el repositorio es privado**. Si el repositorio es público, la versión completa no se guarda, para que nadie pueda descargarla gratis.

> **Para vender, haz el repositorio privado** (*Settings → General → Danger Zone → Change repository visibility*). Un repositorio público deja tu código a la vista de todos y cualquiera podría compilar la versión completa.
> En un repositorio privado, los *Releases* solo los ven tú y tus colaboradores: descarga la demo desde Actions y súbela a tu tienda o web para que la puedan bajar tus clientes.

## Instalar en FL Studio
1. Ejecuta el instalador (si SmartScreen avisa: *Más información → Ejecutar de todos modos*; es porque no está firmado digitalmente).
2. **Options → Manage plugins → Find installed plugins**.
3. Busca **AutoVoxEx** o **AutoVoxEx Demo** (Installed → Effects; si no sale, *Refresh* y marca "Verify plugins").
4. Cárgalo en una pista del **Mixer**, primer slot del inserto de tu voz.

### Alternativa: compilar en tu PC
Instala Visual Studio 2022 (o posterior) con *Desarrollo para el escritorio con C++*, **CMake** y **Git**, y haz doble clic en `build_windows.bat` (versión completa). Para la demo, añade `-DAUTOVOXEX_DEMO=ON` al configurar.

## Cómo usarlo (rápido)
1. Elige un **preset** arriba (*Reggaeton Limpio*, *Trap Melódico (Hard Tune)*, *Perreo Oscuro*, *Dembow Radio*, *Voz Natural*, *Ambiente Espacial*).
2. Indica la **tonalidad** de tu beat. Si no la sabes: reproduce la voz, pulsa **ESCUCHAR TONALIDAD**, deja sonar 10 s o más y pulsa **DETENER Y APLICAR**.
3. Ajusta **AFINACIÓN** (cuánto corrige) y **VELOCIDAD** (`HARD` = efecto trap robótico; 15–30 ms = natural).
4. Termina con **DOBLE**, **ECO** y **REVERB**. El eco sigue el BPM del proyecto.

## Cosas importantes
- **Latencia:** el afinador añade ~13 ms; el plugin se lo comunica a FL Studio, que lo compensa solo.
- **Solo voz sola (monofónica).** No sirve para acordes ni mezclas completas.
- Graba la voz **seca** (sin reverb ni eco previos) para mejores resultados.

## Para desarrolladores
- C++17 + [JUCE](https://juce.com) 8.0.17 (se descarga solo). Para **vender** hace falta una licencia comercial de JUCE (o publicar el código bajo AGPLv3).
- `Source/DSP/` no depende de JUCE. Tests: `g++ -std=c++17 -O2 -ISource Tests/dsp_tests.cpp -o tests && ./tests`.
- La lógica de la prueba está en `Source/Trial.h` (`kDays` cambia la duración).
