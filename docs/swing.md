# Swing

This page collects what the library knows about the KR-55 Swing Beat control:
the panel behavior, the ROM evidence that constrains the timing model, the
implemented sequencer rule, and the parts that are still uncertain.

Related material: [rhythm patterns](rhythms.md), [public API](api.md),
[validation](validation.md) and [references](references.md).

## What is verified and what is not

The labels used below are:

- **[Verified: manual]** — stated by the KR-55 owner's manual.
- **[Verified: schematic]** — visible in the service-schematic block diagram
  or the KLM-198 logic sheets.
- **[Verified: ROM]** — read from the mask-ROM dump and cross-checked against
  the owner's-manual rhythm chart.
- **[Inference]** — follows from the verified facts, but was not directly
  measured.
- **[Design choice]** — a library implementation decision, not a claim that the
  original hardware does exactly this.
- **[Speculative]** — plausible, but not established by the available
  schematic or by a measurement.

| Claim | Status | Source |
|---|---|---|
| Swing is an adjustable knob with `SWING ONLY` / `ALL RHYTHMS` modes, and holding the Swing button with a higher group applies its effect to that group. | Verified | Owner's manual; schematic diode matrix |
| Some rhythm groups force swing on. In the KLM-198 diode matrix, only Group 10 (`SWING 1/2/3`) connects to the `TO SWINGER` line. Group 9 does not. | Verified | Owner's manual; service schematic |
| There is one tempo oscillator/divider chain feeding the ROM; the swing control sits in that clock path, and there is no second clock or pattern-selected divider tap. | Verified | Service-schematic block diagram; KLM-198 |
| The `3 BEAT / 5 BEAT` controls only reset the step counter for meter; they do not change swing resolution. | Verified | Service schematic |
| Group 10's off-beat hits are on even 16th steps; Rock 1, Samba and Mambo are predominantly or entirely on the even-step eighth-note grid; Rock 7 and Disco 1 contain continuous 16ths including odd steps. | Verified | Mask ROM; owner's-manual chart |
| The original hardware delays the second eighth-note pair so that Group 10, Rock 1, Samba and Mambo can swing while still fitting the even-step ROM data. | Inference | From the verified ROM, manual and schematic facts above |
| The maximum original displacement is `D ≈ 0.84L` (71:29) or `D ≈ 0.667L` (2:1). | Speculative | The 71:29 figure is documented in the Cherry Audio KR-55C user guide, not measured on a 1979 KLM-198 |
| The hardware stretches both 16ths of the on-beat eighth equally, rather than only the second 16th. | Speculative | Chosen here because it sounds better and is consistent with the pair totals; not bench-verified |
| The alternating swing phase is derived from A0, A1 or another divider node. | Speculative | The low-resolution KLM-198 scan does not make the pin-level trace readable |

## Panel control

**[Verified: manual]**

The Swing Beat control is a Q16 amount from `0` (straight) to `65536`
(maximum). `krypton_set_swing()` writes that amount; `krypton_set_swing_mode()`
selects the panel switch position:

- `KRYPTON_SWING_ONLY`: swing applies to the Swing group (Group 10).
- `KRYPTON_SWING_ALL_RHYTHMS`: swing applies to every group.

The amount itself is independent of the switch. A zero amount means straight
timing even when a swing mode is selected.

Holding the Swing button while selecting another group also applies the swing
amount to that selection. This follows the wired-OR diode bus: every held
button contributes its `SWING` line, not just the button that wins the ROM
address.

**[Verified: schematic, approximation: design choice]**

The control follows a reverse-log (C-taper) panel characteristic. The library
uses a 17-point piecewise-linear approximation, sampled from the log curve and
interpolated in integer arithmetic. Half travel reaches the classic 2:1
triplet; full travel targets the 71:29 maximum documented in the Cherry Audio
KR-55C guide. The 2:1/71:29
end-points are a calibration target, not a measurement of a specific original
unit.

## Hardware basis

**[Verified: schematic]**

The service-schematic block diagram shows one clock path:

```
TEMPO OSCILLATOR -> DIVIDER -> ROM
```

`SWING VR` and the `SWING` switch feed a `SWING BEAT CONTROL` block whose
output goes to that divider (and to the intro/fill-in logic). The
`3 BEAT / 5 BEAT CONTROL` block only resets the step counter for meter; it does
not select a different clock resolution.

Important consequences:

- There is one global swing timing law. The schematic shows no second clock,
  no divider-tap selector and no pattern-dependent clock-resolution mode.
- Group 10 (Swing 1/2/3) has an extra switch contact on the diode matrix
  marked `TO SWINGER`. It enables the swing circuit automatically. Group 9
  (Fox Trot / Shuffle / March) does not connect to that line.
- In `SWING ONLY`, the auto-swing signal gates swing on for Group 10 and off
  for the other groups. In `ALL RHYTHMS`, the same timing modification applies
  globally. A held Swing button also asserts the swing bus for the selected
  group.
- The 4013 divider/counter chain is a single fixed chain: the divide-by-two
  stage feeds the ROM chip-select and the 5-bit step counter. The ROM is a
  16th-note grid; no pattern selects a faster or slower step clock.

**[Speculative]**

The exact pin-level trace through the 4013/4081 divider network is not readable
from the commonly available low-resolution KLM-198 scan. In particular, whether
the alternating swing phase is derived from A0, A1 or another divider node, and
on which edge the delay is inserted, has not been bench-verified. The timing
model below is therefore based on the block diagram, the ROM and the audible
constraints of the panel behavior, not on a traced net list.

## ROM evidence

**[Verified: ROM]** — all positions are zero-based 16th steps within the stored
pattern.

| Pattern | Hit positions that matter | Notes |
|---|---|---|
| Swing 1 cymbal | `0, 4, 6, 8, 12, 14` | Downbeats on `0, 4, 8, 12`; off-beat eighths on `6, 14` (the `&` of beats 2 and 4). |
| Rock 1 HH1 | `0, 2, 4, 6, ...` | Straight eighth notes on the even-step grid. |
| Samba | even steps only, in all three banks | Includes the eighth-note hi-hat and the Latin syncopations. |
| Mambo | even steps in banks A/C; bank B adds hi-hat flams at `3` and `19` | Predominantly an eighth-note grid. |
| Rock 7 HH1 | continuous 16ths, including odd steps | The pattern that exposes the difference between 8th-pair and 16th-pair swing. |
| Disco 1 HH1 | continuous 16ths, with gaps at `15` and `31` | Same exposure as Rock 7. |

**[Inference]**

Group 10's off-beat hits are on even steps, and Rock 1/Samba/Mambo are also on
the even-step grid. A model that only delays odd 16ths leaves those patterns
straight, which contradicts the purpose of Group 10's `TO SWINGER` line. The
most consistent reading is that the hardware delays the second eighth-note pair
(`steps 2-3, 6-7, 10-11, ...`) relative to the first pair
(`steps 0-1, 4-5, ...`).

This is an eighth-note-pair feel, not alternating 16th-note swing. It is a
strong inference from the verified facts, not a direct oscilloscope
measurement.

## Implemented timing model

This section describes the library. It is a [design choice] where the hardware
detail is not pinned down.

The sequencer works on a straight 16th-note step of length `L` samples. When
swing is active, each four-step group is treated as two eighth-note pairs:

```
on-beat pair:   step 0 = "1"        step 1 = "e"
off-beat pair:  step 2 = "&"        step 3 = "a"
```

Let `q` be the taper output after the 17-point table interpolation. It is a
fraction of a straight eighth note. The whole-sample pair displacement is:

```
D = round(2 * L * q)
```

The first pair gains `D` samples in total and the second pair loses the same
`D`, so the four-step group keeps its exact straight length:

```
(2L + D) + (2L - D) = 4L
```

The library splits the displacement evenly inside each eighth:

| Step | Position | Duration |
|---:|---|---|
| 0 | 1 | `L + D/2` |
| 1 | e | `L + D/2` |
| 2 | & | `L - D/2` |
| 3 | a | `L - D/2` |

At the integer level the odd sample of an odd `D` is handed to one of the two
sixteenths in each pair, so the two within a pair differ by at most one
sample. `latch_step()` in `src/kr55_pattern.c` adds the two halves to phases
0 and 1 and subtracts them from phases 2 and 3.

The off-beat eighth therefore starts late by exactly `D` samples, while the
two sixteenths inside each eighth remain nearly equal.

### Calibration

**[Speculative for the original hardware]**

The current maximum comes from the range documented in the Cherry Audio
KR-55C guide: 71:29 for the
eighth-note pair, about 2.45:1.

| Setting | `q` | `D` | Durations `[1, e, &, a]` | Pair ratio |
|---|---:|---:|---|---:|
| straight | 0 | 0 | `[L, L, L, L]` | 1:1 |
| half travel | 1/3 | `0.667L` | `[1.333L, 1.333L, 0.667L, 0.667L]` | 2:1 |
| full travel | ~0.42 | `0.84L` | `[1.42L, 1.42L, 0.58L, 0.58L]` | ~2.45:1 |

At 120 BPM, `L = 125 ms`, so half swing starts the off-beat eighth at about
333.3 ms instead of 250 ms; full swing starts it at about 355 ms.

**[Verified: schematic] / [Design choice]**

The real machine's analog tempo drops slightly at high swing because the swing
network sits in the clock path. The library deliberately keeps every four-step
group's length exact, so the average tempo does not drift. This is a modeling
decision, not a claim that the analog clock is drift-free.

### External MIDI clock

**[Design choice]**

When the sequencer follows an external MIDI clock
(`krypton_set_tempo(ctx, 0, 0)` and `krypton_clock_tick()`), the amount knob is
ignored and swing is locked to the half-travel 2:1 triplet. The Swing Beat
switch and a held Swing button still decide *which* patterns swing; only the
amount is fixed. The 24-PPQN schedule, the 8/8/4/4 clocks and the sample-accuracy
contract are on [midi.md](midi.md#swing-under-the-external-clock). The variable
taper above remains the behaviour of the internal sample clock.

## Why the symmetric split was chosen

**[Design choice]**

An earlier implementation lengthened only the second 16th of the first pair and
shortened only the second 16th of the second pair:

```
asymmetric: [L, L + D, L, L - D]
```

That model is also consistent with the pair totals, but at full swing it makes
the last 16th only `0.16L` long. On continuous 16th hi-hats such as Rock 7 and
Disco 1 it sounds like a stutter rather than a useful shuffle.

The symmetric split keeps the same eighth-note pair lengths and the same
off-beat-eighth delay, so Rock 1, Samba, Mambo and Swing 1 keep their shuffle,
but the two 16ths inside each eighth stay close together. It is the model the
library implements. It is still a modeling choice within the possible divider
behavior, not a pin-level tracing of the KLM-198 divider.

## Rejected or unsupported models

- **Alternating 16th-note swing** (`L+d, L-d, L+d, L-d`): this delays odd
  steps and leaves the even-step Swing, Rock 1, Samba and Mambo hits straight.
  It contradicts the verified ROM data and cannot explain Group 10 auto-swing.
  The Cherry Audio KR-55C guide describes this kind of every-other-16th swing
  (50–71% range); it is useful as an emulator reference, but it does not match
  the original ROM's even-step Group 10 and Rock 1 patterns.
- **Pattern-dependent double-time clock**: no schematic support. The block
  diagram has one divider and no pattern-selected clock tap or divide-by-two
  bypass. `TO SWINGER` is an enable line, not a resolution switch.
- **Per-pattern swing amount or per-pattern mode**: not supported by the panel
  or schematic. The only pattern dependence is whether Group 10 asserts
  `TO SWINGER` and whether the switch is `SWING ONLY` or `ALL RHYTHMS`.

## Remaining questions

**[Speculative / needs measurement]**

The following need a bench measurement or a high-resolution KLM-198 trace:

1. **Maximum displacement.** Is the original 1979 maximum `D ≈ 0.84L`
   (71:29), `D ≈ 0.667L` (2:1), or another value? The 71:29 figure comes from
   the Cherry Audio KR-55C guide, not from a measured KLM-198.
2. **Intra-pair waveform.** Does the hardware lengthen both 16ths of the first
   eighth equally (`[L+D/2, L+D/2, L-D/2, L-D/2]`, the model here), or only
   the second 16th of each pair (`[L, L+D, L, L-D]`)? Both preserve the
   eighth-note pair totals; they differ in how much the last 16th is squeezed.
3. **Divider phase source.** Confirm whether the alternating phase is derived
   from A0, A1 or another divider node, and on which edge the delay is
   inserted.
4. **Analog tempo drop.** The real machine's average tempo falls slightly at
   high swing because the swing network sits in the clock path. The library
   intentionally keeps the average exact. Whether to model the drop is a
   fidelity choice, not a timing-rule question.

A useful bench check is to probe ROM chip-select or a trigger output on a
continuous-16th pattern such as Rock 7 at a known tempo, with `ALL RHYTHMS`
selected and the Swing knob at several positions, and measure the durations of
steps 0, 1, 2 and 3.

## Code and tests

- `src/kr55_pattern.c`
  - `swing_is_active()`: switch and wired-OR auto-swing gating.
  - `swing_displacement_q16()`: the 17-point reverse-log taper and integer
    interpolation.
  - `latch_step()`: applies the pair displacement to the four 16th steps.
- `include/krypton.h`: `krypton_set_swing()` and `krypton_set_swing_mode()`.
- `docs/api.md`: public API description.
- `test/main.c`, `./krypton_test --panel`: checks `SWING ONLY`,
  `ALL RHYTHMS`, the Group 10 auto-swing, the half/full pair ratios, the
  constant four-step length, and the symmetric within-eighth split.
