# Runny for Windows (native Win32 port)

A native Windows port of **Runny: Pixel Endless Runner** (Flutter/Flame, Android) in plain
C17 + Win32. No engine, no runtime, no DLLs to ship: the `.exe` only imports Windows system
libraries (user32, gdi32, winmm, dwmapi, shell32, ole32, kernel32) and links the C runtime
statically. All sound is synthesized at startup, so there are no audio files at all.

This tracks the 1.2.0 update of the Android game, with these Windows-only differences: the
title stays "Runny", the game keeps the original running and jumping (no free flight) and adds a
third (triple) jump, and there are two modes, switched in the shop:

- **Classic mode** (default): the original 16x16 runner and skins, no escort.
- **Princess mode** (bought once for 5000 coins in the shop): the princess with the Royal
  Wardrobe skins, and the "Royal Escort" upgrade (2 levels; upstream has 4) adds a compact,
  3/4-size escort: level 1 a horse and carriage (the horse collects coins and absorbs one hit),
  level 2 a royal guard who blocks hazards that hit it head-on.

Everything else from the Android game is here too: the procedural chunk generator with all 17
chunk types (including the flutter / jelly passes and sky ribbon), robots / drones / chargers,
coins, combos, fever mode, near-miss bonuses, shield / magnet / rocket-dash power-ups, the
day / sunset / night cycle with the castle backdrop, winter theme, daily missions, upgrades,
lifetime stats and milestone badges, and the 8-outfit Royal Wardrobe.

Every sky change (day, sunset, night: every 25 seconds) starts a new level, shown in the
banner ("SUNSET! LEVEL 2"). Each level raises the normal running speed by 15 % (compounding,
eased in over about a second), up to level 11 (about 4x the starting speed), where it stays
so that collisions stay exact. The rocket dash power-up lasts 6 seconds. Sound is classic
8-bit chip sound with one original looping chiptune; music and effects each have an on/off
switch and a volume slider (defaults: music 30 %, effects 50 %).

## Controls

| Action | Keyboard (default) | Gamepad (default) | Mouse |
|---|---|---|---|
| Start / jump / double jump / triple jump | Space, Up | A, D-pad up | Left click |
| Slam (fast fall) | Down, S | D-pad down, B | Right click, or drag down |
| Pause / resume | P (Esc always) | Start | `II` button |
| Fullscreen | F11, Alt+Enter | | |

Jump, slam and pause can be rebound under **OPTIONS → CONTROLS**: each has two keyboard and
two gamepad slots. Click a slot and press the new key or button (Del clears the slot, Esc
cancels); a key or button moves to its new slot if it was bound elsewhere. Esc, Enter and
F11 are fixed. The bindings are stored in the save file.

Gamepads: Xbox and other XInput pads are read through `xinput1_4.dll` (loaded from System32
at runtime, so there is no extra dependency); any other joystick through the winmm
joystick API, with its first ten buttons named like an Xbox pad (A, B, X, Y, LB, RB, BACK,
START, L3, R3), the hat as the d-pad and the X / Y axes as the left stick.

All menus work with a gamepad too: the d-pad or left stick moves a gold highlight between the
buttons (holding it repeats), A presses the highlighted button, and B or Start goes back
(closes a panel, resumes from pause, leaves the game-over screen). On a highlighted volume
slider, left / right change the volume in 5 % steps and A switches it on or off. These menu
buttons are fixed; the rebindable buttons apply while playing. The highlight only shows
while the gamepad is the device used last.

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
- **Audio:** `src/audio.c` contains a tiny chip-style synthesizer (pulse waves with 50 / 25 /
  12.5 % duty, a 4-bit stepped triangle and LFSR noise, with pitch and volume updated in
  60 Hz steps like an old console sound chip). At startup it renders the ten sound effects;
  the audio thread then renders a 96 s looping chiptune in five sections (intro, theme,
  B section, breakdown, reprise with an echo lead) at 22.05 kHz into 4.2 MB, in about 0.1 s.
  The same thread mixes everything at 44.1 kHz for waveOut. Music pauses with the game
  and while the window is in the background. Without an audio device the game runs silently.
- **Saves:** `%APPDATA%\Runny\runny.sav`, a small `key=value` file. Loading is size-capped and
  every value is range-checked; saving writes a temp file and atomically replaces the old one.
  Set `RUNNY_DATA_DIR` to use a different folder (handy for testing).
- **Hardening:** DLLs load from System32 only, the process terminates on heap corruption, and
  only the two fixed `https://` links from the original menu are ever opened.

Changes from the original: partial ground tiles are clipped instead of squashed, the menu
button reads "PRESS SPACE TO PLAY" (or whatever jump is bound to), there is a controls hint line,
keys and gamepad buttons can be rebound, and the 1.2.0 flight
controls are replaced by the earlier jump / slam controls plus a triple jump.

## License

GPL-3.0, like the original game by sidhant947 (https://github.com/sidhant947/Runny).
This port lives at https://github.com/acidstout/Runny (the in-game GITHUB button opens it).
The sprites and gameplay design are from the original project; the 8-bit sound effects and
the music are new to this port.
