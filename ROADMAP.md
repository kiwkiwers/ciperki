# Plans

## Next build

1. **A panel for the modulators.** It opens at the right side and makes the window wider instead of squeezing what is there. It replaces the Motion tab and works on the Sound and the Pattern page.
   - Every modulator is a row with a small live picture and what it moves. Click it to see its settings.
   - Drag one onto anything to connect it. Everything that can take it lights up, and the same drag sets how much.
   - Point at a modulator to see what it moves. Right-click a bar to see what moves it.
2. **A more comprehensive set of modulators.** Add as many as you need, up to 16, from this set:

   | | |
   | --- | --- |
   | Yours | Four bars that you name, each moving as many things as you like. They can be automated in Live |
   | Goes by itself | LFO (more shapes, draw your own, free or in time, starts over with every hit or not, once or for ever), Drift, Rise (one slow move over 4 to 64 bars) |
   | Starts with a hit | Envelope, Dice (a new value for every hit, which can also repeat its last few), Steps (also every third or fourth hit) |
   | Follows how you play | Touch (how hard), Pace (how fast), Map (where on the map the hit lands), Bar (where in the bar it lands) |
   | Listens | Follow (another drum, the whole kit, or another track in Live) |
   | From your keyboard | Pressure, Mod wheel |

   - Every bar and value can be moved, also the ones in Detail, in the deep settings, and Silk, Wool and Polyester on their own. Now it is 23 places.
   - A modulator can move another one: how fast it goes, or how much it does.
   - Projects made before keep their nine modulators and sound the same.

3. **Soft gate**, a new Body. A tone that gets darker as it gets quieter, quickly at first and then slowly, as through a lamp and a light-sensitive resistor. Round, woody and soft.
4. **Skip**, a new effect for any drum. The first moments of a hit get stuck, like on a scratched CD, and stop dead. Some settings stutter, some buzz, some shuffle.
5. **Interference**, a new Texture. A phone next to a loudspeaker, a dimmer, a charger. Short, dry and electric.

## Built in 0.6

- **Simplify and Complicate.** One bar on every drum, with the drum as it is in the middle, over three pairs: Silk and Rust, Wool and Porcelain, Polyester and Bark. For one drum or the whole kit, by hand, by motion or by automation in Live.
- **Tiny sounds**: the Body Signal (sine pip, mains hum, modem) and the Texture Contact (click, relay, hard drive).
- **Three glitch kits** after Ryoji Ikeda and Alva Noto, each with its own rhythm, and the three minimal kits rebuilt.
- **Lilt.** Rhythms can keep the uneven timing people measured where they come from, or borrow another's.

Drums and patterns made before 0.6 sound as they did.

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
