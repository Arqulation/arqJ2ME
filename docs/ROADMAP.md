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

- [x] A MIDlet's life: start, exit, its attributes, and a list when a `.jar` holds several games
- [x] Canvas, Graphics, images (PNG and baseline JPEG, and BMP and GIF, as phones read) and fonts, the keypad on a controller, a pointer for touch phones
- [x] The screen's size, by trying the game out (no file says it), and the keys' codes, with settings over them
- [x] Record stores, kept as the game's save
- [x] Commands, forms, lists, text boxes, alerts and tickers
- [x] Sound: tones and tone sequences, MIDI, WAV
- [x] Sound: AMR speech
- [x] Sound: MP3, which 15 of 600 games have
- [x] Sound: AAC, by way of FAAD2
- [x] Sound: iMelody, ring tones written out in letters
- [x] Sound as from a phone's own small speaker, as an option
- [x] Sound: Yamaha's MMF, two of its three kinds of tune with the FM voices they bring along, and its 4-bit recordings
- [x] GameCanvas, sprites, tiled layers
- [x] Connections and messages that fail at once and cleanly
- [x] Every one of the 313 games gets to its first screens or further; games replay from save
      states, and run the same on x86 and ARM
- [x] Typing text from a keyboard
- [x] Every game played for three minutes with keys at random, without a crash
- [x] 600 more games, one of each title, tried for half a minute with keys
- [x] The same results from 32- and 64-bit ARM, built for Linux and for Android, as from x86
- [x] The standalone app: games from .jar and .zip, menus, states and typing, tried on x86
- [ ] Games played through by hand

## 3. The makers' own classes

- [x] Nokia: FullCanvas, DirectGraphics, its sounds, lights and vibration
- [x] Siemens: its game, media and I/O classes, from its documents (six games check a part of them)
- [x] Samsung, Sprint and Vodafone: what the games here call
- [x] Motorola: vibration, backlight and Fun Lights, from its documents (no game here uses them)
- [ ] Motorola's game classes, worked out from games that use them, when there are some
- [ ] Sony Ericsson, when there's a game to check it with
- [x] The XML reader of JSR 172 and 280 (SAX), checked against a desktop's
- [x] A sensor for how the phone is tilted (JSR 256), by the right stick or the device's own
- [x] The web services of JSR 172, whose calls fail as they do out of reach
- [x] A place for files (JSR 75), 2 MB of it, for the games that use one
- [x] The contacts classes (JSR 75), with no lists in them, for the games that ask

## 4. 3D, and speed

- [x] What the games here use of JSR-184 (M3G): five fetch its renderer once and never draw with it
- [x] The rest of JSR-184: its scenes, files, animation and picking, and a renderer (src/phone/render.c), on our own test scenes
- [x] JSR-184 in games: 160 tried, on ARM. Every game gets 16 MB, and 32 MB with a big screen
- [ ] Mipmaps, which a game can ask about
- [x] Mascot Capsule (micro3d v3), worked out from its public classes and from the files games have: models of versions 3, 4 and 5, movements of versions 4 and 5, and lists of commands
- [ ] A recompiler, only if the slowest handheld needs one: measured, not guessed
