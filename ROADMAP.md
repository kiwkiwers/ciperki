# Plans

## Next build

1. **Simplify and Complicate.** One bar on every pad with the drum as it is in the middle. Left makes it calmer, right makes it richer. It moves three pairs of materials together, and right-click opens those three as bars with a middle, to set each on its own. The left half is made and tuned first.

   | Simplify | Complicate | What the pair moves |
   | --- | --- | --- |
   | **Silk** | **Rust** | The tone: overtones that agree with each other and no metal, or ones that clash, beat and make loose parts rattle along |
   | **Wool** | **Porcelain** | The hit: soft, dark and damped, or hard, bright and ringing |
   | **Polyester** | **Bark** | How much is going on: few layers, a clean tone and single static clicks, or thick, uneven and alive, every hit different |

   - It changes how the drum is calculated and is not a filter afterwards. Fully left, one plain tone or one click remains.
   - Complicate adds things inside the drum: overtones, grains, rattles, differences between hits. It adds no distortion and no loudness.
   - Like the other bars it also works on the whole kit and can be automated from Live. Drums that don't use it sound exactly as before.
   - The map never goes flat: however simple a drum gets, its corners still differ in pitch, length and tone.
2. **Tiny sounds**, as two new ingredients. The Body **Signal** goes from a sine pip through mains hum to modem chirps. The Texture **Contact** goes from a single click through relays to a searching hard drive. They blend on the map like the others, and are calculated, not sampled.
3. **Minimal glitch kits** after Ryoji Ikeda and Alva Noto: cold, exact, with a lot of empty space. Each with its own rhythm. The three minimal kits from 0.5 are rebuilt with Simplify and the tiny sounds.
4. **Lilt.** A switch for each pattern that plays a rhythm with the uneven timing it has where it comes from, instead of on an even grid. Off, everything is exactly as it is now.
   - It moves every lane of the pattern, also the ones you add, and the dots on the page show it. Swing and the timing of single lanes still work on top. MIDI dragged out keeps it.
   - The timings come from published measurements, with their source, such as those for samba, candombe and Malian djembe music. A rhythm nobody has measured gets no made-up lilt, and says so.
   - Any lilt can be borrowed for your own patterns.

## Built in 0.5

- **Spring and Space belong to the drum.** Two separate effects instead of one shared space. Each has its own settings, can be switched off per drum, and at 100% leaves only itself.
- **Deep settings** behind every effect: right-click it.
- **Shakers that shake**, with a new texture, Beads.
- **Eleven new kits**, two each after Igorrr, Bonobo, Flying Lotus and Fred again.., and three minimal ones. Each brings its own rhythm.
- **Preview** can be off, or sound once when you let go.
- **Nothing on the Pattern page starts playing by itself.**
- **Tempos for the rhythms**, which also set half or double speed by themselves.
- **Length next to the lane's name.**
- **Lanes and patterns can be copied**, and a lane can be rolled or reversed on its own.
- **No browser menu and no browser keys.**

Projects made before 0.5 keep the room all their drums shared. It is still in Kit and in the deep settings of Space, only for those projects.

## Built in 0.4

- **The sequencer.** Four patterns with their own page and a strip on the Sound page. One octave of notes for each pattern: C plays all of it, the other 11 notes play one lane each. Lanes with their own length, step and timing; steps with strength, splits, chance and a spot on the map; grooves and 106 rhythms from around the world; saving patterns and lanes; Roll; dragging them out as MIDI.
- **Roll listens.** It picks by the sound, names the corners after what you hear, and has the next roll ready.
- **Roll only this.** Right-click any bar or value.
- **Click works on every drum.**
- **Hats and congas feel played.**
- **Save the kit as samples.**

Drums saved in earlier versions keep their old sound until you roll them.

## Built in 0.3

- **Every drum on its own output**, with one click, named after the drums.
- **Load in the top menu**: loops, recordings, single samples and the folder ciperki learns taste from.
- **Body and Texture**: Drum, Impossible, FM and Feedback; Hiss, Wires, Dust, Glass, Bubbles, Breath, Foil and Digital. Shimmer is the far end of Material.
- **Drums bend when hit hard**, through Warp.
- **Width, Attack and Sustain** for each drum.
- **One Effects tab**: Ring, Drive, Crush, Squash, Filter, Echo and Space.
- **Space** from room to spring.
- **Organic, Electronic and Experimental pick the ingredients.**
- **Six kits rebuilt**, and a Roll that covers everything.

Taken out: the separate Tone EQ (the filter and Texture tone do its job) and the length of the attack (each hit already knows its own).

## Built in 0.2

The library, dragging hits and grooves into Live, protecting drums, note length, rolls, backwards hits, pitch bend, mod wheel, pressure, a filter and an echo per drum, taking recordings apart, their grooves, learning from a sample folder, and six quality of life features.

## Ideas, not planned yet

- **Drums that break.** Hard hits wear a drum out: the skin loosens, rattles appear, cracks split the tone. Rest or a Mend button heals it.
- **Hit the drums with any sound.** A voice or guitar on another track strikes the drums instead of a stick.
- **Freeze.** Hold a note and the drum stops fading, so a cymbal hangs in the air as a chord.
- **Roll learns your taste** from what you keep and what you skip.

## Left out on purpose

- **Voice, String and tube, Friction and rattle** as sound models. Heard as sketches and not liked.
- **Unstable circuit** as a sound model. The Digital noise comes close.
- **Landscape, Slow spring, Zip and Wandering wave** as sound models. Heard as sketches, not picked.
- **MIDI learn.** Live can already map knobs to ciperki's controls.
- **From świeżo's sequencer**: smoothing, bipolar and depth, curve shapes, other step orders, the line tool.
