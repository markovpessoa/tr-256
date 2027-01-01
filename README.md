# TR-256

TR-256 is a 12-track tape-style recorder for Windows, written in C++17 with JUCE 9 and CMake. It combines a non-destructive multitrack workflow with a hardware-inspired tape deck, mixer, waveform/clip editor, built-in instruments, amp modeling, and mix export.

![TR-256 recorder interface](preview-Analog_01(2).png)

## Features

- **12 channels in 2 banks of 6** — six channel strips and the master section are visible at a time; switching banks only changes the view, while audio, editing, and export always cover all 12 channels.
- **Non-destructive recording** — raw WAV files and layers are kept untouched; punch-in/punch-out, punch pre-roll, overdub replacement in one clip lane with a 10 ms crossfade, and persistent per-project undo/redo history. `REC` streams 24-bit WAVs directly to disk while recording, and project audio is memory-mapped for playback instead of loading every track into RAM.
- **Mixer** - input gain, HPF, 3-band EQ, compressor, pan, fader, mute/solo, clip gain, master compressor/saturation/limiter, monitor out, A/B mix snapshots, and global bypass. Shift+click a channel name display to select/deselect channels (yellow outline); the faders and knobs of selected channels are linked and move by the same relative amount, preserving their offsets, and REC, MUTE and SOLO toggle together. The channel selection/link is saved with the project and restored on reopen.
- **Tape deck and transport** — REW/STOP/PLAY/PAUSE/FFW/REC, animated reels, VU meters, time counter, loop/scrub behavior, input monitoring, and metronome.
- **Waveform and clip editing (Solo)** — full-timeline overview, clip move/trim/slice/duplicate/delete, clip gain, grid/snap, centered playhead mode, IN/OUT range, and punch markers.
- **MIDI instruments** — MIDI 1.0 input (Note On/Off, velocity, CC64 sustain, All Notes Off) driving built-in `PIANO`, `S.PIANO`, `S.BASS`, `KICK`, `SNARE`, `HI-HAT`, `TOMS`, and `CYMBAL` instruments.
- **Amp insert and effects** — per-track `AMP` insert with `CLEAN`, `CRUNCH`, `LEAD`, and `BASS` models, cabinet simulation, post-amp chorus/delay, and chromatic tuner.
- **Export** — stereo mixdown and 12 stereo stems as 24-bit WAV files.
- **Skin support** — bundled `Analog_01` artwork with optional external overrides in `skins/Analog_01` (next to the executable or in the working directory). `F5` reloads skin assets without restarting.

## Requirements

- Windows 11 x64
- Visual Studio 2026 with the **Desktop development with C++** workload
- CMake 3.22+ (the copy bundled with Visual Studio works)
- JUCE 9.0.7 in `third_party/JUCE`

```powershell
git clone --depth 1 --branch 9.0.7 https://github.com/juce-framework/JUCE.git third_party/JUCE
```

## Build

```powershell
cmake --preset windows-vs2026
cmake --build --preset windows-vs2026-release
```

If `cmake` is not on `PATH`, run it from the Visual Studio Developer PowerShell or use the full path to the CMake executable bundled with Visual Studio.

Release builds link the MSVC runtime statically (`/MT`), so `TR-256.exe` has no Visual C++ Redistributable dependency; only standard Windows system DLLs are required.

The output executable is:

```text
build\windows-vs2026\bin\TR-256.exe
```

## Run

```powershell
.\build\windows-vs2026\bin\TR-256.exe
```

Useful command-line options:

```powershell
# Open a specific project folder without changing the remembered folder
.\build\windows-vs2026\bin\TR-256.exe --project-folder "C:\path\to\MyProject"

# Allow another instance while testing
.\build\windows-vs2026\bin\TR-256.exe --allow-multiple
```

## Project Files

- Projects live under `Documents\TR-256` by default; UI preferences and device settings live under `%APPDATA%\TR-256`.
- A project folder contains a JSON `.rec` file with format `TR256Project` (current schema: 11), audio WAV files (for example `Pista 1.wav`), `History/` (`undo-history.json` plus audio snapshots when undo/redo needs them), and `Backups/`.
- Templates use the `.rectpl` extension (same `TR256Project` JSON format) and are stored in `Templates/` under the project library folder.
- Recording and clip edits are non-destructive: the original WAV files remain on disk.
- Importing a WAV into a track copies it into the project folder as that track's `Pista N.wav` (24-bit stereo) so it reloads with the project.

## Skin Overrides

Place an optional `skins\Analog_01` folder next to `TR-256.exe` or in the working directory. Supported filenames:

- `background.png` (legacy: `background_completo.png`, `faceplate.png`)
- `side-panel.png` (legacy: `Painel-lateral.png`, `lyrics_panel.png`)
- `ui_layout.svg` (legacy: `areas_clique.svg`)
- `image_placements.txt` (legacy: `coordenadas_imagens.txt`)
- `colors.json`

Missing files fall back to the embedded `Analog_01` assets. Press `F5` to reload changed skin assets while the app is open.

## Keyboard Shortcuts

| Key | Action |
| --- | --- |
| `Space` | Play/pause (during recording: finalize the take and pause) |
| `R` | Start/finish recording |
| `Esc` | Stop and rewind to `00:00:00` |
| `Home` / `End` | Jump playhead to start/end of timeline |
| `1`–`6` | Arm/disarm the corresponding visible channel |
| `C` | Toggle metronome |
| `M` | Toggle input monitoring |
| `[` / `]` | Set/clear IN / OUT at the playhead |
| `,` / `.` | Arm/disarm PUNCH IN / PUNCH OUT |
| `;` | Toggle `[--]` (zoom/playback limited to IN..OUT) |
| `/` | Toggle grid and snap |
| `S` | Slice selected clip at playhead |
| `Ctrl+D` | Duplicate selected clip |
| `Delete` / `Backspace` | Delete selected clip |
| `Ctrl+Z` / `Ctrl+Y` | Undo / redo |
| `F5` | Reload external skin assets |

## Self-Tests

The self-tests require no audio device and write a `*-selftest.txt` report in the current directory:

```powershell
$exe = ".\build\windows-vs2026\bin\TR-256.exe"

& $exe --allow-multiple --metronome-selftest
& $exe --allow-multiple --piano-selftest
& $exe --allow-multiple --sampled-selftest
& $exe --allow-multiple --drums-selftest
& $exe --allow-multiple --clips-selftest
& $exe --allow-multiple --recording-selftest
& $exe --allow-multiple --amp-selftest
& $exe --allow-multiple --tuner-selftest
```

## Repository Layout

```text
Source/
  Main.cpp / MainComponent.*    application entry, window, UI orchestration
  Audio/                        engine, mixer, recording, clips, export,
                                instruments, amp modeling, tuner, project state
  UI/                           tape deck, channel strips, master, waveform,
                                side panels, toolbar, skin/asset loading
assets/                         fonts, icons, embedded skin artwork, sample packs
LICENSES/                       third-party license texts
scripts/                        release/source packaging helpers
CMakeLists.txt                  build targets, embedded resources
CMakePresets.json               Windows/Linux CMake presets
```

## License

TR-256 is free software licensed under the **GNU Affero General Public License
v3.0 only (`AGPL-3.0-only`)**. See [`LICENSE`](LICENSE).

Third-party components and assets keep their own licenses. See
[`THIRD_PARTY_NOTICES.md`](THIRD_PARTY_NOTICES.md),
[`LICENSES/`](LICENSES/), and
[`assets/samples/CREDITS.txt`](assets/samples/CREDITS.txt). The project's
original artwork, skins, and icon are covered by the project license.

When distributing binaries, include the license and notice files. To build an
AGPL-compliant source archive containing the exact JUCE 9.0.7 source tree, run:

```powershell
.\scripts\make-source-release.ps1
```

## Donations

TR-256 is free and open source, with no paid tier or locked features. Optional
donations help support maintenance and new features.

## Notes

- Target is Windows; the UI uses a locked 1820:1080 console canvas (2261:1080 with a side panel open).
- No VST/AU/CLAP plugin hosting and no MIDI timeline recording.
- Sample instrument credits and licenses are in [`assets/samples/CREDITS.txt`](assets/samples/CREDITS.txt).
