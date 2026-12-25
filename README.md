# ciperki

A drum instrument for Windows (VST3). Sixteen drums, each with five related sounds you slide between on a map. Every hit is synthesized; there are no samples inside.

## Install in Ableton Live 12

1. Download `ciperki-windows.zip` from this repository's Releases page, unzip it, and copy the whole `ciperki.vst3` folder to `C:\Program Files\Common Files\VST3`.
2. In Live: Settings, Plug-Ins, turn on "Use VST3 Plug-In System Folders", then Rescan.
3. Drag ciperki from Plug-Ins onto a MIDI track.

The window uses Microsoft Edge WebView2, which Windows 11 and most Windows 10 machines already have. If it is missing, ciperki still plays and its window tells you what to install.

Windows may warn that the file is from an unknown publisher, because it is not signed.

## Playing it

- Notes C1 to D#2 (36 to 51) play drums 1 to 16, the same layout as a Live Drum Rack.
- **Keys** (under the sound picture) plays the selected drum in notes. C3 is its own pitch.
- Every drum has eleven automatable controls in Live: the two map directions, the six parts, pitch, level and pan. Shared air, Finish, Dust and Duck are automatable for the whole kit.
- To send drums to separate Live tracks, set the drum's output in Mix, then add an audio track with "Audio From" set to ciperki and the matching "Out".
- **Variation: Same every time** (in Kit) makes every playback from the start of the song identical, so exports match what you heard.
- **Load sample** rebuilds a recording as a drum you can shape. No audio from the file is kept.

## How the sound is made

| Part | Method |
| --- | --- |
| Body | Up to 60 tuned resonators per drum. Hard hits bend the pitch and spread energy upward, as a real skin or plate does. Metal adds 48 more for shimmer. |
| Sliding between sounds | Partials travel in pitch to where the next sound needs them (one-dimensional optimal transport), so nothing crossfades. |
| Air and smack | Eight separately decaying noise bands. |
| Stick | Contact time depends on how hard you hit, so harder is brighter and not only louder. |
| Drive and folding | Antiderivative antialiasing with 2x oversampling per drum and 4x on the output. |
| Kit | Drums ring in sympathy with each other, in a shared room. |
| Rebuilding a sample | Subband ESPRIT finds the partials, then an evolution strategy (CMA-ES) renders, compares and corrects. |

## Build it yourself

Every push to `main` builds the plugin for Windows, runs pluginval at its strictest level and, if that passes, replaces the download on the Releases page.

On your own machine, with Visual Studio 2022 or newer, CMake, NuGet and Git:

```
nuget install Microsoft.Web.WebView2 -Version 1.0.3485.44 -OutputDirectory packages
cmake -B build -A x64 -DJUCE_WEBVIEW2_PACKAGE_LOCATION=%CD%/packages
cmake --build build --config Release
```

`engine/build-wasm.sh` rebuilds the browser version of the engine (`ui/engine.js`), which needs Emscripten and Eigen. `node engine/tests/check.js` plays every kit and checks the output.

## Folders

- `engine`: the sound, in plain C++ with no dependencies, and its tests
- `ui`: the interface and the drum model; opens in a browser on its own
- `plugin`: the VST3 wrapper

## Licenses of what it uses

JUCE 9 (AGPLv3, or JUCE's own license, which has a free tier), VST3 SDK (MIT), Eigen (MPL 2.0, used when rebuilding samples), Host Grotesk (SIL Open Font License, text in `ui/host-grotesk-license.txt`). For your own use none of these ask anything of you. Sharing the plugin with others does bring in JUCE's terms.
