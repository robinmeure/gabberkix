# GABBERKIX 1.2

A step sequencer, on a screen of its own: the kick and ten Detroit-909 drums.

- **SEQ opens the sequencer**, laid out as on Roland's TR-8S and TR-6S: the sixteen white keys are the sixteen steps, and
  **PLAY** runs the pattern. Tap a step to turn it on or off. Hold a step and turn **K1** for its pitch, **K2** for its
  level, **K3** to accent it. **GRP.A**, which SEQ used to open, is now **SEL + SEQ**.
- **Eleven tracks, on the black keys**: BD (the kick), SD, LT, MT, HT, RS, CP, CH, OH, CC, RC. The Detroit-909 drums are
  the MIT-licensed recordings from [mdolancode/Detroit-909](https://github.com/mdolancode/Detroit-909), pinned and
  hash-checked in `app/drums/assets/detroit-909`; a closed hat chokes an open one.
- **Eight patterns, each with a variation A and a variation B.** **K1** chooses the pattern, **K2** the variation,
  **K3** sets the shuffle and **K4** how loud an accented step is. With **SEL** held: **K1** sets the last step, **K2**
  chains A and B, **K3** copies the variation over the other, **K4** clears it. A pattern or variation chosen while
  playing is taken at the end of the loop.
- **The steps follow the clock**, your own tempo or an outside one: a step is six of the 24 pulses in a beat.
- **The patterns are kept** over a power-off and an update, apart from the presets, which are not touched by them (and
  are the only thing in the backup file). Edits autosave to the current slot once GABBERKIX is quiet, including drum
  tails. Failed saves remain pending and are retried. Bare SAVE on the sequencer screen opens Duplicate and Restore
  Factory actions; it does not replace the existing kick-preset gesture.
- Pattern 1A is a kick on every beat, so PLAY sounds as it did in 1.1.

Identity `FM-1_818010200` (pattern `FM-1_818XXYYZZ`). The presets from 1.0 and 1.1 stay as they are.
