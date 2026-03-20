# Changelog

All notable changes to DemoADV are documented in this file.

## [v0.3] - 2026-03-20

### Added

- New DemoADV project identity and documentation for the Cardputer build.
- PlatformIO-based Arduino build targeting `m5stack-stamps3`.
- SD card MP3 playback with automatic playlist scan from `/CasualADV/music`.
- Shared audio data export from the MP3 decoder for waveform and VU-based visuals.
- Startup splash screen embedded in firmware, with keypress-to-start behavior.
- Runtime help screen opened with `H`, without stopping MP3 playback.
- 13 rainbow audio-reactive modes driven by MP3 output instead of microphone input.
- Overlay auto-hide logic with automatic re-show when the user changes an effect setting.
- New project `README.md` rewritten from scratch for DemoADV v0.3.

### Changed

- Effect set expanded to 20 modes total:
  Plasma, Moire, Metaballs, Rotozoom, Fire, Tunnel, Visualizer, Rainbow Bars,
  Rainbow Wave, Rainbow Radial, Rainbow Dots, Rainbow Matrix, Rainbow Lissajous,
  Rainbow Fireworks, Rainbow Mirror, Rainbow Kaleidoscope, Rainbow Polygons,
  Rainbow Grid, Rainbow Ripple, Rainbow Inverse Bars.
- Audio-reactive rainbow visualizers now use decoded MP3 playback data instead of microphone capture.
- Rainbow modes start with default sensitivity `1.0` and dynamics `1.0`.
- On rainbow modes, `E/Z` control sensitivity and `A/D` control dynamics/response.
- On classic effects, `E/Z` and `A/D` control parameters, with legacy punctuation controls kept available.
- On audio effects, `,` and `/` switch to previous and next track.
- Help text now documents the effective key bindings and the required MP3 folder.

### Improved

- Plasma rendering optimized to reduce CPU load and improve apparent fluidity.
- Startup screen layout adjusted to keep the bottom text readable.
- Runtime UI now disappears after two seconds to keep the screen clean.
- Runtime UI reappears automatically when the user changes speed, parameters, track, playback state, or volume.

### Notes

- MP3 files must be placed in `/CasualADV/music`.
- Main supported build environment: `m5stack-stamps3`.
