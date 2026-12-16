# VoxWave Glue

A VCA bus compressor modelled on the classic British G-series console design, with the extras you want in a modern mix: sidechain high-pass, parallel mix, mid/side and an output soft clipper. VST3 and AU, for macOS and Windows.

![VoxWave Glue, dark mode](Assets/screenshot.png)

![VoxWave Glue, light mode](Assets/screenshot-light.png)

## Download

Get the latest build from **[GitHub Releases](https://github.com/j7723938-web/voxwave-glue/releases/latest)**.

| Platform | File | Copy to |
| --- | --- | --- |
| macOS (Intel and Apple Silicon) | `VoxWave-Glue-macOS.zip` | `.component` → `~/Library/Audio/Plug-Ins/Components`<br>`.vst3` → `~/Library/Audio/Plug-Ins/VST3` |
| Windows (64-bit) | `VoxWave-Glue-Windows.zip` | `.vst3` → `C:\Program Files\Common Files\VST3` |

The builds are not signed or notarised yet. If macOS blocks the plugin, clear the quarantine flag once:

```sh
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/Components/"VoxWave Glue.component"
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/"VoxWave Glue.vst3"
```

## Features

- **Feedforward VCA compression** with a soft knee and 100 % stereo link
- **Ratio** 2:1, 4:1, 10:1
- **Attack** 0.1, 0.3, 1, 3, 10, 30 ms
- **Release** 0.1, 0.3, 0.6, 1.2 s and a dual-stage, programme-dependent **Auto**
- **Threshold** ±20 dB, where 0 dB corresponds to −18 dBFS
- **Make-up** 0 to +20 dB
- **Sidechain HPF** 20–300 Hz, so the low end does not drive the compression
- **Mix** for parallel compression; zero latency, so no comb filtering
- **Mid/Side mode** with independent detection for mid and side
- **Soft Clip** starting at +0.5 dBFS, with a ceiling of +2 dBFS
- **VCA colour**: subtle 2nd and 3rd harmonics that grow with gain reduction
- Every parameter can be automated
- **Presets**: five factory presets, plus your own via SAVE and LOAD
- **Liquid Glass interface** (v2): real shader-based glass with refraction, chromatic dispersion, specular highlights and soft shadows, rendered on the GPU through OpenGL. Dark mode by default, light mode as an option; resizable window
- The audio processing is identical to 1.x: v2 changes only the interface

User presets are stored in `~/Library/Application Support/VoxWave/Glue/Presets` on macOS and `%APPDATA%\VoxWave\Glue\Presets` on Windows. The factory presets expect a mix peaking around −6 dBFS; adjust the threshold if yours is louder or quieter.

**Starting point for glue:** 4:1, 10 ms attack, Auto release. Lower the threshold until the meter shows 2–4 dB of gain reduction.

## Building

Requires CMake 3.22+ and a C++17 compiler (Xcode on macOS, Visual Studio 2022 or later on Windows). JUCE 8 and the shared [VoxWave Liquid Glass](https://github.com/j7723938-web/voxwave-liquid-glass) UI module are included as submodules. Minimum systems: macOS 10.15, Windows 10 (64-bit).

```sh
git clone --recursive https://github.com/j7723938-web/voxwave-glue.git
cd voxwave-glue
git submodule update --init --recursive   # if you cloned without --recursive
cmake -B build
cmake --build build --config Release --parallel
```

The plugins end up in `build/VoxWaveGlue_artefacts/Release`.

## License

The source code in this repository is released under the [MIT License](LICENSE). JUCE is licensed separately under the AGPLv3 or a commercial JUCE licence, which also applies to binaries built with it.

VoxWave Glue is an independent product and is not affiliated with or endorsed by Solid State Logic.

---

Made by VoxWave
