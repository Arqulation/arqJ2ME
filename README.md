# arqJ2ME

A libretro core, with its own standalone app, for Java ME (J2ME) phone games: the MIDP games of the
2000s, for ARM and x86 handhelds.

**How well it runs.** About 25,000 different games and programs were each run for half a minute with scripted keys while it was
made. About 94 of 100 answered the keys. Most of the others that were looked into are damaged copies, lack files or settings, or need
a server that's gone. Few games have been played through by hand. [docs/ROADMAP.md](docs/ROADMAP.md) says what's done and what follows.

## Playing

- **Files:** a game's `.jar`, or its `.jad` with the `.jar` beside it, or a `.zip` of both. Some games need settings that
  only their `.jad` has: the core knows a few that are often lost, and the log says when a game asks for another. Your
  files are never changed, and a `.jad` of your own comes first.
- **On-screen keyboard:** R3 (F10 in the app) opens the phone's keys over the picture, and letters too while there's something to
  write. Each stick moves over half of it, and L2 and R2 press; or use the D-pad and A, or touch it. R3 or Select closes it.
  **On-Screen Keyboard**, under Input, picks another button, or Off, when R3 is the phone's Clear key. **Two-Thumb Typing** is for a
  controller without sticks. **Keyboard Opacity** sets how much the keys hide, and **Keyboard Position** puts them at the bottom or
  the top; the arrow in the keyboard's corner moves it by touch. **Keyboard Typing Buttons** picks L and R or L2 and R2 to press the keys.
- **Text fields** take the number keys, as on a phone, the on-screen keyboard, or a keyboard. In RetroArch, turn Game Focus on first (Scroll Lock),
  or letters also work as RetroArch's own keys.
- **Screen and keys:** a game's files don't say which phone it was made for, so it's tried out for a moment when it's
  loaded, for its screen size and its maker's key codes. That takes a second or two on a slow handheld, and ten or more for a few, with
  "Preparing this game for its first start" on the screen meanwhile, but only the first time: what was found is kept in `arqJ2ME screens.txt` in the save folder. Settings under System and Input go over both.
- **Kept files:** a few games keep files on the phone, as worlds they've built. Those are in `<game>.files` in the save folder,
  beside the usual save.
- **Keys in the app:** arrows and Return, F1 and F4 for the soft keys, Escape for the menu.
- **Sticks:** the left one presses the directions, unless **Left Stick as D-Pad**, under Input, is off. The right one presses
  2, 4, 6 and 8.
- **Touch:** in a game that's only played by touch, the sticks or the D-pad move a pointer, and A or R2 touches. In other touch games
  for a big screen, moving the right stick brings it up, and R2 touches. It also comes up in any touch game that ignores a few key
  presses in a row, as a menu that waits for a tap does. **Touch Pointer**, under Input, has it in any game, or in none.
- **Tilting:** in a game played by tilting the phone, the right stick tilts it, or the device's own motion sensor while the stick is
  let go. **Tilt the Phone With**, under Input, picks one of them, or neither.
- **Sound From**, under Audio, makes it sound as from the small speaker of a phone.

### Known problems

- The screen size is a guess for games that fit any screen. Some made for a small phone get a bigger one and look tiny in it, and a few
  get one that's too small and cuts pictures off. **Screen Size**, under System, sets it by hand.
- Sound in AMR-WB, QCP, WMA, PMD or MCDF is silent. Few games have it.
- Games in 3D with JSR 184 are new here. Most of the 160 tried so far draw as they should, but few have been played far. So do most of the 140 tried that use Mascot Capsule, with models of versions 3 to 5. A phone maker's own 3D doesn't run.
- Of Motorola's own classes only the lights and vibration are there, and of Sony Ericsson's none, for want of games that use
  them.
- Games that need a server that's gone can't be played, and nothing is sent: a text message a game sends fails, as without
  a signal.
- Yamaha MMF tunes use the instruments in the file. Drum recordings built into Yamaha's chips are replaced with our own drums, at the pitch, length and loudness the file gives.

## Legal

- **Your own games.** arqJ2ME comes with no games and doesn't download any. Play only games you own.
- **Independent.** arqJ2ME is not affiliated with or endorsed by Oracle or any phone's maker. Java is
  a trademark of its owner.

## Building

    git submodule update --init
    cmake -S . -B build
    cmake --build build --target arq_j2me_libretro

No JDK is needed: the class library is in the repository compiled. After a change in `src/lib`,
`tools/mklib.py` compiles it again (with a JDK), and `tools/mklib.py --check` tells whether that was
done. `tools/mktests.py` does the same for the test programs, and `tests/check.sh` runs them.

## License

arqJ2ME as a whole is under GPL-3.0-or-later: see [LICENSE](LICENSE). It has tables under the Apache License 2.0 in it, which
goes with version 3 of the GPL and not with version 2. arqJ2ME's own files, taken by themselves, are GPL-2.0-or-later, as each
says at its top (`LICENSES/GPL-2.0.txt`).

The phone's text is drawn with Inter. Its Chinese, Japanese and Korean letters
(`src/phone/letters.bin`) are made from Noto Sans CJK (© 2014-2021 Adobe), and its Hebrew, Arabic, Thai and Devanagari
ones (`src/phone/scripts.ttf`) from Noto Sans (© The Noto Project Authors). All are under the SIL Open Font License 1.1
(`arqulators/LICENSES/OFL-1.1.txt`).

AAC sound is read by FAAD2 (`deps/faad2`), under GPL-2.0-or-later. Code from FAAD2 is copyright (c) Nero AG, www.nero.com

MP3 sound is read by dr_mp3 (`arqulators/deps/audio`), by David Reid, based on minimp3: public domain or MIT-0.

The AMR decoder's trained tables (`src/phone/amr-tables.inc`) are from opencore-amr, under the Apache License 2.0
(`LICENSES/Apache-2.0-opencore-amr.txt`); the decoder is arqJ2ME's own.
