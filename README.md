# ciperki

A drum instrument for Windows (VST3). Sixteen drums, each with five related sounds you slide between on a map. Every hit is synthesized; there are no samples inside.

## Install in Ableton Live 12

1. Download `ciperki-windows.zip` from this repository's Releases page, unzip it, and copy the whole `ciperki.vst3` folder to `C:\Program Files\Common Files\VST3`.
2. In Live: Settings, Plug-Ins, turn on "Use VST3 Plug-In System Folders", then Rescan.
3. Drag ciperki from Plug-Ins onto a MIDI track.

The window uses Microsoft Edge WebView2, which Windows 11 and most Windows 10 machines already have. If it is missing, ciperki still plays and its window tells you what to install.

Windows may warn that the file is from an unknown publisher, because it is not signed.

## Playing it

- Notes C1 to D#2 (36 to 51) play drums 1 to 16, the same layout as a Live Drum Rack. While the song is stopped, playing a drum also shows it.
- **Keys** plays the selected drum in notes. C3 is its own pitch.
- **Pressure** (channel or per note) slides a drum toward its longer side. Pressure and the mod wheel are modulators in Motion, so they can move anything. Pitch bend range is in Kit.
- **Notes** decides what one note does: stop with the note, rolls that speed up, climb or fade (or run for as long as you hold), and backwards hits.
- Every drum has 23 automatable controls in Live: the two map directions, the six parts, pitch, level, pan, width, attack, sustain, and everything in Effects. Space, Room to spring, Finish, Dust and Duck are automatable for the whole kit.
- To mix drums on separate Live tracks, click **Give every drum its own output** in Mix, then add an audio track with "Audio From" set to ciperki and the matching output, such as "Out 1 Kick". You can also pick an output for one drum only. A drum on its own output keeps its effects and echo; Space, Dust, Duck and Finish work on Main.
- **Variation: Same every time** (in Kit) makes every playback from the start of the song identical, so exports match what you heard.

## Shaping a drum

- **Texture** and **Body** have a word under their bar. Click it to choose what that part is made of.
  - Texture: Hiss, Wires, Dust, Glass, Bubbles, Breath, Foil or Digital.
  - Body: Drum, Impossible (a drum with more dimensions than there are), FM or Feedback.
  - Each of the five sounds on the map can have its own. Sliding blends them.
- **Organic, Electronic, Experimental** pick those ingredients for you. So does Roll.
- **Material** goes from skin through wood, glass and metal to shimmer. **Warp** makes a drum bend when you hit it hard.
- **Attack** and **Sustain** shape the hit and what follows it. They know exactly when each hit lands, so they never guess.
- **Effects**: Ring, Drive (Tube, Huge, Creature, Fracture, Tape), Crush (Bits, Codec), Squash, Filter (Clean, Donut), Echo and Space. Turn a bar up to use it, click the word below to change its character. Loudness stays about the same, so you hear the character and not the volume.
- **Space** is one shared space. Each drum sends as much as you like, and the kit goes from room to spring.
- **Roll** covers all of this. Towards Wild it also adds effects. Whatever you lock stays, and so do effects you set yourself.

## Bringing sounds in

Everything is under **Load** at the top, or drop files anywhere in the window.

- **A sample** dropped on a pad is rebuilt as a drum you can shape.
- **A loop or a recording** of any length (the first ten minutes are used) is taken apart: ciperki finds the hits, says which drums they are, and shows them before anything changes. Click a row to hear it, correct a name, leave some out, drag one to another pad, then build. Other hits of the same drum become the corners of its map. With "Keep the groove too", Play then plays the recording's own rhythm with the rebuilt drums.
- **A folder of samples** teaches it your taste. Rolls then lean toward sounds like those, as much as you choose under Load. Files named or sorted by drum ("Kicks", "SD01") are understood best.

No audio from any file is kept, only numbers that describe the sounds.

## Taking sounds out

- Drag a hit from **Last hits** out of the window onto a Live track to get it as audio, or choose Save as WAV.
- Drag the **groove** name out of the window to get it as a MIDI clip, or choose Save as a MIDI file in its menu.
- Click the kit's name to open the **library**: save, search, rename and delete kits and drums, or choose the kit every new ciperki opens with.

Everything you save is in `Documents\ciperki`. Hits you drag into Live stay there too, because Live keeps using the file it was given.

## Handy

| Do this | To get this |
| --- | --- |
| Click a number | Type a value: `52 Hz`, `F1`, `120 ms`, `40%` |
| Click a part's name, such as Boom | That part stays when you roll |
| Protect | The whole drum stays when you roll all, turn whole-kit bars or switch kits |
| Right-click a pad | Copy, paste, save, load, protect |
| Ctrl+C, Ctrl+V | Copy a drum to another pad or another ciperki |
| Ctrl+S, Ctrl+Z | Save the kit, undo |

## How the sound is made

| Part | Method |
| --- | --- |
| Body: Drum | Up to 60 tuned resonators per drum. Hard hits bend the pitch and spread energy upward, as a real skin or plate does. Metal adds 48 more. At the far end its overtones push each other, so it brightens after the hit (solved with a scalar auxiliary variable, which cannot blow up). |
| Body: Impossible | The same resonators, tuned like a drum with more than three dimensions, or like one with a fractal skin. |
| Body: FM, Feedback | Two-tone FM and loopback FM, whose partials bend their own pitch; and eight moving delays that feed each other through distortion. |
| Texture | Hiss is eight noise bands that flutter together, as recorded noise does. Wires are twenty snare wires thrown by the moving skin. Dust, Glass and Bubbles are thousands of small ringing grains. Breath gusts, Foil rings through a small thin object, Digital is a shift-register noise chip. |
| Sliding between sounds | Partials travel in pitch to where the next sound needs them (one-dimensional optimal transport), so nothing crossfades. |
| Smack | A short burst of shaped noise. |
| Stick | Contact time depends on how hard you hit, so harder is brighter and not only louder. |
| Drive and folding | Antiderivative antialiasing with 2x oversampling per drum and 4x on the output. |
| Backwards | Computed, not played back: every resonator grows toward its strike instead of fading from it. |
| Filter and echo | A four-pole zero-delay filter, or Donut, and a tape-like ping-pong echo for each drum. |
| Effects | After Airwindows (Huge, Creature, Fracture, ToTape, Pop, Donut, Ring Modulator) and świeżo (its codec), rewritten to run per hit. |
| Space | A room of eight delay lines, and a spring made of dispersing delay lines that chirps like a real tank. |
| Kit | Drums ring in sympathy with each other. |
| Rebuilding a sample | Subband ESPRIT finds the partials, then an evolution strategy (CMA-ES) renders, compares and corrects. |
| Taking a recording apart | Spectral flux finds the hits, a small neural network hears which drums are in each one, clustering finds hits of the same drum, and the rebuild compares against the middle of several hits so other drums cancel out. |

## Build it yourself

Every push to `main` builds the plugin for Windows, runs pluginval at its strictest level and, if that passes, replaces the download on the Releases page.

On your own machine, with Visual Studio 2022 or newer, CMake, NuGet and Git:

```
nuget install Microsoft.Web.WebView2 -Version 1.0.3485.44 -OutputDirectory packages
cmake -B build -A x64 -DJUCE_WEBVIEW2_PACKAGE_LOCATION=%CD%/packages
cmake --build build --config Release
```

`engine/build-wasm.sh` rebuilds the browser version of the engine (`ui/engine.js`), which needs Emscripten and Eigen. `node engine/tests/check.js` plays every kit and checks the output. Adding `-DCIPERKI_TESTS=ON` to the first `cmake` line builds `ciperki_state`, which checks that projects from version 0.2 still open.

## Folders

- `engine`: the sound and the listening, in plain C++, and their tests
- `engine/train`: how the drum recognizer was taught
- `ui`: the interface and the drum model; opens in a browser on its own
- `plugin`: the VST3 wrapper

## Licenses of what it uses

The effects are based on [Airwindows](https://github.com/airwindows/airwindows) by Chris Johnson (MIT, text in `engine/airwindows-license.txt`). The bending resonator is an idea from [ChowKick](https://github.com/Chowdhury-DSP/ChowKick) by Jatin Chowdhury; none of its code is here.

JUCE 9 (AGPLv3, or JUCE's own license, which has a free tier), VST3 SDK (MIT), Eigen (MPL 2.0, used when rebuilding samples), Host Grotesk (SIL Open Font License, text in `ui/host-grotesk-license.txt`). The drum recognizer learned from drums made by ciperki itself, from the public-domain sample sets of Sonic Pi and VCSL (both CC0), and from the freely released Open Source Drumkit. None of those recordings are in this repository or in the plugin. For your own use none of these ask anything of you. Sharing the plugin with others does bring in JUCE's terms.
