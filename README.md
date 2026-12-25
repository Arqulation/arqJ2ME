# arqJ2ME

A libretro core, with its own standalone app, for Java ME (J2ME) phone games: the MIDP games of the
2000s, for ARM and x86 handhelds.

**In development.** The Java virtual machine runs, with CLDC 1.1's class library. Phone games don't
start yet: the phone's own classes (its screen, keys, saves and sound) come next.
[docs/ROADMAP.md](docs/ROADMAP.md) says what's done and what follows.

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

GPL-2.0-or-later: see [LICENSE](LICENSE).
