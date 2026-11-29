# ReShadowTower

[![Tests](https://github.com/JFryy/reshadowtower/actions/workflows/tests.yml/badge.svg?branch=main)](https://github.com/JFryy/reshadowtower/actions/workflows/tests.yml)
[![Release build](https://github.com/JFryy/reshadowtower/actions/workflows/release.yml/badge.svg)](https://github.com/JFryy/reshadowtower/actions/workflows/release.yml)
[![Latest release](https://img.shields.io/github/v/release/JFryy/reshadowtower)](https://github.com/JFryy/reshadowtower/releases/latest)
[![Downloads](https://img.shields.io/github/downloads/JFryy/reshadowtower/total)](https://github.com/JFryy/reshadowtower/releases)
![Platforms](https://img.shields.io/badge/platform-Linux%20%7C%20Windows%20x64-blue)
[![License: MIT](https://img.shields.io/github/license/JFryy/reshadowtower)](LICENSE)

<img src="docs/images/shadow-tower-cover.png" alt="Shadow Tower USA PlayStation cover art" width="320">

Complete Shadow Tower recompilation for Linux and Windows x64. Plays the game end-to-end with many QoL improvements including native PC controls and analog stick FPS viewing + remapping support.
Watch the [gameplay demo](https://www.reddit.com/r/shadowtower/comments/1wkzy54/shadow_tower_native_psx_recomp_demo/). Works on Windows, Linux, and macOS.

You need your own **Shadow Tower (USA), SLUS-00863** BIN/CUE dump. A dump with the
[UNDUB v1.0 patch](https://archive.org/details/shadow_tower_undub_patch) also works. Submit requests for additional release support if desired.
No BIOS needed.

## Features

- Full mouse and keyboard support, controller right analog support (completely remappable)
- Widescreen support up to 21:9 aspect ratio
- FoV slider and true widescreen support
- Up to 8x native resolution scale
- World texture filtering and geometry correction
- Low-latency input, unlocked FPS
- Fog, per-pixel lighting, ambient occlusion
- FXAA, adaptive sharpening
- Color grading, plus CRT, film grain, and dithering filters
- Full cheat support bundled in the launcher interface

## Install

Download the Linux AppImage or Windows installer from the
[releases page](https://github.com/JFryy/reshadowtower/releases).

- **Linux:** `chmod +x ReShadowTower-*.AppImage`, then run it.
- **Windows:** run the `*-setup.exe` installer, then open ReShadowTower from the Start menu.

On first launch, select your disc dump. The game is then built locally with the
bundled tools. Have fun!

## Build from source and local development

Requires Git, Python 3.11+, CMake 3.20+, Ninja, pkg-config, GCC/G++ with C++20,
and OpenGL development libraries. SDL3 3.4+ is used if installed, otherwise downloaded.

On Arch Linux:

```bash
sudo pacman -Syu --needed base-devel git python cmake ninja pkgconf sdl3 libglvnd
```

Windows source builds use [MSYS2 MINGW64](https://www.msys2.org/) and are unverified.

On macOS (Apple Silicon), install the Xcode Command Line Tools (`xcode-select --install`)
and [Homebrew](https://brew.sh/), then:

```bash
brew install git python cmake ninja pkgconf sdl3
```

macOS source builds are experimental (see #20). The game renders through Apple's
OpenGL 4.1, which runs on Metal.

Put your dump in `disc/` as `Shadow Tower (USA).bin` and `Shadow Tower (USA).cue`,
then:

```bash
git clone https://github.com/JFryy/reshadowtower.git
cd reshadowtower
./scripts/build.sh
./scripts/run.sh
```

The first build fetches the pinned framework sources, so it needs internet access.

## Saves

Save at the game's headstones. Memory cards (`card1.mcd`, `card2.mcd`) are in:

- **Linux:** `~/.local/share/reshadowtower/saves` (or `$XDG_DATA_HOME/reshadowtower/saves`)
- **Windows:** `%LOCALAPPDATA%\ReShadowTower\saves`
- **Source build:** `saves/`

Back up saves with the game closed, and don't run two copies at once. Save states
(F7, then S to save, L to load) may break between builds, so keep normal saves too.

## Problems and contributing

Open an issue with your OS, GPU, `git rev-parse --short HEAD`, and the first error.
See [CONTRIBUTING.md](CONTRIBUTING.md) for tests (which also need PyOpenGL) and pull requests. Never share disc
dumps, generated code, or saves.

## License and credits

This project uses:

* [PSXRecomp](https://github.com/mstan/psxrecomp)
* [OpenBIOS](https://github.com/mstan/psxrecomp/blob/ed55299be34710a90fc080484a83e8634bd41fa9/bios/OpenBIOS.LICENSE)
