# Changelog

## 0.4.3 (2026-12-15)

Even more audio path optimization.

- Release the shared noise bus once the high conga's noise attack has
  idled instead of holding it through the body's tail.
- The output stage folds the master multiply and the guard-bit conversion
  into a single rounded shift, and skips the multiply entirely when the
  master is unity (the default). The render is bit-identical. The unity case
  drops about five instructions per output sample on the target.
- The per-voice mix keeps both scaling factors 32-bit, which trims the
  rendered path a little; the render is bit-identical.
- Drop per-sample saturating-add selection in the two-stage envelope. The
  render is bit-identical and the envelope function goes from 98 to 63
  instructions.
- Single-stage envelopes (the metallic and hat VCAs) now run a shorter
  per-sample function bound at setup that skips the second decay state.
  The render is bit-identical; the strict FM-1 worst block falls about
  3 % for about 200 bytes of code and 336 bytes of context RAM.
- Drop the tom engine body shaper's unity-drive multiply (both tom
  table entries drive at unity). Skip the clip lookup once the body is
  silent while the noise bed keeps ringing, and skip the end-gate multiply
  while the gate sits at unity. Render is bit-identical.
- The compact tom clip lookup and its table are split so the lookup inlines
  into the engine while the table stays a single flash-resident array.
- The Ring1 pulses answer from an inline rail gate: outside both PolyBLEP
  windows the corrections are exactly zero and the pulse sits on a
  saturated rail, so samples away from an edge resolve with four compares
  instead of entering the int64 edge-correction machinery.
- `ring1_pair2()` inlines at its two call sites, folding the
  second-subsample tests away in the render path, and the weighted pair
  sum drops to the unsaturating multiply whose clamp can never fire at
  these magnitudes. The render is bit-identical; full-pattern renders run
  about 19 % faster and the ring1-heavy bus masks up to about 29 %, for
  about 1.9 KB of code.
- `render_block()` zeroes the bus scratch row once when no active voice
  reads any bus field instead of running the masked bus generator per
  frame. A zero mask advances no bus state, so the render is
  bit-identical.
- The Ring1 cross-pair accumulation takes its 32-bit wrap explicitly as
  unsigned modular arithmetic instead of signed-overflow UB.
- The Ring2 oscillator step runs through the same inline rail gate as the
  Ring1 pulses and shares one out-of-line PolyBLEP slow path. The render
  is bit-identical and the bus code shrinks by about 1.7 KB.
- The Ring2 cowbell source mix stays in 32-bit arithmetic: the weights
  sum far below unity, so the three saturating multiplies and the final
  clamp become unsaturating multiplies and a plain 32-bit sum. The render
  is bit-identical.
- The cowbell skips the end-gate release multiply while the gate rests at
  unity, the same shortcut the tom takes. The render is bit-identical.
- The tom body shaper drops its post-scale clamp: the clip table tops out
  at 31858 and both entries fold a 3 % scale with their mix trim, so the
  product cannot leave int32. The render is bit-identical.
- The snare, high conga, claves, cymbal and closed and open hats skip the
  end-gate multiply while the gate rests at unity.

## 0.4.2 (2026-12-14)

Additional audio path optimization.

- The per-sample path drops clamps and branches that could never fire.
- `ring1_pair2()` takes both 2x subsamples in a single pass over the three
  pairs, sharing the increment, PolyBLEP reciprocal and pair-3 handling
  loads. The render is bit-identical and runs about 5 % faster.
- The output limiter returns early below the knee so only the over-rail
  remainder pays the knee divide. The render is bit-identical and runs
  about 1 % faster.

## 0.4.1 (2026-12-12)

Fix regression in snare sound.

- Partially revert 63d6cae so the snare keeps its 200 % rattle gain as a
  per-sample multiply after the noise high-pass instead of folding it into
  the filter's coefficients. Above unity the folded scale clipped inside the
  biquad's saturating path, which darkened and quieted the instrument sound.
  The congas keep their folded gains, their scales are under unity and
  linearly equivalent.

## 0.4.0 (2026-12-12)

Additional sound generation optimization.

- The low conga drops its inaudible noise attack (about 50 dB under the body)
  and no longer requests the noise bus.
- The toms drop their sub-octave oscillators, skipping a second oscillator
  per sample. The bass tom's 1 % mix was inaudible; the tom-tom now relies on
  its body and red-noise bed for the low end.
- The toms' 80 Hz noise high-pass is a lean one-pole instead of a biquad,
  keeping the noise bed with a gentler slope and less per-sample work.
- The tom body's soft clip uses a compact [0, 1] table instead of the generic
  ±3 curve, dropping the range reciprocal and restoring scale from the
  per-sample path.
- The bass tom drops its upper resonant mode and strike pitch overshoot,
  leaving one body per tom voice; the swept body and its clip carry the
  whole sound.
- The snare's bright rattle is bounded by a one-pole 11 kHz output low-pass,
  a cheaper roll-off than the biquad it replaces.
- The snare drops its even-term shaper, soft clip and output DC blocker,
  going straight to a symmetric clamp; A/B listening against a reference
  one-shot showed no audible difference.
- An idle two-stage envelope returns without running its attack ramp or
  decay terms, so short envelopes carried through a long voice tail cost
  nothing.
- Fold an envelope's slow decay into the fast one when both stages share a
  rate, skipping the slow term's per-sample decay and multiply for the kick,
  bass tom and conga bodies.
- A two-stage envelope's decay states start already scaled by their
  amplitudes, dropping the per-sample amplitude multiplies. A voice's tail
  ends when its scaled envelope vanishes instead of decaying a full-scale
  state, so voices clear `active` earlier — still only after their end
  gates have closed.
- A two-stage envelope's per-sample path avoids the saturating level add.
- The claves rings its fixed 2450 Hz body directly, skipping the generic
  body's pitch branch its table entry never uses.
- Stages that idle before the rest of their voice—the snare body, the conga
  attack, and the tom's noise bed—skip their generator and filter once idle,
  feeding zero into the mix instead.
- Add `KRYPTON_OPEN_HAT_PRIORITY` to give the open hi-hat priority if
  both open and closeed hats are triggered in the same pattern column.

## 0.3.0 (2026-12-10)

External clock sync and sound generation optimization.

- Add support to external MIDI clock. `krypton_set_tempo(ctx, 0, 0)` selects
  an external 24-PPQN clock, driven one tick at a time by `krypton_clock_tick()`.
- Switching clock sources mid-step restarts the step in play on the new grid,
  and start/stop clear the clock counters.
- `krypton_select_rhythm()` takes a single packed value. `KRYPTON_RHYTHM`
  `(group, variation)` builds an arbitrary pair based on group and variant.
- The pattern view reports the asserted panel buttons: `group_buttons` for the
  held rhythm-button mask and `variation_buttons` for the held A/B/C bitmask,
  while `group` and `variation` keep reporting the resolved winners.
- The cymbal's per-sample path drops several multiplies: the branch, slow and
  strike gains are folded into the biquad coefficients, the squared-source
  difference-band high-pass/low-pass cascades become single band-pass biquads,
  and the separate white-noise wash is removed.
- Skip the redundant 64->32 saturating clamp on products that cannot overflow.
- Drop the rimshot's unused Ring1 bus requirement so the bus is not computed
  and mixed for a voice that never reads it.
- Add optional pre-compute of the Ring1 bus and the cymbal's filter-chain,
  trading memory for CPU on constrained systems (disabled by default).

## 0.2.0 (2026-12-07)

Instrument recalibration against reference recordings and sequencer refinements.

- The cymbal is reworked as three shaped VCA paths: a fast ting, a low-passed
  strike burst and the slow body.
- The rimshot is reworked as a clamped bridged-T ring, retuned to an 8.5 ms
  ring with a 0.8 ms forced attack.
- The bass drum gains a trigger feedthrough click summed after the saturator
  and DC blocker.
- The low tom gains the tom tom's longer noise tail, running to about 726 ms.
- Swing displacement is spread evenly within each eighth-note pair, keeping
  the eighth-pair lengths and off-beat onsets unchanged.
- Rhythm selections now apply during a running fill. A group change swaps to
  the new group's figure at the current step and a queued NEXT_CYCLE selection
  takes over when the fill ends.
- Reverb damping adjusted for higher frequencies; cymbal instrument gain
  adjusted.

## 0.1.0 (2026-12-05)

Initial version with twelve analogue percussion voices and 48 rhythms.
