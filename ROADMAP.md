# Plans

## Next build

1. **A truer samba.** The samba Lilt follows the tempo, and two styles join it: partido alto and samba-enredo. Today the last sixteenth fills 33% of the beat at any tempo. In 118 solo recordings by three players it fills 27% in slow samba, 29% in partido alto and 31% in fast samba-enredo.
2. **Rhythms from animals.** A new family next to the world rhythms: click patterns of sperm whales and the drumming of wild chimpanzees, with their real timing and a few words about each. Roll gets the real speeds of woodpeckers.
3. **Tap it, get a beat.** Tap a rhythm on two keys and ciperki builds a full pattern around it.

### Notes for building

Measured shares of the beat for the four sixteenths, median over all players:

| Style | Recorded at | Shares | Recordings |
|---|---|---|---|
| Samba | 80 BPM | .248 .240 .242 .270 | 38 |
| Partido alto | 100 BPM | .243 .224 .241 .287 | 40 |
| Samba-enredo | 130 BPM | .252 .178 .251 .311 | 40 |
| The Lilt in 0.7 | | .262 .174 .232 .332 | 1 |

Each style was recorded at one tempo only, so the difference can come from the style as much as from the tempo.

The most common whale pattern has gaps of 325, 316, 175 and 159 ms: two long, two short. The set has 21 patterns. Woodpeckers strike 14 to 26 times a second, depending on the species.

Where it comes from, all on Zenodo:

- Brazilian Rhythmic Instruments Dataset, [14051323](https://zenodo.org/records/14051323), needs a credit
- Sperm whale click patterns, [4963528](https://zenodo.org/records/4963528), free of conditions
- Woodpecker drumming, [6450595](https://zenodo.org/records/6450595), free of conditions
- Chimpanzee drumming, [15175482](https://zenodo.org/records/15175482), needs a credit
- Papers on turning taps into patterns: TapTamDrum, [10265237](https://zenodo.org/records/10265237), and El Bongosero, [14877393](https://zenodo.org/records/14877393). Their data is on other sites. The page of El Bongosero names no license; the one of TapTamDrum still has to be checked. Without a clear yes, build it from the papers and our own patterns.

## Built in 0.7

- **The Motion panel.** It opens at the right and makes the window wider. Every modulator is a row with a small live picture. Drag one onto anything to connect it, and the same drag sets how much. Point at one to see what it moves, right-click a bar to see what moves it.
- **Up to sixteen modulators of 13 kinds**, and four bars of your own that can be automated in Live. New: Rise, Dice, Pace, Map, Bar, LFOs that count seconds, start over with a hit or run once, a shape you draw, Steps that move on with every third hit, and Follow for the whole kit or another track.
- **Everything can be moved**: 85 places instead of 23, with all of Detail, the deep settings and the three pairs. One modulator can change how fast another one goes, or how much of it there is.
- **Soft gate**, a new Body. **Interference**, a new Texture. **Skip**, a new effect.

Projects made before keep their nine modulators and sound the same.

Repaired: Feedback played backwards could fall silent until the project was opened again. Dragging in the picture of the sound gave no preview and no numbers. Turning Space or Spring told Live about the wrong control. Typing a second value right after a first one could lose it. A damaged project can no longer break the sound.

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
