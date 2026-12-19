# Runny for Windows (native Win32 port)

A native Windows port of **Runny: Pixel Endless Runner** (Flutter/Flame, Android) in plain
C17 + Win32. No engine, no runtime, no DLLs to ship: the `.exe` only imports Windows system
libraries (user32, gdi32, winmm, dwmapi, shell32, ole32, kernel32) and links the C runtime
statically. The 10 sound effects are embedded in the executable.

Everything from the Android game is here: the procedural chunk generator with all 14 chunk
types, robots / drones / chargers, springs, floating platforms, crumbling bridges, coins,
combos, fever mode, near-miss bonuses, stomp chains, shield / magnet / rocket-dash power-ups,
day / sunset / night cycle, winter theme, daily missions, upgrades, lifetime stats and
milestone badges, and the 8-skin shop.

## Controls

| Action | Keyboard | Mouse |
|---|---|---|
| Start / jump / double jump | Space, Up, W | Left click |
| Slam (fast fall) | Down, S | Right click, or drag down |
| Pause / resume | Esc, P | `II` button |
| Fullscreen | F11, Alt+Enter | |

The game pauses by itself when the window loses focus, is minimised, or is being moved.

## Building

Requires Visual Studio 2022 (or its Build Tools) with the C++ workload.

```
build.bat          :: 64-bit  -> bin\x64\Runny.exe
build.bat x86      :: 32-bit  -> bin\x86\Runny.exe (for old/32-bit Windows)
```

Compiled with `/W4 /WX /sdl /GS /guard:cf /Qspectre`, linked with ASLR, DEP, CFG,
high-entropy VA and CET shadow-stack compatibility (x64) / SafeSEH (x86).

## Design notes

- **Rendering:** a 540-line software framebuffer (2 pixels per world unit; width follows the
  window aspect, 720 to 1280, letterboxed beyond that), drawn with integer-only nearest-
  neighbour blits and stretched to the window by GDI. Measured cost: about 0.8 ms per frame
  for render + present, so 60 fps leaves large headroom on low-end CPUs and integrated GPUs.
- **Pacing:** `DwmFlush` (compositor v-sync) with a timer fallback; the simulation runs in
  sub-steps of at most 1/120 s, so collisions stay reliable even at low frame rates.
- **Memory:** every game object lives in a fixed-size pool; nothing is allocated during play.
- **Audio:** WAVs are parsed with full bounds checks, converted to 16-bit mono 22.05 kHz and
  mixed by a small waveOut thread. Without an audio device the game runs silently.
- **Saves:** `%APPDATA%\Runny\runny.sav`, a small `key=value` file. Loading is size-capped and
  every value is range-checked; saving writes a temp file and atomically replaces the old one.
  Set `RUNNY_DATA_DIR` to use a different folder (handy for testing).
- **Hardening:** DLLs load from System32 only, the process terminates on heap corruption, and
  only the two fixed `https://` links from the original menu are ever opened.

Changes from the original: partial ground tiles are clipped instead of squashed, the menu
button reads "PRESS SPACE TO PLAY" and there is a controls hint line.

## License

GPL-3.0, like the original game by sidhant947 (https://github.com/sidhant947/Runny).
The sprites, sounds and gameplay design are from the original project.
