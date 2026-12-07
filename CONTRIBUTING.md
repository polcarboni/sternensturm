# Contributing to Sternensturm

These are the rules every change and every release must keep. Pages that
embed the web build depend on the release files and on the interface
described here.

## Releases

- Tags are exactly `vX.Y.Z`, with no suffixes.
- Every release has the assets `sternensturm.js`, `sternensturm.wasm` and
  `version.txt`, and `version.txt` holds the tag.
- A backport release is published with "Set as latest" turned off.
  Unfinished builds go out as drafts or pre-releases.

## Web build

- The `.js` file is an ES module with a default-export factory
  (`MODULARIZE`, `EXPORT_ES6`, `ENVIRONMENT=web`).
- It contains no `eval(` and no `new Function` (`DYNAMIC_EXECUTION=0`).
- The `.wasm` file loads from next to the `.js` file, with its default name.
- No threads and no `SharedArrayBuffer`.

## Output

- Each frame is complete and starts with `ESC[H`. Nothing relies on cursor
  moves, clears or scrolling.
- The frame is 100 × 31 characters (30 rows of field plus a status line),
  with lines separated by CR LF.
- Bytes go to `Module.stdout`, and `Module.sternFrame()` is called after each
  frame.
- Colours follow the **xterm-256color** standard, so any terminal or
  terminal library that supports it shows the game correctly:
  - SGR codes `0` (reset), `1` (bold), `30`–`37` and `90`–`97` (text),
    `40`–`47` and `100`–`107` (background), `38;5;n` and `48;5;n` (any of
    the 256 palette colours)
  - no true colour (`38;2;r;g;b`), no other SGR codes
- A page that embeds the web build supports all of the above. The game is
  free to use any of these colours without telling anyone.

## Input

- Input is read from `Module.sternTakeInput(cap)`.
- Keys use the kitty protocol with modifiers always 1:
  - `ESC[<code>;1:<ev>u` for lowercase letters, digits, space, 13, 27 and 127
  - `ESC[1;1:<ev>A` / `B` for Up and Down
  - `ev` is 1 press, 2 repeat, 3 release
- The game is fully playable without Left/Right, Tab, F-keys, modifier
  combinations or uppercase letters.
- `ESC[O` releases every held key and pauses the game.

## Saved data

- High scores stay in IndexedDB (`scores.pre.js`, `scores.txt`) with the same
  store, path and format, unless a migration is added.
