# Plans

Everything on the first list is built, in version 0.2: the library, dragging hits and grooves into Live, protecting drums, note length, rolls, backwards hits, pitch bend, mod wheel, pressure, a filter and an echo per drum, taking recordings apart, their grooves, learning from a sample folder, and six quality of life features.

## Next build

Collected as they come up. Nothing here is started until the word is given.

1. **Every drum on its own output**, for mixing and processing in Live.
   - The base exists: Mix, then the word "Main" under a drum, sends it to Out 1 to 16. It has not been tested in Live yet.
   - Add one click that gives all 16 drums their own output, and one that brings them all back to Main.
   - Name the outputs so they are easy to match to drums in Live.
   - Today a drum on its own output skips Shared air, Dust and Finish. Decide what should still reach it.
2. **Load audio belongs in the top menu.** Today it sits under the bars of the selected drum, although it also takes whole loops and recordings.
   - Move it to the top row, for loops, recordings and sample folders.
   - Loading one sample onto a drum, or into a corner of its map, moves to the pad's right-click menu. Dropping files works as before.
3. **A small effects chain for each drum**, for shaping how it sounds. Sources: świeżo (own plugin) and [Airwindows](https://github.com/airwindows/airwindows) (MIT, needs a credit).
   - Decided: three slots per drum in any order, two knobs per effect (Donut has three), movable by the modulators. Eight effects to choose from:
   - Drive: świeżo's drive with four characters, Tube, Huge, Creature and Fracture.
   - Squash: Airwindows Pop2, which lets the attack poke out and then clips it.
   - Tape: świeżo's ToTape9 machine.
   - Crush: świeżo's lo-fi, per drum. Dust stays for the whole kit.
   - Tone: świeżo's EQ, cut down to low and high.
   - Ring: świeżo's ring modulator, its carrier tuned to the drum.
   - Donut: Airwindows Donut, a low-pass filter moved by the drum's own loudness. Cutoff, Resonance and Follow. Even out its volume drop, and link left and right so a drum can't wander sideways. ciperki's own filter stays as it is.
   - Broken codec: a drum squeezed through a hopeless MP3, watery, smeared and stuck. It works in short chunks, so its delay has to be solved.
   - Spring, outside the slots: świeżo's spring reverb. One shared tank with an amount per drum: a full tank costs about 4% of a core, so sixteen would cost about 60%.
   - Maybe: świeżo's radio (Przyjąłem, odbiór) and Airwindows WoodenBox.
4. **A really good transient shaper**, built into every drum and not taking a slot.
   - ciperki makes the hits itself, so it knows exactly when each one lands and how hard. Nothing has to be detected, soft hits are shaped as well as loud ones, and there is no added delay.
   - Attack and Sustain, plus how long the attack lasts. Both movable by the modulators and automatable.
5. **Noise that is alive.** Today's is close to pure static: snare noise flutters by 1.3 dB, static by 1.2, recorded snares by 1.7 to 2.1.
   - Five kinds. Wires: twenty snare wires thrown about by the moving drumhead, laid out from left to right. Grains: thousands of tiny hits that thin out as they fade. Breath: gusts that darken. Material: noise rung through paper, tin or glass. Digital: a crunchy noise chip that slows down.
   - Each drum blends two of them, and the blend can differ between the five sounds of its map.
   - Wires, Grains, Breath and Material are stereo, with a Spread from the middle to fully wide that never changes the mono sum.
   - The drum's own movement drives the noise, so it answers how hard and where the drum is hit. (ChowKick, BSD 3-Clause, does a simple form of this.)
   - The noise in Smack stops being the same 26 ms burst every time.
   - Projects and drums saved before this keep the noise they were made with.
   - Wires must stay close to recorded snares in tone, attack, fade and grit. The first sketch was thin and gritty and was not liked; the second one matches them within a few dB up to 10 kHz.
   - Goal: flutter, and low and high noise moving together, inside the range of recorded drums.
6. **New sound models**, next to today's.
   - Feedback: moving echoes that feed each other through distortion, for flanged metal and warped basses. In tests it matched 12 to 18% of the recorded drums ciperki can't reach today, the most of all the sketches.
   - FM: one tone shaking another, for metal, zaps and game console drums.
   - Particles: hundreds of tiny hits, each in its own place in the stereo field. A Spread control goes from the middle to fully wide. The sum of left and right never changes, so nothing gets lost in mono. The particles can scatter, open outwards or sweep across.
   - Shimmer: metal whose overtones push each other, so it can grow brighter after the hit. Gongs, crashes, thunder sheets. The heaviest of them: the rough version uses about 6% of a core per ringing drum, so it has to be slimmed down.
   - Liquid: bubbles that ring and rise. Drips, splashes, bloops.
   - Self-bending: tones that shake their own pitch, gliding and thickening as they ring. Part of FM.
   - Impossible drum: the overtones of drums in four to nine dimensions and of drums with a fractal skin. Extra shapes for today's drum body, not a model of its own.
   - All of them need to work with the XY map, the modulators, Roll and the sample rebuild. Measure the processor load with 16 drums ringing before settling the details.
7. **Drums that bend when hit hard.** From [ChowKick](https://github.com/Chowdhury-DSP/ChowKick) (BSD 3-Clause, needs a credit): a resonator that saturates inside its own loop, so a loud hit changes the tone and the ring, not only the volume.
   - It joins the drum's tone (Boom and Body), with an amount per drum that can differ between the five sounds of its map.
   - At zero the drum sounds as it does today, so saved projects and drums don't change.
   - Hard and soft hits should differ clearly in every kit that uses it.
8. **All six kits rebuilt from scratch.** Today they share the same 16 recipes, so the same pad differs only a little from kit to kit.
   - Each kit leans on different models, kinds of noise and amounts of bend, with more varied attacks and fades.
   - Roll can switch the model and the noise, not only move the settings.
   - Goal: the same pad differs between kits about as much as recorded drums do. Now about 5 dB, recorded kicks and snares 12 to 13.

Rough versions of the noise and the models, to compare by ear, are on the page "Sound model sketches".

## Ideas, not planned yet

- **Drums that break.** Hard hits wear a drum out: the skin loosens, rattles appear, cracks split the tone. Rest or a Mend button heals it.
- **Hit the drums with any sound.** A voice or guitar on another track strikes the drums instead of a stick.
- **Freeze.** Hold a note and the drum stops fading, so a cymbal hangs in the air as a chord.
- **Two hands.** Fast doubles alternate hands, and the second hit lands softer and somewhere slightly different.
- **Roll learns your taste** from what you keep and what you skip.

## Left out on purpose

- **Voice, String and tube, Friction and rattle** as sound models. Heard as sketches and not liked.
- **Unstable circuit** as a sound model. The Digital noise comes close.
- **Landscape, Slow spring, Zip and Wandering wave** as sound models. Heard as sketches, not picked.
- **MIDI learn.** Live can already map knobs to ciperki's controls.
- **A full step sequencer.** Live's clips do this better.
