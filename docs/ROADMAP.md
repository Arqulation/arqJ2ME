# arqJ2ME roadmap

Phone games of the 2000s, written in Java for MIDP 1.0 and 2.0. The emulator is a small Java virtual
machine in C, a class library of its own in Java (`src/lib`, compiled into `src/vm/library.inc`), and
the phone around them.

What each milestone keeps to:

- The same input gives the same run on every device, x86 or ARM. Time is the machine's own.
- Everything that changes is in one block without pointers, which is the save state.
- Everything is written from the specifications and from tests.

## 1. The virtual machine

- [x] Classes from a `.jar`, linked when the game loads; code checked before it runs
- [x] CLDC 1.1's bytecodes, with floating point that gives the same bits everywhere
- [x] Garbage collection, weak references, running out of memory and carrying on
- [x] Exceptions, class initialization, stack overflow
- [x] Threads, locks, `wait`, `sleep`, `interrupt` and timers, by the machine's clock
- [x] `java.lang`, `java.io` and `java.util`
- [x] Save states: every frame of the test programs replays byte for byte, in a second machine too
- [x] The libretro core opens a `.jar`, a `.jad`, or a `.zip` of them
- [x] The app built and run
- [x] Damaged classes and save states can't hurt the machine: `tests/vmfuzz.c`, under the sanitizers
- [x] Every class of a set of 313 games loads and passes the check of its code
- [x] Speed: the test programs run at about 450 frames a second on an RK3566 at the normal phone speed

## 2. MIDP 2.0

In the order games need them, from what a set of 313 calls:

- [ ] A MIDlet's life: start, pause, exit, its attributes
- [ ] Canvas, Graphics, images (PNG) and fonts, the keypad on a controller, a pointer for touch phones
- [ ] The screen's size and the keys' layout from the descriptor, with a setting over them
- [ ] Record stores, kept as the game's save
- [ ] Commands, forms, lists, text boxes, alerts and tickers
- [ ] Sound: tones and tone sequences, MIDI, WAV
- [ ] GameCanvas, sprites, tiled layers
- [ ] Connections and messages that fail at once and cleanly

## 3. The makers' own classes

- [ ] Nokia: FullCanvas, DirectGraphics, its sounds, lights and vibration
- [ ] Siemens: its game, media and I/O classes
- [ ] Samsung, Motorola, Sony Ericsson, and the few others games call

## 4. 3D, and speed

- [ ] JSR-184 (M3G)
- [ ] Mascot Capsule, when there's a game to check it with
- [ ] A recompiler, only if the slowest handheld needs one: measured, not guessed
