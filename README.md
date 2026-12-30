# ciperki

A drum instrument for Windows (VST3). Sixteen drums, each with five related sounds you slide between on a map, and four patterns to play them. Every hit is synthesized; there are no samples inside.

## Install in Ableton Live 12

1. Download `ciperki-windows.zip` from this repository's Releases page, unzip it, and copy the whole `ciperki.vst3` folder to `C:\Program Files\Common Files\VST3`.
2. In Live: Settings, Plug-Ins, turn on "Use VST3 Plug-In System Folders", then Rescan.
3. Drag ciperki from Plug-Ins onto a MIDI track.

The window uses Microsoft Edge WebView2, which Windows 11 and most Windows 10 machines already have. If it is missing, ciperki still plays and its window tells you what to install.

Windows may warn that the file is from an unknown publisher, because it is not signed.

## Playing it

- Notes C1 to D#2 (36 to 51) play drums 1 to 16, the same layout as a Live Drum Rack. While the song is stopped, playing a drum also shows it.
- Notes from C3 up play **patterns**, one octave each. See Patterns below.
- **Keys** plays the selected drum in notes instead. C3 is its own pitch.
- **Pressure** (channel or per note) slides a drum toward its longer side. Pressure and the mod wheel are modulators, so they can move anything. See Motion below. Pitch bend range is in Kit.
- **Notes** decides what one note does: stop with the note, rolls that speed up, climb or fade (or run for as long as you hold), and backwards hits.
- Every drum has 26 automatable controls in Live: the two map directions, Simplify, the six parts, pitch, level, pan, width, attack, sustain, and every bar in Effects. Sympathy, Finish, Dust and Duck are automatable for the whole kit, and so are your own four bars in Motion, as "Your bar 1" to "Your bar 4". The ones called "Shared room" only matter in projects made before version 0.5.
- To mix drums on separate Live tracks, click **Give every drum its own output** in Mix, then add an audio track with "Audio From" set to ciperki and the matching output, such as "Out 1 Kick". You can also pick an output for one drum only. A drum on its own output keeps all its effects, with its echo, spring and space; Sympathy, Dust and Finish work on Main.
- **Preview** (at the top) is hearing a drum because you changed it. Click it for silence while you turn bars, move on the map, roll or edit steps. Right-click it to hear the drum only once, when you let go. Pads, keys and Hear always sound.
- **Variation: Same every time** (in Kit) makes every playback from the start of the song identical, so exports match what you heard.

## Patterns

The **Pattern** page has four patterns of 11 lanes. The Sound page shows the one you are on in a small strip, with Swing, Density and Roll.

- **Notes play them.** C3, C4, C5 and C6 play all of pattern 1, 2, 3 and 4. The 11 notes above each C play one lane of that pattern. Everything plays for as long as the note is held, in time with the song, and lanes of different patterns can play together. How hard you play the note sets how hard the pattern hits; velocity 100 is as drawn. While the song is stopped, a held note starts the pattern from its beginning.
- **Lanes** have their own length, step and timing. The length is the number next to the name: drag it, scroll it or click to type. Lanes of different lengths drift past each other. Right-click a lane to copy it, paste another one onto it (it keeps its drum), roll only that lane, or reverse it. Right-click a pattern's number to copy and paste all of it. Low drums sit at the bottom, as in Live's piano roll.
- **Steps** have a strength, up to 8 splits, a chance and a spot of their own on the drum's map. With **Variation: Same every time** on, chance falls the same way in every playback.
- **Rhythms** (click the pattern's name): grooves, 106 rhythms from around the world with their stories and usual tempos, and the ones you saved. A rhythm switches to half or double speed by itself if that brings it closer to how fast it is usually played. Tempos without a source are estimates, and say so. Low strokes go to low drums and high strokes to high ones; click a drum to choose another. Use a rhythm for the whole pattern, on top of what is there, or for one lane. Choosing one never starts playback.
- **Lilt** plays a rhythm with the uneven timing it has where it comes from. It is off until you turn it on, in the rhythm's description or next to Swing, and then stays on for the next rhythms you choose. The dots on the page move to where the hits fall. Swing and the timing of single lanes work on top, and MIDI you drag out keeps it.
  - Only measured timings are used. Samba, Batucada, Candombe, Sunu, Kalamatianos and Mazurka have their own; Gahu was measured too, and is even. For the others we found no measurement, so they stay even, and the window says so.
  - Any lilt can be borrowed for any pattern, also five that belong to none of the 106 rhythms: Telespringar, Suku, Manjanin, Sumalen and Woloso-dòn.
- **Save** a whole pattern or a single lane and use it in any project.
- **Roll** makes a new version of the same rhythm, from Safe to Wild. **From here** makes what you hear the new starting point.
- Drag the pattern's name out of the window onto a Live track to get it as MIDI. Drag a lane's name to get only that lane.

## Shaping a drum

- **Simplify and Complicate**: one bar under the waveform, with the drum as it is in the middle. To the left it gets calmer, until one plain tone or one click is left. To the right it gets richer: more overtones, grains, loose parts that rattle, and differences between hits, but no distortion and hardly any extra loudness. Double-click brings the middle back. Right-click it for the three pairs it moves, to set each on its own:

  | Left | Right | What the pair moves |
  | --- | --- | --- |
  | Silk | Rust | The tone: overtones in tune with each other and no metal, or ones that clash and beat, with rattling parts |
  | Wool | Porcelain | The hit: soft, dark and damped, or hard, bright and ringing |
  | Polyester | Bark | How much is going on: the strongest part and a few single clicks, or everything brought up, and every hit different |

  Silk also holds back Ring, Drive, Crush and Squash, unless you set them yourself. The corners of the map stay apart however simple a drum gets.
- **Texture** and **Body** have a word under their bar. Click it to choose what that part is made of.
  - Texture: Hiss, Wires, Breath, Foil, Digital, Dust, Beads, Glass, Bubbles, Contact (a single click, a bouncing relay, a searching hard drive) or Interference (a dimmer, a phone next to a loudspeaker, a charger).
  - Body: Drum, Impossible (a drum with more dimensions than there are), FM, Feedback, Signal (a sine pip, mains hum, a modem) or Soft gate (a tone that gets darker as it gets quieter).
  - Each of the five sounds on the map can have its own. Sliding blends them.
- **Organic, Electronic, Experimental** pick those ingredients for you. So does Roll.
- **Material** goes from skin through wood, glass and metal to shimmer. **Warp** makes a drum bend when you hit it hard.
- **Attack** and **Sustain** shape the hit and what follows it. They know exactly when each hit lands, so they never guess.
- **Effects**: Ring, Drive (Tube, Huge, Creature, Fracture, Tape), Crush (Bits, Codec), Squash, Skip (Stutter, Buzz, Shuffle), Filter (Clean, Donut), Echo, Spring and Space. Turn a bar up to use it, click its name to switch it off and on, click the word below to change its character. Loudness stays about the same, so you hear the character and not the volume.
- **Skip** gets the start of the hit stuck, like a scratched CD, and then stops dead. More is longer. Its deep settings are the size of the piece, whether the repeats get faster or slower, holes, width, and how much of the drum carries on afterwards.
- **Spring** and **Space** belong to the drum, like every other effect. Up to the middle they are added to it; past the middle the drum itself steps back until only the spring or the room is left.
- **Deep settings**: right-click an effect to get at what is behind it, 45 settings in all. Space has size, decay, delay, tone, low cut, width and movement. Spring has decay, tension, length, drip, tone, drive, width and one to three springs. Every value can be typed.
- **Roll** covers all of this. It plays 40 ideas quietly to itself, throws out weak and harsh ones, and keeps the four that sound furthest apart. The corners are named after what you hear. Towards Wild it also adds effects. Whatever you lock stays, and so do effects you set yourself.
- **Roll only one thing**: right-click any bar or value, for this drum or the whole kit. Everything else stays.

## Motion

**Motion** at the top right opens a panel with everything that moves the sound by itself. The window gets wider, so nothing is squeezed, and it works on both pages.

- **Drag a modulator onto anything** to move it: a bar, a value in Detail, an effect, a deep setting, one of the three pairs behind Simplify, the map, level, pan or width in Mix, or Sympathy, Finish, Dust and Duck in Kit. Everything that can be moved lights up. Let go and it is connected. Or rest on the spot for a moment, and moving up or down sets how much, while you hear it. Waiting on a tab, a page or a pad opens it on the way.
- **Point at a modulator** to see what it moves. A dot on a pad or a tab means there is more there. **Right-click a bar** to see what moves it. A thin line beside every bar shows how far it can go.
- **Click a modulator** to open it: its picture, its settings, and how much it moves each thing. The white dot is where it is now.
- **Onto another modulator**: it then changes how fast that one goes, or how much of it there is.
- Connections belong to the drum, modulators to the project. With **Whole kit** on, a drag connects every drum that is not protected. A drum you copy or save brings its modulators along.

There can be sixteen, any kind as often as you like, from **Add**:

| | |
| --- | --- |
| **Goes by itself** | **LFO**: seven shapes, one of them yours to draw; in step with the tempo or freely in seconds; with the song, over again with every hit, or once. **Drift** wanders. **Rise** is one slow move over 4 to 64 bars |
| **Starts with a hit** | **Envelope**: draw it, up to eight points. **Dice**: a new value for every hit; it can also repeat its last few. **Steps**: moves on with every hit, or with every second, third and so on |
| **Follows how you play** | **Touch**: how hard, or how long since the last hit. **Pace**: how fast. **Map**: where on the map the hit lands. **Bar**: where in the bar |
| **Listens** | **Follow**: rises when another drum plays, the whole kit, or another track in Live |
| **From your keyboard** | **Pressure** and **Mod wheel** |

At the top of the panel are **four bars of your own**. Give them names, drag each name onto as many things as you like, and move them all with one bar, or automate it in Live.

To **follow another track in Live**, choose "Another track in Live" in a Follow. Then, on the other track, set Audio To to the track with ciperki and choose ciperki in the box below it. ciperki only listens to it; you do not hear that track through it.

## Bringing sounds in

Everything is under **Load** at the top, or drop files anywhere in the window.

- **A sample** dropped on a pad is rebuilt as a drum you can shape.
- **A loop or a recording** of any length (the first ten minutes are used) is taken apart: ciperki finds the hits, says which drums they are, and shows them before anything changes. Click a row to hear it, correct a name, leave some out, drag one to another pad, then build. Other hits of the same drum become the corners of its map. With "Keep the groove too", Play then plays the recording's own rhythm with the rebuilt drums.
- **A folder of samples** teaches it your taste. Rolls then lean toward sounds like those, as much as you choose under Load. Files named or sorted by drum ("Kicks", "SD01") are understood best.

No audio from any file is kept, only numbers that describe the sounds.

## The kits

Twenty-nine are built in. Point at one in the library to read what it is after. None of them contain samples.

- **Starting points**: Half and half, Skin and wood, Clean circuits, Broken furniture, Dusty swing, Breakneck.
- **After Igorrr**: Cathedral riot (his metal and baroque side, around *Spirituality and Distortion*) and Butchered break (chopped Amen breaks).
- **After Bonobo**: Warm hands (around *Black Sands*) and Found things (around *Migration*).
- **After Flying Lotus**: Late night haze (around *Los Angeles* and *Cosmogramma*) and Jazz from space (around *You're Dead!*).
- **After Fred again..**: Night bus (around *Actual Life*) and Low ceiling (around "Rumble").
- **Glitch**: White room (after Ryoji Ikeda), Office at night (after Alva Noto) and Blinking lights (between the two). Tones that switch on and off, white noise, relays, hum, and a lot of empty space.
- **Minimal**: Dry clicks, Soft and warm, Deep and empty.
- **After single tracks**, one or two from each:
  - Björk, *An Echo, a Stain*: Frozen lake
  - Jockstrap, *50/50*: Jammed machine (the loop in the middle) and Paper cuts (the broken beat near the end)
  - Igorrr, *ADHD*: No attention (the opening) and Sparks (the fast part)
  - Igorrr, *Robert*: Chopped and frozen (the break) and Cold room (the slow end)
  - Igorrr, *Opus Brain*: Dum and tek (the hand drums) and Iron half (the metal half)

For those nine, the drums were first separated from everything else in the recording, so voices and instruments stayed out. Then a search tried thousands of settings per drum until ciperki came close to the recorded hit. The kits hold only those settings, no audio, and their rhythms are new ones in the same spirit.

All but the starting points bring a rhythm made for them. It is first in the list under Rhythms, ciperki. Switching kits never changes your patterns.

## Taking sounds out

- Drag a hit from **Last hits** out of the window onto a Live track to get it as audio, or choose Save as WAV.
- Drag a **pattern's** name out of the window to get it as a MIDI clip, or choose Save as a MIDI file in its menu.
- **Save as samples** (click the kit's name) writes the whole kit to `Documents\ciperki\Samples`: 16 hard hits, ready to be dropped on a Drum Rack together, with folders for the soft hits and for the four corners of every map.
- Click the kit's name to open the **library**: save, search, rename and delete kits and drums, or choose the kit every new ciperki opens with.

Everything you save is in `Documents\ciperki`. Hits you drag into Live stay there too, because Live keeps using the file it was given.

## Handy

| Do this | To get this |
| --- | --- |
| Click a number | Type a value: `52 Hz`, `F1`, `120 ms`, `40%` |
| Click a part's name, such as Boom | That part stays when you roll |
| Right-click a bar | See what moves it, or roll only that. On an effect: its deep settings, and off or on. On Simplify: its three pairs |
| Escape while dragging a modulator | Nothing changes |
| Right-click a lane or a pattern's number | Copy, paste, and more |
| Protect | The whole drum stays when you roll all, turn whole-kit bars or switch kits |
| Right-click a pad | Copy, paste, save, load, protect |
| Ctrl+C, Ctrl+V | Copy a drum to another pad or another ciperki. On the Pattern page: copy a lane |
| Ctrl+S, Ctrl+Z | Save the kit, undo |

## How the sound is made

| Part | Method |
| --- | --- |
| Body: Drum | Up to 60 tuned resonators per drum. Hard hits bend the pitch and spread energy upward, as a real skin or plate does. Metal adds 48 more. At the far end its overtones push each other, so it brightens after the hit (solved with a scalar auxiliary variable, which cannot blow up). |
| Body: Impossible | The same resonators, tuned like a drum with more than three dimensions, or like one with a fractal skin. |
| Body: FM, Feedback | Two-tone FM and loopback FM, whose partials bend their own pitch; and eight moving delays that feed each other through distortion. |
| Body: Signal | One oscillator behind a gate, so it starts and stops instead of fading: a sine, hum with the spikes of a rectifier, or a tone that jumps between a modem's frequencies. |
| Body: Soft gate | A tone behind a filter that opens and closes with its own loudness, quickly at first and then slowly, as a lamp and a light-sensitive resistor do. |
| Texture | Hiss is eight noise bands that flutter together, as recorded noise does. Wires are twenty snare wires thrown by the moving skin. Dust, Glass and Bubbles are thousands of small ringing grains. Beads are a shaker: they hit the inside of one shell at random, so they all share its tone (after Perry Cook's PhISEM). Breath gusts, Foil rings through a small thin object, Digital is a shift-register noise chip. Contact is a plan of when something switches: one click, contacts that bounce and let go, or a stepping motor that seeks. Interference is the pulse a phone sends 217 times a second, the mains cut open by a dimmer, or the whine of a switching supply, each heard through a small ringing wire. |
| Simplify and Complicate | They change the numbers a drum is calculated from. Silk moves every overtone to the nearest harmonic, Rust pushes them away and lets five loose parts jump on the moving skin. Wool and Porcelain change the contact, the damping and how much of the top rings. Polyester lets the strongest part push the others out and thins noise until single clicks are left, Bark does the opposite and gives every hit its own small changes. |
| Lilt | The beat is stretched piece by piece, so steps keep their order and every round takes as long as before. |
| Sliding between sounds | Partials travel in pitch to where the next sound needs them (one-dimensional optimal transport), so nothing crossfades. |
| Smack | A short burst of shaped noise. |
| Stick | Contact time depends on how hard you hit, so harder is brighter and not only louder. Soft hits on hats and cymbals are darker and shorter. |
| Click | Two short tones and a tick, added after the drum's level is set and kept away from where the drum itself is loud, so it is as clear on a hat as on a kick. |
| Hands | On hand drums every hit lands in a slightly different place. Fast hits alternate between two hands, and the second is softer. |
| Patterns | Every lane finds its own next hit to the sample. Nothing is looped, so lanes of any length can drift forever. |
| Roll | Renders each idea and compares them by a small picture of their tone at seven moments. |
| Drive and folding | Antiderivative antialiasing with 2x oversampling per drum and 4x on the output. |
| Backwards | Computed, not played back: every resonator grows toward its strike instead of fading from it. |
| Filter and echo | A four-pole zero-delay filter, or Donut, and a tape-like ping-pong echo for each drum. |
| Effects | After Airwindows (Huge, Creature, Fracture, ToTape, Pop, Donut, Ring Modulator) and świeżo (its codec), rewritten to run per hit. |
| Skip | The drum plays into a short memory, and the first piece is played from there again and again, with edges short enough to stay dry and long enough not to click. |
| Motion | Every hit has its own copy of what moves it, worked out 1500 times a second in the engine, so it stays exact when you export. |
| Space | A room for each drum: six first reflections, then four diffusers and eight delay lines that feed each other and slowly move. |
| Spring | One to three springs for each drum, after świeżo's tank: a sound runs through up to 128 stretched all-pass filters, which delay the high tones more than the low ones, and then bounces back and forth. Every bounce chirps. |
| Sympathy | Drums ring along with each other. |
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

`engine/build-wasm.sh` rebuilds the browser version of the engine (`ui/engine.js`), which needs Emscripten and Eigen. `node engine/tests/check.js` plays every kit and checks the output. Adding `-DCIPERKI_TESTS=ON` to the first `cmake` line builds `ciperki_state`, which checks that projects from versions 0.2 to 0.6 still open.

## Folders

- `engine`: the sound and the listening, in plain C++, and their tests
- `engine/train`: how the drum recognizer was taught
- `ui`: the interface, the drum model, the patterns and the rhythms; opens in a browser on its own
- `plugin`: the VST3 wrapper

## Licenses of what it uses

The effects are based on [Airwindows](https://github.com/airwindows/airwindows) by Chris Johnson (MIT, text in `engine/airwindows-license.txt`). The bending resonator is an idea from [ChowKick](https://github.com/Chowdhury-DSP/ChowKick) by Jatin Chowdhury; none of its code is here.

The lilts come from R. Polak and from M. Ohriner in *Music Theory Online* (2010 and 2012), from D. Goldberg (2015) and M. R. Haugen, and from our own measurements of the samba and candombe recordings that come with [carat](https://github.com/mrocamora/carat) (MIT), by M. Rocamora, L. Jure and others. Only the numbers are here, none of the recordings.

JUCE 9 (AGPLv3, or JUCE's own license, which has a free tier), VST3 SDK (MIT), Eigen (MPL 2.0, used when rebuilding samples), Host Grotesk (SIL Open Font License, text in `ui/host-grotesk-license.txt`). The drum recognizer learned from drums made by ciperki itself, from the public-domain sample sets of Sonic Pi and VCSL (both CC0), and from the freely released Open Source Drumkit. None of those recordings are in this repository or in the plugin. For your own use none of these ask anything of you. Sharing the plugin with others does bring in JUCE's terms.
