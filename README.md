# arqJ2ME

A libretro core, with its own standalone app, for Java ME (J2ME) phone games: the MIDP games of the
2000s, for ARM and x86 handhelds.

**In development.** Most games start and get to their menus or into play, with sound, saves and save states. Games
that draw in 3D don't run yet.
[docs/ROADMAP.md](docs/ROADMAP.md) says what's done and what follows.

## Playing

- **Files:** a game's `.jar`, or its `.jad` with the `.jar` beside it, or a `.zip` of both. Some games need settings that
  only their `.jad` has: the core knows a few that are often lost, and the log says when a game asks for another. Your
  files are never changed, and a `.jad` of your own comes first.
- **Text fields** take the number keys, as on a phone, or a keyboard. In RetroArch, turn Game Focus on first (Scroll Lock),
  or letters also work as RetroArch's own keys.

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

GPL-2.0-or-later: see [LICENSE](LICENSE). The phone's text is drawn with Inter, under the SIL Open Font
License 1.1 (`arqulators/LICENSES/OFL-1.1.txt`).

The AMR decoder's trained tables (`src/phone/amr-tables.inc`) are from opencore-amr, under the Apache License 2.0
(`LICENSES/Apache-2.0-opencore-amr.txt`); the decoder is arqJ2ME's own. That license goes with version 3 of the GPL
and not with version 2, so a built core or app, which has the tables in it, is under GPL-3.0-or-later.
