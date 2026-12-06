// Runs inside the module before the game's main() (em++ --pre-js).
//
// The game keeps its high scores in a plain file, SCORES_FILE =
// /sternensturm/scores.txt (5 lines "NAME SCORE"), read by loadScores() at start
// and rewritten by saveScores() after a new high score: src/scores.cpp,
// unchanged. Here that folder is an IDBFS mount: a folder kept in the
// browser's IndexedDB. So the scores belong to this browser on this device
// (like a save file), they survive reloads, and nothing is sent anywhere.
//   - before main(): copy the saved folder from IndexedDB into memory
//     (the run dependency makes main() wait for it)
//   - autoPersist: each time the game closes the file, it is saved back
// If IndexedDB is not available (some private windows), the game still
// runs; the scores then last until the page is closed.
Module.preRun = [].concat(Module.preRun || [], () => {
  FS.mkdir('/sternensturm');
  FS.mount(IDBFS, { autoPersist: true }, '/sternensturm');  // also the IndexedDB database name
  addRunDependency('sternensturm-scores');
  FS.syncfs(true, (err) => {
    if (err) console.warn('sternensturm: high scores not loaded', err);
    removeRunDependency('sternensturm-scores');
  });
});
