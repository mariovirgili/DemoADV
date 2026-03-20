# DemoADV v0.3

DemoADV is a visual demo and MP3 playback project for the M5Stack Cardputer.
It combines classic retro effects, an MP3-driven visualizer, and a second bank
of rainbow audio-reactive modes tuned for local playback instead of microphone
input.

The current codebase is built with PlatformIO and targets the `m5stack-stamps3`
environment used by the Cardputer toolchain.

## Highlights

- Startup splash screen embedded in firmware.
- Automatic MP3 scan from `/CasualADV/music` on the SD card.
- MP3 playback starts automatically when valid files are found.
- 20 switchable visual modes.
- Built-in help screen available at runtime with `H`.
- Overlay auto-hide after 2 seconds, and automatic re-show when a setting changes.
- Rainbow visualizers use MP3 output data, not the microphone.

## Visual Modes

### Classic Effects

1. Plasma
2. Moire
3. Metaballs
4. Rotozoom
5. Fire
6. Tunnel

### Audio Modes

7. Visualizer
8. Rainbow Bars
9. Rainbow Wave
10. Rainbow Radial
11. Rainbow Dots
12. Rainbow Matrix
13. Rainbow Lissajous
14. Rainbow Fireworks
15. Rainbow Mirror
16. Rainbow Kaleidoscope
17. Rainbow Polygons
18. Rainbow Grid
19. Rainbow Ripple
20. Rainbow Inverse Bars

## Controls

### Startup

- `Any key`: leave the splash screen and start the app.
- `H`: open the help screen immediately from the splash screen.

### Global

- `H`: toggle help screen.
- `Any other key`: cycle to the next effect.
- `[` and `]`: decrease or increase global animation speed.
- `P`: play/pause MP3 playback.
- `S`: stop MP3 playback.
- `+` / `-`: raise or lower MP3 volume.

### Effect Parameters

- `E` / `Z`: adjust parameter A on classic effects.
- `A` / `D`: adjust parameter B on classic effects.
- `;` / `.`: legacy alternative for parameter A.
- `,` / `/`: legacy alternative for parameter B on non-audio effects.

### Audio Effect Controls

- `,` / `/`: previous or next MP3 track while audio effects are active.

### Rainbow Controls

When a rainbow mode is active:

- `E` / `Z`: sensitivity.
- `A` / `D`: dynamics / response.

### Visualizer Controls

When the standard visualizer is active:

- `E` / `Z`: waveform scale.
- `A` / `D`: VU meter scale.

## SD Card Layout

MP3 files must be stored here:

```text
/CasualADV/music
```

Only files ending in `.mp3` are added to the playlist.

## Build

### Requirements

- PlatformIO
- M5Stack Cardputer libraries resolved through `Platformio.ini`
- SD card for external music playback

### Compile

```bash
platformio run --environment m5stack-stamps3
```

### Upload

```bash
platformio run --environment m5stack-stamps3 --target upload
```

### Serial Monitor

```bash
platformio device monitor --baud 115200
```

## Main Source Files

- `src/main.cpp`
  Core application loop, splash screen, controls, classic effects, UI, and help.

- `src/AudioTask.cpp`
  MP3 playback task, playlist control, shared waveform/VU export for visual modes.

- `src/RainbowEffects.cpp`
  Rainbow visualizers driven by FFT analysis of decoded MP3 audio.

## Version

Current project version: `DemoADV v0.3`

## Notes

- The project currently uses the Cardputer stack with the `m5stack-stamps3`
  PlatformIO environment.
- UI text disappears automatically after a short timeout to keep the screen
  clean, then comes back when you change effect parameters, track, or volume.
- The plasma effect has been optimized to render more smoothly on-device.
