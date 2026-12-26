# How the ears were taught

`Ears.h` holds the weights of a small network (153 inputs, 88 and 40 neurons, 9 kinds of drum) that hears several drums in one hit.

1. `loops.cpp` builds practice loops from single labelled hits: random kits and patterns, overlaps, rooms, compressors, old records and small speakers. For each hit that `Listen.h` finds, it writes what the network will see and which drums were really audible.
2. `train.py` trains on those rows and writes `Ears.h`.

The single hits are not included. `loops` expects them as one file of 48 kHz mono floats plus a text file with one line per hit: kind (0 to 8), offset, length, source.

```
g++ -O3 -march=native -ffast-math -std=c++20 -DCIP_NO_EARS -o loops loops.cpp
./loops hits.bin hits.txt 8000 1 rows.bin
python3 train.py rows.bin --check other-rows.bin --out ../Ears.h
```

Built without `-DCIP_NO_EARS` and given `-` instead of a file name, `loops` scores the current ears.
