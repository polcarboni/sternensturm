# Sternensturm

A space shooter that runs in the terminal. Fly a small ship at the bottom
of the screen, shoot the rocks and enemy ships coming down, and beat the
bosses: three bosses, then a final boss, three times over (12 stages).

```
     ____               ____
    /    \             /    \                (-O-)
   /      \__/-----\__/      \                ' '         [S]
  /    __   /  ---  \   __    \
 /    /  \_|  ( @ )  |_/  \    \       .:
/    /      \  ---  /      \    \                 /#%#\
    /        \v---v/        \                    (#(o)#)
   /                         \                    \#%#/

                          ^
                         <A>
```

*The Watcher, out on its spider legs.*

## What you need

- **Linux** (on Windows, see [Windows](#windows) below)
- **A C++17 compiler and make**: on Debian/Ubuntu, `sudo apt install build-essential`
- **A terminal window of at least 100 columns × 31 rows.** If the window is
  smaller, the game pauses until you make it bigger.
- **Ghostty** (recommended), or another terminal that supports the *kitty
  keyboard protocol*: kitty, WezTerm, foot, recent Alacritty. These let the
  game see when a key is released, so you can hold keys to fly smoothly, move
  diagonally and steer while shooting. In other terminals the game still
  works, in a basic mode: one step per key press.

## Build and run

```sh
make        # builds ./game
./game
```

High scores are kept in `scores.txt`, next to the `game` program.

## Playing in Ghostty

### Linux

1. Install Ghostty. See <https://ghostty.org/docs/install> for your
   distribution: there are packages for many of them, or you can build it
   from source.
2. Open Ghostty and make the window large enough (100 × 31 or more). Maximise
   it, or make the text smaller with `Ctrl` + `-` (`Ctrl` + `0` resets it).
3. Build and start the game:
   ```sh
   cd path/to/game
   make
   ./game
   ```

### Windows

Ghostty has no native Windows version at the time of writing; check
<https://ghostty.org> for news. To play on Windows, use WSL (Windows
Subsystem for Linux), which runs Linux programs on Windows:

1. Install WSL with Ubuntu. In PowerShell (as administrator):
   `wsl --install`, then restart and open *Ubuntu* from the Start menu.
2. In Ubuntu, install the compiler: `sudo apt install build-essential`
3. Copy or clone the game into your Ubuntu home folder and build it with
   `make`.
4. Then either:
   - **With Ghostty, inside WSL.** On Windows 11 (and recent Windows 10),
     WSL can show Linux windows on your desktop (*WSLg*). Install Ghostty for
     Linux inside Ubuntu, as in the Linux steps above, start it with
     `ghostty`, and run `./game` in it. Held keys work.
   - **Without Ghostty.** Run `./game` straight in the Ubuntu window
     (Windows Terminal). The game works, but as far as I know Windows
     Terminal doesn't report key releases, so it plays in basic mode.

## Controls

| Key | Action |
|---|---|
| `W` `A` `S` `D` | move |
| `Space` | shoot |
| `P` | pause / resume |
| `Q` | quit (not in the web version) |
| `W`/`S` or arrows, `Enter` | choose in menus |

The field wraps around: fly off one side and you come back on the other.

## How it goes

- **Waves.** Small ships fly down among the rocks. Shoot 10 of them (15
  before a final boss) and the boss arrives.
- **Bosses.** Each boss has its own small ships, movement and attacks, and
  gets faster and more dangerous as it takes damage. After three bosses
  comes a final boss.
- **Rocks** keep falling all the time, a few more with every stage. Big ones
  break into smaller pieces.
- **Progress.** The marks in the top-left corner are the 12 bosses (`.` for
  a boss, `O` for a final boss); beaten ones turn into medals. The sky gets cloudier with
  every boss.
- **Powerups** fall now and then. Fly into one to pick it up; its time left
  shows in the top-right corner:
  - `[F]` autofire: rapid fire
  - `[P]` pierce: bullets go through what they hit
  - `[S]` shield: destroys whatever touches it (but not bosses)
  - `[X]` heavy bullets: triple damage

One hit and your ship is destroyed. After the 12th boss, round 2 starts,
harder.

## Web version

`make web` builds the version for the website, `web/game`. It's the same
game, except that **nothing quits it**: there's no EXIT in the menus, and `Q`
and `Ctrl+C` are ignored, since in a web page there's nothing to quit to.

For now it's built with the normal compiler, so you can try it in a
terminal: run `./web/game`, and close the terminal tab or window to stop it.

Where the high scores are kept is set when building:

```sh
make web                              # scores.txt in the folder the game runs in
make clean-web && make web SCORES=path/to/scores.txt
```

(After changing `SCORES`, run `make clean-web` first so it's rebuilt.)

Still to do before it runs in a browser:

- **Compile it to WebAssembly** with Emscripten: `make web WEB_CXX=em++`, plus
  the Emscripten settings, still to be decided.
- **A terminal in the page** (for example xterm.js) connected to the game.
  The game now talks to a real terminal (raw mode and reading keys in
  `src/terminal.cpp`), and its main loop in `src/run.cpp` never returns;
  both need a browser version.
- **Fetch the high scores** from the website, once you know where they'll be
  kept. `loadScores` / `saveScores` in `src/scores.cpp` are the only code that
  reads and writes them.

## Development

| Command | What it does |
|---|---|
| `make` | the game, `./game` |
| `make web` | the web version, `./web/game` |
| `make bosstest` | pick any boss and fight it (no scores), `./dev/bosstest` |
| `make skyshow` | the game plays itself through all 12 stages, `./dev/skyshow` |
| `make tools` | both of the above |
| `make previews` | design previews of the enemies, in `dev/previews/` (e.g. `./dev/previews/bosses/show`) |
| `make all` | everything |
| `make clean` | remove everything built |

```
src/          the game (config.h holds every tuning value)
dev/tools/    the sources of bosstest and skyshow
dev/previews/ the design previews
build/        compiled files
web/          the web version
```
