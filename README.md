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
The game pauses when the window loses focus (in the browser: clicking
outside the game or switching tabs); press `P` to resume.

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

The website version is the same game, except that **nothing quits it**:
there's no EXIT in the menus, and `Q` and `Ctrl+C` are ignored, since in a
web page there's nothing to quit to. It comes in two builds:

- `make web`: built with the normal compiler, to try it in a terminal
  (`./web/game`; close the terminal tab or window to stop it). Its scores
  file is `scores.txt` in the folder it runs in, or `make web
  SCORES=path/to/file` (run `make clean-web` first after changing it).
- `make wasm`: the WebAssembly build for the browser, below.

### WebAssembly build

```sh
make wasm          # with Emscripten (em++) installed
make wasm-docker   # without: builds in the emscripten/emsdk:7.0.1 Docker image
```

It makes three files, and **every GitHub Release carries them** (attached by
`.github/workflows/release.yml` when a `v*` tag is pushed; the names never
change):

| File | What it is |
|---|---|
| `web/sternensturm.js` | the loader, an ES module |
| `web/sternensturm.wasm` | the game |
| `web/version.txt` | its version, e.g. `v1.1.0` (also shown small in the main menu) |

It's built from the same sources as the terminal game, except
`src/terminal.cpp`, which is replaced by `src/web/terminal.cpp`: the page
does what the terminal did.

**The page's side (keep this stable).** The module's default export is
`createModule(options)`, and the page passes:

```js
import createModule from './sternensturm.js';

createModule({
  stdout(byte) { ... },        // the game's output, one byte per call: ANSI frames
  stderr(byte) { ... },
  sternFrame() { ... },        // the frame written so far is complete: show it
  sternTakeInput(cap) { ... }, // return waiting key bytes as a string (at most cap)
});
```

- **Output.** The game draws whole frames with ANSI escape codes, each
  starting at the top left (`ESC [ H`). The page collects the bytes from
  `stdout` and shows the frame when `sternFrame()` is called. Colours are
  standard xterm-256color (any of the 256 palette colours, no true colour;
  see CONTRIBUTING.md), so the page must support all 256.
- **Input.** The page turns keydown / keyup into the bytes Ghostty sends
  (kitty keyboard protocol), so held keys work:
  `ESC [ <code> ; 1 : <event> u` with event 1 / 2 / 3 = press / repeat /
  release, arrows `ESC [ 1 ; 1 : <event> A` / `B`, and `ESC [ O` when the
  page loses focus. They're handed over by `sternTakeInput(cap)`.
- **Timing.** The game's loop never returns; built with Asyncify, it hands
  control back to the browser between frames, so the page stays responsive.
- **Size.** The field is 100 × 31 characters; the page scales it to fit.

**High scores** are kept in the browser's IndexedDB (database
`/sternensturm`, file `scores.txt`; `src/web/scores.pre.js`): per browser and
device, they survive reloads, and nothing is sent to a server. Without
IndexedDB (some private windows) they last until the page is closed.

**Serving it.**
- Content Security Policy: the loader uses no `eval` / `new Function`, so
  `script-src 'self' 'wasm-unsafe-eval'` is enough.
- The `.wasm` file must be served as `application/wasm`. nginx's standard
  `mime.types` includes it; if yours doesn't:
  ```nginx
  types { application/wasm wasm; }
  ```

## Development

| Command | What it does |
|---|---|
| `make` | the game, `./game` |
| `make web` | the web version for a terminal, `./web/game` |
| `make wasm` / `make wasm-docker` | the WebAssembly build, `web/sternensturm.*` |
| `./dev/web-preview.sh` | build the WebAssembly version and play it in the browser, http://127.0.0.1:8000/ |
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
src/web/      the browser parts of the WebAssembly build
web/          the web builds
```
