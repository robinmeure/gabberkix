# Sequencer code review: remediation plan

Status: implemented in the working tree and covered by the host regression suite and production firmware build.
The `.rfm1` build could not run locally because Emscripten's `emcc` is unavailable; its licence inputs are verified
in source.

Scope: the eleven-track firmware reviewed against `8557faf`, including the then-untracked sequencer and drums.
The two review passes reported 14 findings, 11 distinct after counting the master ceiling, MIDI Start and
hi-hat ordering once each. This is an implementation plan, not a record of fixes already shipped.

## 1. Stop losing pattern edits

Start here: a failed write currently looks like a successful save, and a reboot loses the edit.
Keep the existing 968-byte, eight-pattern bank and the [two-copy flash store](../base/device/storage.c).
No migration, extra flash sectors or change to preset-only USB backups is needed.

| Finding | Change | Acceptance test |
| --- | --- | --- |
| Failed save clears the dirty flag (high) | In [pattern persistence](../app/app.c), clear dirty and show `SAVED` only after a verified successful write. On failure keep the live edits, show `SAVE FAILED`, and retry with backoff when safe. | Inject `flash_fail 1`, edit, let the save fail, clear the fault **without another edit**, and wait for retry. Reboot: the edit is present. In a separate run, cut power during the write: the previous committed bank still loads. |
| Debounce can expire in the edit's own frame (medium) | Sample the time after input. Use wrap-safe elapsed time; retain the two-second debounce from the **last** edit. | Make an edit across a millisecond tick, then another just before the deadline. No early write; exactly one write after the final debounce. Repeat across timer wrap. |
| Flash writes can interrupt drum tails (medium) | Use the same audio-quiet check for deferred pattern and settings writes: stopped, no recent kick, no active sample voices, and no backup in progress. Read audio activity safely from the main loop; never write flash from the audio interrupt. | With a save already pending, stop a crash-only pattern. No erase during the tail; the pending write succeeds once quiet. Ordinary Stop must **not** cut off the crash. |

**Approved save workflow, built on this fix:** Edit the current slot in RAM and autosave it in place.
Browsing another track, variation or pattern must not lose or save over those edits. Show `UNSAVED` on edit and
`SAVE PENDING` while waiting for quiet; do not imply a pending edit survives power loss. A valid saved bank
wins over firmware defaults on boot or update. Booting or browsing an untouched factory bank must not write it.

As a separate change, use a bare **SAVE** tap on SEQ for **Duplicate to...** and **Restore Factory**.
Duplicate both variations, all tracks and locks, shuffle, accent and chain; confirm the destination before
replacement, then edit the copy. Restore Factory on slot 1 restores only that slot, after confirmation.
Reuse the [factory initialization](../app/seq/seq.c), not a second definition of the groove. Keep
**SAVE + white key** for kick presets and **SEL + K3** for variation copy. Verify by duplicating 1 to 3,
editing 3, rebooting, and restoring 1: slot 3 must stay unchanged. Cancel must change neither slot.
The audio interrupt must never see half a copied or restored pattern.

## 2. Make transport and drum dispatch deterministic

| Finding | Change | Acceptance test |
| --- | --- | --- |
| Unbounded external-clock catch-up (high) | Replace the missed-pulse loop in [the audio callback](../app/app.c) with arithmetic advance. Let [the sequencer](../app/seq/seq.c) own loop and A/B rules. Handle partial steps and the first pending pattern change, then skip complete loops without constructing discarded hits. | Compare position, pulse phase, pattern, variation and **next audible hit** against a pulse-by-pulse reference. Cover unequal A/B lengths, a queued change and a one-hour gap at 120 BPM (172,800 pulses). Work in the callback must not grow with the gap. |
| Old shuffled hit survives MIDI Start (high) | Cancel delayed events from the old transport on fresh Start. Do not reset the playhead on Continue. | At 60 BPM and 75% shuffle, send Start after step two is queued but before its snare sounds. No sequenced hit before the first new clock; that clock plays step one. Separately verify Stop/Continue resumes in position. |
| Straight and shuffled hats disagree (medium) | Schedule a single timestamped step mask with its trigger parameters, not one queue entry per voice. Use the same dispatch rule for immediate and delayed steps: simultaneous CH+OH resolves to CH; a later CH still chokes a ringing OH. | Compare audio from CH+OH against CH alone at the same onset, both straight and shuffled, with and without BD. Also trigger OH on an earlier step and verify its tail ends at CH. |
| Panic leaves samples ringing (high) | Reset [active sample voices](../app/drums/drums.c), kick state and pending triggers on panic. Keep this distinct from musical Stop. | Panic during a crash with a shuffled hit pending. The next rendered block and subsequent blocks are silent until a new trigger. |

## 3. Enforce the output contract without changing the kick sound

- **Accented drums bypass the master limiter (high).** Sum kick and drums before the existing
  [master limiter](../app/kick/kick.c); keep MASTER volume after it. At +12 dB accent the encoded snare
  plus low tom reaches 2.02 times full scale before protection, even without BD. At unity MASTER, capture
  the actual output for snare alone, snare + low tom, and all tracks. No sample may exceed the documented
  -0.3 dBFS ceiling (allow one output quantization count). Compare a kick-only render against the pre-change
  output and listen to a dense pattern for excessive gain reduction.
- **Kick level lock is described as output gain (medium).** Preserve its pre-distortion behavior and stored
  values. Label it as kick input level in the UI and [manual](../README.md); don't move it after distortion.
  A saved pattern with a -18 dB lock must render the same kick-only audio as before.

## 4. Fix live editing and screen cost

- **Held step changes the wrong track (medium).** Capture the edit target on key-down, not release.
  Hold a BD step, select SD, release: only BD changes. Repeat with a held lock edit: neither track toggles.
- **Short A/B chains cause full LCD redraws (medium).** In [the frame loop](../app/app.c), invalidate only
  the playing/queued indicators and changed step region. At 300 BPM with one-step A/B variations, verify all
  20 transitions per second are represented without a full-screen draw per transition. Check the white-key
  lights, playhead and queued-pattern indicator still agree.

## Delivery and release checks

Land persistence reliability first, then the approved pattern actions. The transport and mixer fixes can be
tested independently; neither should wait on the new SAVE menu. For each fix, first capture the failure in
the nearest existing [host script](../app/tests/) or [sequencer logic tests](../tools/seq_test.c).

Before release:

1. Run `sh tests/run_tests.sh` and `sh build.sh` from the repository root in WSL/Linux. Boot with a bank saved
   by the reviewed firmware and confirm the grooves survive the upgrade.
2. Repeat strict 240 MHz emulation: 300 BPM, all eleven tracks, +12 dB accent, maximum shuffle, chained
   two-step variations and randomized kicks. Confirm the loaded pattern, kick/drum counts and randomizations
   before accepting the timing. The review run registered 217 kicks, 2,170 drum hits, seven randomizations,
   a 2,385 us peak and zero late blocks. Record peak time and late blocks; require zero late blocks and a
   peak below the 5,805 us deadline. Investigate any regression against the baseline, not just overruns.
3. Run clock-gap recovery and one-step A/B redraw as **separate** stress cases. Confirm on an FM-1 that
   restart doesn't drop audio, saving waits for the crash tail, and the final mix stays clean. Record device
   results separately: the emulator baseline is not hardware proof.
