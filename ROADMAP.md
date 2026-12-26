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
   - Decided: three slots per drum in any order, two knobs per effect (Donut has three), movable by the modulators. Seven effects to choose from:
   - Drive: świeżo's drive with four characters, Tube, Huge, Creature and Fracture.
   - Squash: Airwindows Pop2, which lets the attack poke out and then clips it.
   - Tape: świeżo's ToTape9 machine.
   - Crush: świeżo's lo-fi, per drum. Dust stays for the whole kit.
   - Tone: świeżo's EQ, cut down to low and high.
   - Ring: świeżo's ring modulator, its carrier tuned to the drum.
   - Donut: Airwindows Donut, a low-pass filter moved by the drum's own loudness. Cutoff, Resonance and Follow. Even out its volume drop, and link left and right so a drum can't wander sideways. ciperki's own filter stays as it is.
   - Spring, outside the slots: świeżo's spring reverb. One shared tank with an amount per drum: a full tank costs about 4% of a core, so sixteen would cost about 60%.
   - Maybe: świeżo's radio (Przyjąłem, odbiór) and Airwindows WoodenBox.
4. **A really good transient shaper**, built into every drum and not taking a slot.
   - ciperki makes the hits itself, so it knows exactly when each one lands and how hard. Nothing has to be detected, soft hits are shaped as well as loud ones, and there is no added delay.
   - Attack and Sustain, plus how long the attack lasts. Both movable by the modulators and automatable.

## Ideas, not planned yet

- **Drums that break.** Hard hits wear a drum out: the skin loosens, rattles appear, cracks split the tone. Rest or a Mend button heals it.
- **Hit the drums with any sound.** A voice or guitar on another track strikes the drums instead of a stick.
- **Freeze.** Hold a note and the drum stops fading, so a cymbal hangs in the air as a chord.
- **Two hands.** Fast doubles alternate hands, and the second hit lands softer and somewhere slightly different.
- **Roll learns your taste** from what you keep and what you skip.

## Left out on purpose

- **MIDI learn.** Live can already map knobs to ciperki's controls.
- **A full step sequencer.** Live's clips do this better.
