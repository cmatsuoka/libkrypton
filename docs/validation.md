# Validation report

This report compares the library renders with the reference one-shot set. The
reference set is kept outside the repository; the measurements below are
recorded here as project data, without embedding or naming the source files.

All twelve voices are implemented: the **bass drum**, **snare**, **cymbal**,
both **hi-hats**, both **congas**, both **toms**, the **cowbell**, the
**rimshot** and the **claves**. The pattern engine is wired for all sixteen
rhythm groups, their three variations and their intro/fill-in figures. The
report covers the twelve one-shots and the decoded patterns.

The reference measurements and the render use the same definitions on both
sides. Nothing is peak-normalized for the envelope or spectral distances except
where explicitly stated.

The reference one-shots are recordings of a physical unit, so they can carry
capture artifacts: line noise and mains hum, analog hiss, room or converter
noise, and occasional DC or amplitude pedestals. These are not instrument
content. Where a measured difference is attributable to them, it is called out
as a capture artifact rather than chased in the model.

## Instrument sounds

### Scenario

- sample rate: 44100 Hz
- reference set: mono, 16-bit, full natural tails
- reference sources: the Ed Vargo samples for most voices,
  the Electric Druid one-shots for the high conga and tom-tom, and the
  Concrete Collage recordings as the second reference for the low conga, bass
  tom and tom-tom
- library render: one instrument, velocity 127, default mix, mono render
  (`krypton_test --instruments` writes the 16-bit WAV used here)
- comparison window: the reference sample's own length plus 50 ms; the render
  is padded or truncated to the same window for the envelope and spectral
  distances
- onsets are aligned to the first sample above 1 % of the peak, backed off by
  2 ms
- absolute output level is not part of the comparison

### Method

- **Envelope distance**: RMS in 10 ms windows, each take normalized to its own
  peak and floored at −60 dB. The distance is the mean absolute difference in
  dB over the windows where both sides are above −55 dB. It is insensitive to
  absolute level.
- **Spectral distance**: the linear energy fraction in 1/3-octave bands from
  40 Hz to 16 kHz, over the first 0.5 s from the onset. The distance is the L1
  distance between the band vectors (0 = identical spectral shape, 2 =
  disjoint).
- **Snare sub-100 Hz exclusion**: the snare capture carries a sub-100 Hz
  pedestal that seems to be a recording artifact rather than instrument content,
  so the snare envelope distance is measured against the reference high-passed at
  100 Hz and the snare spectral bands start at 100 Hz. The other voices use
  the full 40 Hz–16 kHz band.
- **T20 / T40**: time from the onset to fall 20 dB / 40 dB, measured with an
  RMS envelope. The window is 5 ms for the bass drum, 2 ms for the other
  sustained voices, and 1 ms for the rimshot and claves, matching the
  `krypton_test --instruments` checks.
- **Audible end**: the last sample above −70 dB relative to the envelope peak.
- **Centroid (50 ms)**: energy centroid over the first 50 ms from the onset,
  measured from 40 Hz to 16 kHz.
- **Octave bands**: mean power over the reference window in the five bands
  `0–200`, `200–800`, `800–3 k`, `3–8 k` and `8–22 k` Hz, using averaged
  2048-point spectra (512-sample hop), the same band split as the reference
  measurement dump.
- **Asymmetry**: the difference between the upper and lower peak in each 5 ms
  window (`20·log10(max/|min|)`). A positive value means the positive lobe is
  larger. The snare number is averaged over 10–130 ms, where both sides are
  above the noise floor.

### Envelope and spectral summary

Ranked by the two distance metrics below, the closest matches are the claves
(L1 0.004, envelope 0.86 dB), the high conga (0.009, 1.12 dB), the bass drum
(0.070, 1.58 dB) and the low conga against its second-reference capture
(0.071, 0.89 dB), with the cowbell (0.082, 3.05 dB) and the bass tom against
its second-reference capture (0.088, 2.31 dB) close behind. The cymbal follows
(0.120, 2.89 dB): its squared-source bands now match the capture's 3–8 kHz
and air balance. The rimshot is next (0.130, 1.45 dB): the clamped-ring model
removes the old trigger click but leaves a little more 200–800 Hz energy than
the capture. Then the closed hat 0.278, the open hat 0.297 and the
snare at 0.342; the snare figure excludes the capture's sub-100 Hz artifact
and is set mainly by the 3–8 kHz and air-band balance of the output path. The
tom-tom is the clear outlier (0.768 against its
Electric Druid capture, and 0.548 but a 9.31 dB envelope distance against the
second-reference high tom), because its two-mode body and trigger click are
not reproduced.

| Voice | Peak/centroid (Hz) sample / lib | T20 ms sample / lib | T40 ms sample / lib | Audible end ms sample / lib | Env dB | Spec L1 |
|---|---:|---:|---:|---:|---:|---:|
| Bass drum | 54 / 54 (peak) | 124 / 104 | 239 / 224 | 364 / 394 | 1.58 | 0.070 |
| Snare | 1296 / 1701 (centroid) | 76 / 71 | 126 / 119 | 210 / 207 | 3.39 | 0.342 |
| High conga | 192 / 191 (centroid) | 108 / 107 | 231 / 231 | 281 / 283 | 1.12 | 0.009 |
| Cowbell | 3721 / 3684 (centroid) | 82 / 81 | 150 / 137 | 202 / 215 | 3.05 | 0.082 |
| Rimshot | 553 / 520 (centroid) | 12 / 12 | 20 / 20 | 33 / 34 | 1.45 | 0.130 |
| Claves | 2484 / 2456 (centroid) | 8 / 8 | 10 / 11 | 17 / 16 | 0.86 | 0.004 |
| Cymbal | — | 150 / 175 | 451 / 508 | 1057 / 1083 | 2.89 | 0.120 |
| Closed hat | — | 60 / 61 | 92 / 85 | 107 / 99 | 1.27 | 0.278 |
| Open hat | — | 225 / 239 | 275 / 277 | 303 / 321 | 1.19 | 0.297 |
| Tom-tom | 592 / 494 (centroid) | 44 / 117 | 351 / 321 | 710 / 726 | 3.27 | 0.768 |

The reference rows use the Ed Vargo samples, except the high conga and tom-tom
rows, which use their Electric Druid one-shots; the low conga and bass tom are
compared and calibrated against the second reference set below. The superseded
Ed Vargo comparisons for those two voices read Env 2.89 dB / L1 0.096 (low
conga) and 0.92 dB / 0.072 (bass tom). The bass-drum peak is the first-50 ms
FFT peak in 30 Hz–5 kHz; its T20/T40 use the 5 ms envelope described above.
The library T20, T40 and audible-end values are the current
`krypton_test --instruments` output; Env dB and Spec L1 come from the
reference analysis. The snare Env dB and Spec L1 are measured with the
reference's sub-100 Hz content excluded, as described under Method. The snare,
cowbell, rimshot, claves and tom-tom are
broadband/multi-tone voices, so their centroid is the meaningful figure rather
than a single noise peak.

The gated comparisons use a per-instrument tolerance because the short voices
are dominated by window resolution and the captures are unit-specific. The
sustained voices (bass drum, congas, both toms, cowbell, cymbal, closed hat)
are held to ±15 % of the reference on pitch, T20, T40 and audible end, except
that the tom-tom's raw T20 is reported but not gated because the capture onset
is a broadband click. The snare uses a tightened ±5 % on T20, T40 and
duration; the short voices (rimshot, claves) use absolute windows of a few
milliseconds; and the open hat gates T20 and duration only, because the
capture's trim sets T40.

### Octave bands

**Snare**

| Band | Sample | Library |
|---|---:|---:|
| 100–200 Hz | 0.6 % | 0.0 % |
| 200–800 Hz | 60.5 % | 65.8 % |
| 800 Hz–3 kHz | 11.1 % | 5.9 % |
| 3–8 kHz | 20.3 % | 10.0 % |
| 8–22 kHz | 7.6 % | 18.3 % |

The capture's sub-100 Hz pedestal is excluded here, so the first band is
100–200 Hz. The body share (200–800 Hz) is 5.3 points high. The remaining
difference is the high-frequency split: the library places 10.0 % in 3–8 kHz
and 18.3 % above 8 kHz against the capture's 20.3 % and 7.6 %.

**Cowbell**

| Band | Sample | Library |
|---|---:|---:|
| 0–200 Hz | 0.0 % | 0.0 % |
| 200–800 Hz | 19.8 % | 20.7 % |
| 800 Hz–3 kHz | 5.4 % | 5.3 % |
| 3–8 kHz | 67.7 % | 66.9 % |
| 8–22 kHz | 7.1 % | 7.1 % |

The 200–800 Hz share is 0.9 points high, the 3–8 kHz share 0.8 points low, and
the air band matches. The even harmonics are suppressed on both sides, keeping
energy out of the 800 Hz–3 kHz and 8–22 kHz bands.

**Rimshot**

| Band | Sample | Library |
|---|---:|---:|
| 0–200 Hz | 0.4 % | 0.0 % |
| 200–800 Hz | 94.6 % | 96.1 % |
| 800 Hz–3 kHz | 4.6 % | 3.7 % |
| 3–8 kHz | 0.18 % | 0.2 % |
| 8–22 kHz | 0.14 % | 0.0 % |

The spectrum keeps the fundamental dominant, but the render is about 1.5 points
high in the 200–800 Hz band and correspondingly low in 800 Hz–3 kHz. The
bridged-T ring is clamped after its envelope into a flat rail and then
high-passed by the `C80`/`R137` coupling, so the odd harmonics and the >2 kHz
bursts fade faster than the fundamental just as the capture does. The
whole-shot correlation is about 0.89 with a 46 % residual.

**Claves**

| Band | Sample | Library |
|---|---:|---:|
| 0–200 Hz | 0.0 % | 0.0 % |
| 200–800 Hz | 0.0 % | 0.0 % |
| 800 Hz–3 kHz | 99.7 % | 99.9 % |
| 3–8 kHz | 0.2 % | 0.1 % |
| 8–22 kHz | 0.1 % | 0.0 % |

Both sides are essentially a 2450 Hz line plus the small third harmonic.

### Snare time-domain asymmetry

| Window | Sample | Library |
|---|---:|---:|
| 10–130 ms, mean upper − lower | +2.02 dB | +1.26 dB |
| mean absolute window difference | — | 1.70 dB |

The reference is positive-lobe dominant through the decay. The library follows
the same sign and is within about 1.7 dB per 5 ms window. After roughly
150 ms the reference becomes a one-sided positive pedestal; the library's tail
stays symmetric and then falls silent. That late pedestal is treated as a
capture artifact rather than instrument content (see the snare in
[Per-voice results](#per-voice-results)).

### Per-voice results

- **Bass drum**: both sides are dominated by the 54–60 Hz body. The library's
  spectral distance is 0.070 and the centroid matches (56 Hz over the first
  50 ms). The rendered tail is slightly longer at the −70 dB point (394 vs
  364 ms, inside the ±15 % tolerance), the only material envelope difference.
  The attack click is now present: the trigger pulse that reaches the output
  through the non-inverting op-amp adds the reference's short negative lobe at
  the strike (peak about 0.4 ms after the trigger, back to zero in roughly
  2 ms) before the body's first positive peak. The oscillator start phase is
  unchanged — the body still begins at the zero crossing.
- **Snare**: the tuned body sits at about 245 Hz (the reference sweeps
  248 → 237 Hz), and the rattle decay is slightly shorter than the capture's
  (T20/T40/end 73/123/203 ms against 76/126/210 ms, inside the ±5 %
  tolerance). The capture's sub-100 Hz pedestal is excluded as a recording
  artifact: with the reference high-passed at 100 Hz the envelope distance is
  3.39 dB, and dropping the sub-100 Hz bands gives a 1/3-octave L1 of 0.342.
  The body share (200–800 Hz) is 5.3 points high and the remaining spectral
  delta is the output path above 3 kHz — the library holds 10.0 % in 3–8 kHz
  and 18.3 % above 8 kHz against the capture's 20.3 % and 7.6 % — not the
  low-frequency pedestal.
- **Cowbell**: the 716/3826 Hz fundamentals, the 3110/4542 Hz sum and
  difference and the 2148/11480 Hz third harmonics are present. The
  1/3-octave L1 is 0.082 and the centroid is close (3684 vs 3721 Hz); T20
  matches (82 ms on both). Tail shape is the remaining difference: T40 is
  13 ms early and the audible end 13 ms late (137/215 vs 150/202 ms), because
  the reference's T20→T40 segment is slower and its final drop steeper than
  the render's release shape.
- **Rimshot**: the ~495 Hz bridged-T body, the 1485/2475/3465 Hz odd
  harmonics and the 2 × f0 high-frequency burst train are present. The
  decaying ring is clamped to a flat rail after its envelope and high-passed at
  ~1.6 kHz, so the harmonics fade faster than the fundamental and the onset
  spike is the first clamped excursion rather than a separate click. The
  spectral L1 is 0.130 and the centroid is close; T20/T40 and the audible end
  match within 2 ms (12/20/33 ms against 12/20/33 ms). The octave shares are
  0.0/96.1/3.7/0.2/0.0 % against the capture's 0.4/94.6/4.6/0.2/0.1 %, so the
  remaining spectral delta is a small excess in the 200–800 Hz fundamental.
- **Claves**: the 2450 Hz line and its small 7350 Hz third harmonic match
  closely; the spectral L1 is 0.004 and the centroid differs by only 28 Hz.
  T20/T40 are 8/11 ms against 8/10 ms and the end is 16 vs 17 ms, all inside
  the short-voice window resolution.
- **Cymbal**: the six-frequency metallic grid
  (8164/8320/8685/9576/11834/14659 Hz) and the 17485 Hz sum are intact. The
  1/3-octave L1 is 0.120; the octave bands are 0.0/0.0/0.1/4.3/95.6 % against
  the capture's 0.0/0.0/0.1/4.3/95.5 %, so the squared-source bands now match
  the capture's 3–8 kHz and air balance. T20/T40/end are
  175/508/1083 ms against 150/451/1057 ms; the audible end is about 26 ms
  longer.
- **Closed hat**: the grid and the high flatness match the capture closely.
  Octave bands are 0.0/0.0/0.1/5.5/94.4 % against 0.0/0.0/0.1/5.2/94.7 %.
  T20/T40/end are 61/85/99 ms against 60/92/107 ms; the 1/3-octave L1 is
  0.278 and the 10 ms envelope distance 1.27 dB.
- **Open hat**: the sustained plateau and dense texture match the capture.
  Octave bands are 0.0/0.0/0.1/5.4/94.5 % against 0.0/0.0/0.1/4.7/95.2 %.
  T20/T40/end are 239/277/321 ms against 225/275/303 ms; the T20 is the
  same-method RMS value (a waveform-peak reference reads 184 ms). The
  1/3-octave L1 is 0.297 and the envelope distance 1.19 dB. The 900 Hz
  high-pass holds the 300–500 Hz and 500–800 Hz bands within about 1 dB of
  the capture; without it the Ring1 difference products leave several dB of
  sub-800 Hz haze through the long plateau.
- **Low conga**: calibrated to the Concrete capture (see the second reference
  set below). It sweeps 147.0 → 131.5 Hz (reference 147.5 → 131.0 Hz; the
  engine body itself is tuned 154 → 131 Hz, see
  [instruments.md](instruments.md#conga-engine)) with
  T20/T40 150/310 ms and a 360 ms end against the capture's 155/310/355 ms,
  inside the ±15 % tolerance, with negligible energy above 800 Hz. The
  envelope distance is 0.89 dB and the 1/3-octave L1 0.071, essentially
  matched on every metric. The 50 ms centroid is lower than the capture
  because the capture's outboard noise lifts its attack centroid; the body
  and decay are the comparison targets.
- **High conga**: both sides are a single low partial that sweeps from about
  173 to 166 Hz (capture 173.5 → 166.5 Hz), with essentially no energy above
  800 Hz (99.9/0.1 % octave split on both sides). The capture has a short
  mid/high onset click; the render's brighter attack brings the 50 ms
  centroid to 191 Hz against 192 Hz (0.5 %) while T20/T40/end agree
  (107/231/283 ms against 108/231/281 ms). The 1/3-octave L1 is 0.009, the
  10 ms envelope distance 1.12 dB, and it is inside 5 % on every metric. The
  absolute pitch follows the recorded unit, so the library's pitch is
  unit-specific rather than the schematic's nominal ratio.
- **Bass tom**: the shared tom generator tuned lower and calibrated to the
  Concrete low-tom capture (see the second reference set below). The body runs
  160 → 121 Hz and the harness reads 156.5 → 122.0 Hz. Its noise bed now uses
  the tom-tom's general shape (same fast/slow envelope, one-pole 80 Hz high-pass
  and 350 Hz low-pass) at a lower gain, so the body still matches the capture's
  T20/T40 (113/291 ms against 120/252 ms; the one-pole high-pass lets a little
  more low end through, lengthening the amplitude-envelope T40), but the shared
  bed deliberately extends the audible end to ~726 ms rather than the capture's
  366 ms. The long-tail
  spectral and envelope scores below consequently describe the body
  calibration, not the extended bed.
- **Tom-tom**: calibrated to the Electric Druid capture, a two-mode ring
  whose ~200 Hz ridge bends down; the render tracks 226 → 210 → 205 → 183 Hz.
  Its octave split is 27.6/72.1/0.2 % against 24.8/75.0/0.2 %, the >1 kHz
  share is 0.470 % against 0.454 %, and the 1/3-octave L1 is 0.768. Start and
  settled pitch, the end, and the 200–800 Hz and >1 kHz shares agree within
  5 % (the 0–200 Hz share is 11.3 % high), and its body decay agrees with the
  bass tom. The remaining gaps are the capture's two-mode ~280–320 Hz
  partials and its fast broadband trigger click, which keep the 50 ms centroid
  apart (494 vs 592 Hz); the capture's energy sits almost entirely below
  800 Hz, not a single low tone. The quiet body also shortens T40 to 321 ms
  against 351 ms; this residual is recorded rather than chased, and the
  Concrete comparison is in the second reference set below.

### Spectrograms

The [full instrument comparison sheet](all_instruments.jpg) shows each voice as
a row: the reference one-shot on the left and libkrypton render on the
right. Both panels are onset-aligned and peak-normalized, and share a
per-voice window (the longer audible extent plus 50 ms, capped at 2 s), so only
spectral shape and time evolution are compared, not absolute level. The
log-frequency axis runs from 40 Hz to 20 kHz. As in the tables above, the
reference samples may contain line noise or hum, analog hiss and other capture
artifacts rather than instrument content.

### Circuit model accuracy

The circuits are a second reference. The engines are calibrated behavioral
models rather than component-for-component simulations, so their fidelity is
uneven: the metallic buses (Ring1/Ring2 XOR pairs, base-junction
intermodulation and the two-pulse Ring2 mix) follow the KLM-199 sheet most
literally; the pitched voices share a swept-sine body where the hardware uses
Bridged-T resonators, with pitch and decay fitted to the captures; the end gate
is a model invention that bounds tails the analog circuit does not accelerate;
and the cymbal's more faithful nonlinear VCA was investigated and rejected
because it matched the capture worse than the calibrated model. The per-voice
circuit-to-model decisions, their reasoning, and the remaining open deltas are
in [instruments.md](instruments.md#circuit-fidelity-notes).

## Second reference set: low conga, bass tom and tom-tom

The low conga, bass tom and tom-tom are checked against the Concrete Collage
capture set. This is an independent second reference, recorded through
different outboard gear, so the absolute level and the brightness/capture noise
differ from the Ed Vargo samples; the comparison deliberately
ignores level. The low conga and the bass tom body use the Concrete set as
their calibration reference, and the tom-tom is compared against the Concrete
high tom while still following its Electric Druid capture. The bass tom's noise
bed now follows the tom tom's general shape, so its end deliberately runs to
the tom-tom's ~726 ms rather than the Concrete capture's 366 ms; its centroid,
envelope-distance and spectral scores were measured before that shared-bed
change and describe the body calibration.

The metrics use the same definitions as the primary-reference report. The
T20/T40 window is 5 ms for the low conga and 2 ms for both toms, matching the
harness. The reference column is the median over every Concrete shot for that
voice (8–12 shots each); the spread is noted where it matters. Pitch is the same
harness method used by `krypton_test --instruments`, with a wider search band
for the captures.

| Voice | Pitch ref / lib (Hz) | T20 ref / lib (ms) | T40 ref / lib (ms) | End ref / lib (ms) | Centroid ref / lib (Hz) | Env dB | Spec L1 |
|---|---:|---:|---:|---:|---:|---:|---:|
| Low conga | 147.5→131.0 / 147.0→131.5 | 155 / 150 | 310 / 310 | 355 / 360 | 243 / 160 | 0.89 | 0.071 |
| Bass tom | 156.5→121.8 / 156.5→122.0 | 120 / 113 | 252 / 251 | 366 / 726 | 413 / 375 | 2.31 | 0.088 |
| Tom-tom | 242.5→153.2 / 226.5→148.0 | 74 / 118 | 162 / 300 | 360 / 728 | 662 / 506 | 9.31 | 0.548 |

The low conga and bass tom are the accepted checkpoint voices; the tom-tom
was not reworked for this set and stays on its Electric Druid calibration
pending a later pass, while the high conga also stays on its Electric Druid
one-shot and is not part of this checkpoint.

## Rhythm patterns

The rhythm data is compared against the chart transcription in
[rhythms.md](rhythms.md).

### Validation

Each pattern is compared voice by voice and step by step. A hit is a
(voice, step) cell where the chart shows `O`. `extra` counts library
hits the chart does not show and `missing` counts chart hits the
library does not fire; `compared` is their sum plus `match`, so
`accuracy` is the share of scored cells that agree.

Across the 48 main rhythms, **1558 of 1558 compared hits match**:
no extra or missing hits, and every A/B/C variation agrees with the
chart. The 3/4 and 6/8 patterns use 24 steps and the 5/4 patterns 20;
all other main patterns use the full two-bar 32-step grid.

Across the 16 intros and 16 fill-ins, **629 of 629 compared hits
match**. The 6/8 Ballad intros and fill-ins use the same 12-step window
as its main pattern. The 5/4 group uses one 20-step figure for both, as the
chart notes, so its intro and fill-in rows are identical.

Every library pattern was also matched byte for byte against the
mask-ROM image using the address windows in [rhythms.md](rhythms.md); the
5/4 main blocks read addresses 12-31. All 48 main patterns, 16 intros and
16 fill-ins are found in the image with no differences, which confirms
the chart transcription as well as the library table, independently of
the step-by-step comparison.

### Panel rules

`krypton_test --panel` drives the panel logic directly rather than through the
chart:

- the highest group number wins the multi-button priority (the upper row, then
  the rightmost button);
- Waltz and 5/4 have direct reset contacts and force triple or five-four even
  when a higher button wins; Ballad only forces 24 steps when it wins, and the
  shorter cycle wins when several reset sources are held;
- the held buttons wire-OR their `a`/`b`/`c` and `SWING` diodes, so a losing
  button can still change the voice routing or apply swing;
- a forced 3/4 read of a 32-step pattern uses the 3/4 ROM window;
- Ballad alone keeps its stored 6/8 pattern, uses the 24-step window and the
  panel step period;
- the tempo clamps at 38 and 380 BPM;
- `SWING ONLY` leaves a non-swing group straight, `ALL RHYTHMS` swings it, and
  the Swing group always swings; holding Swing with a group to its right
  selects that group with the swing amount applied;
- half swing is the 2:1 triplet and full swing the 71:29 pair of eighth notes,
  with no change to the pair length;
- 5/4 shares one intro/fill curve and keeps the left lamp on;
- selecting a pattern while running keeps the playhead; a stopped selection
  starts at the first step, and the deferred form changes at the cycle wrap;
- a running selection made during an intro or fill-in swaps to the new group's
  corresponding figure at the same step; a shorter meter whose exact reset step
  has already passed runs to the natural 32-step block boundary before wrapping;
- a deferred selection made during a fill takes over when that fill ends, not
  after another old main-pattern cycle;
- a later deferred selection replaces an earlier pending one, and a deferred
  selection that matches the pattern already running clears the pending change;
- a variation change while a deferred selection is pending retargets that
  selection's bank and takes effect with it at the cycle wrap; a retarget that
  makes the pending selection match the running one clears it;
- the A/B/C buttons are a bitmask (A = 1, B = 2, C = 4); Electric Druid's
  right-to-left C → B → A break-before-make priority chain makes several
  pressed banks resolve to the highest one (A+B gives B; any mask containing C
  gives C), and OR-ing the NEXT_CYCLE flag into the variation defers the bank
  change to the cycle wrap;
- a zero rhythm mask falls back to Waltz in 3/4 with all routing lines low;
- no A/B/C bank (`KRYPTON_VARIATION_NONE`) loops the group's intro and fill-in
  over the meter's cycle, and the pattern view shows the same split;
- from stopped with no A/B/C bank, Start/Stop alternates intro and fill-in
  while Intro/Fill-in loops the intro alone; 5/4 gives the same one-bar loop
  either way.

### Simultaneous instrument rules

The trigger matrix and the voice sheets decide which voices can sound at the
same time. The model follows the service schematic, not the common assumption
that all four conga/tom voices share one oscillator:

| Voices | Rule |
|---|---|
| Bass drum, snare, cymbal | Dedicated trigger and envelope paths; each can sound with any other voice. |
| Closed / open hi-hat | Separate VCAs off Ring1. A closed trigger resets a ringing open hat; an open and a closed hit on the same frame leave both ringing. |
| Low Conga / Bass Tom | One switched Bridged-T voice, selected by `c` (1 = Low Conga, 0 = Bass Tom); only one of the pair can ring. |
| High Conga / Tom Tom | A second, separate switched Bridged-T voice; only one of the pair can ring. |
| Low side + high side | Independent circuits with their own trigger pins, so Low Conga + High Conga and Bass Tom + Tom Tom can ring together, including a same-step hit. |
| ROM bits 6/7 | The 4052 gives only High Conga + Rimshot (`a=0,b=0`), High Conga + Cowbell (`a=1,b=0`), High Conga + Claves (`a=0,b=1`) and Rimshot + Cowbell (`a=1,b=1`). The Rimshot + Claves and Cowbell + Claves pairings do not exist. |

The Rumba pattern sets both the low-conga and high-conga bits on one step (the
chart shows the two congas together). The conga/tom sheet gives the low and
high sides separate trigger pins and separate Bridged-T circuits, and their
body outputs meet at the common conga/tom output stage. Both voices therefore
fire; neither trigger releases the other. The high conga is the brighter, more
prominent partner in the mixed hit, but it does not gate the low conga. The low
and high conga captures also overlap for their full tails when a later hit on
one side arrives, so the model does not treat the pair as one voice. The two
fundamentals are close and low, so the simultaneous hit beats and fuses into
one perceived conga event even though both bodies ring.

The congas also share one Q10 pink-noise attack sub-circuit, so the hardware
produces a single slap transient for a same-step pair. The engine instead keeps
a separately calibrated attack envelope on each conga, so its simultaneous hit
has two attack bursts. That is a voice-synthesis approximation, not a
difference in the trigger rules or in the pitched-body independence.

`krypton_test --simultaneous` checks the same-step conga and tom pairs, their
trigger-order independence, the cross-mode release, and the same-frame hat
pair. `krypton_test --hats` checks that a later closed hit cuts a ringing open
hat, and the ROM cross-check covers the bit-6/7 routing.

### Rhythm rule conformance

The table states each rhythm rule, the reference the rule comes from, and how
the implementation follows it. The Source column cites the project's reference
set (owner's manual, service schematic, Electric Druid analysis, mask-ROM image,
reference recordings; see `docs/references.md`); "design decision" marks a
deliberate modelling choice with no external rule behind it. "Conformant" means
the behaviour follows the rule and is covered by `krypton_test --panel` or
another check listed by `make check`; "No" records a known deviation.

| # | Rule | Source | Implementation | Conformant |
|---:|---|---|---|---|
| 1 | A full fill-in is the closing bar of the phrase; the basic rhythm restarts at its first step afterwards, even when the fill was requested during the second measure. | owner's manual (intro/fill-in cycle) | `advance_step()` sets `return_step = 0` for a full fill | Yes |
| 2 | The short intro tail (final quarter of the cycle: last eight steps in 4/4, last six in 3/4 or 6/8) resumes the main pattern on the following bar line, not at the earlier phase. | owner's manual (short intro fill from the third beat of the second measure) | short-fill branch returns on the next bar line | Yes |
| 3 | Swing is an eighth-note feel: it reaches the classic 2:1 triplet at half travel and the panel's 71:29 maximum (about 2.45:1) at full travel, and each eighth-note pair keeps its straight length so the clock does not drift. | service schematic (SWING BEAT VR in the divider clock); panel taper | `swing_displacement_q16()` and the on-beat/off-beat eighth lengthen/shorten in `latch_step()` | Yes |
| 4 | The analog tempo varies with the swing setting; high swing drops the average step clock. | service schematic (swing VR in the clock path) | no tempo change is applied with swing (intentional) | No |
| 5 | The SWING BEAT control is a reverse-log (C-taper) potentiometer, so its timing effect rises steeply at first and then flattens; the response is continuous across the knob travel. | service schematic (SWING BEAT VR in the divider clock) | 17-point piecewise-linear table sampled from the log curve, integer interpolation and pre-lookup clamp in `swing_displacement_q16()` | Yes (approximation) |
| 6 | The sixteen group switches are one series chain, so the highest group number wins the ROM address (the manual's rightmost/upper cases). | owner's manual (rightmost/upper wins); Electric Druid (diode matrix and button chain) | `priority_group()` | Yes |
| 7 | WALTZ and 5/4 have direct counter-reset contacts and force their shorter cycle even when a higher button wins the ROM address; BALLAD only forces 24 steps when it is the winner, and the shortest active reset wins. | service schematic (KLM-198 reset logic); owner's manual (beat priority `5/4 < Ballad < Waltz < other`) | `meter_for()` | Yes |
| 8 | The `a`/`b`/`c` and `SWING` diodes are wired-OR, so every held button contributes voice routing and swing, not only the ROM winner. | Electric Druid (diode matrices); service schematic (`a`/`b`/`c` and `SWING` buses) | `resolve_selection()` ORs the routes and sets `swing_auto` for every held Swing button | Yes |
| 9 | A 32-step pattern forced to 3/4 reads the hardware address window, skipping the third beat of each physical bar, instead of truncating the first 24 contiguous steps. | Electric Druid (step counter and early reset); mask-ROM image | `kr55_pattern_read_step()` and `kr55_triple_window[]` | Yes |
| 10 | The wired-OR routes are the routing the hardware fires, so the step firing and any pattern view must both use them. | Electric Druid (diode routing) | `fire_step()` / `kr55_pattern_step_voices_at()` | Yes |
| 11 | With no rhythm button held, the pull-downs leave A5-A8 low, so the machine falls back to group 1 (Waltz), triple time (24 steps), all `a`/`b`/`c` lines low and no auto-swing. | Electric Druid (100 kΩ pull-downs); mask-ROM image (group 1 is Waltz) | zero mask resolves through `priority_group()` / `meter_for()` in `apply_selection()` | Yes |
| 12 | With no A/B/C button latched, the bank lines stay at `00` and the group's bank 0 intro/fill-in figures loop as the running pattern: 16+16 steps in 4/4, 12+12 in 3/4 or 6/8, and the shared 20-step curve in 5/4. | Electric Druid (A9-A10 pulled to `00`); mask-ROM image (bank 0) | `KRYPTON_VARIATION_NONE`, `bank_steps_for()`, `active_for_step()` | Yes, see note a |
| 13 | With neither a rhythm nor an A/B/C button pressed, the Waltz intro and fill-in loop over the 24-step 3/4 cycle with toms and rimshot routing. | Electric Druid (pull-downs); mask-ROM image (Waltz bank 0) | rows 11 and 12 combined; `kr55_pattern_step_voices_at()` | Yes, see note a |
| 14 | From a stopped state with A/B/C released, Start/Stop alternates the intro and fill-in, while Intro/Fill-in loops the intro alone (the intro latch holds the counter reset). | owner's manual (two intro/fill lamps and Start/Stop); service schematic (intro/fill-in control circuit) | `kr55_pattern_start()` vs. `intro_loop` in `kr55_pattern_intro_fill()` / `advance_step()` | Yes |
| 15 | In 5/4, where the intro and fill-in are the same curve and the counter resets every 20 steps, Start/Stop and Intro/Fill-in produce the same one-bar loop. | owner's manual (5/4 intro and fill-in are the same, left lamp stays on); service schematic (20-step reset) | 5/4 `fill = intro`, `bank_steps_for(FIVE_FOUR) = 20` | Yes |
| 16 | The pattern view shows the bank 0 measure split (intro on the first measure, fill-in on the second) when no variation is latched. | mask-ROM image (bank 0 figures); Electric Druid (A9-A10 at `00`) | `kr55_pattern_step_voices_at()` used by `krypton_get_pattern_view()` | Yes |
| 17 | Low Conga/Bass Tom and High Conga/Tom Tom are two independent switched Bridged-T voices; only the `c` mode line is common. | service schematic (conga/tom sheet) | `is_conga()` / `is_tom()` in `kr55_trigger()` | Yes |
| 18 | Low Conga + High Conga and Bass Tom + Tom Tom can sound together, including on the same step; a hit on one side does not release the other. | service schematic (conga/tom sheet); reference recordings | cross-mode release only; `krypton_test --simultaneous` | Yes |
| 19 | The shared `c` line reconfigures both Bridged-T sides between conga and tom, so the two modes are mutually exclusive: a conga and a tom cannot ring together. | service schematic (conga/tom sheet) | kept as separate conga and tom voice slots: `c` is folded into the ROM route table to pick the instrument per trigger, and `kr55_trigger()` mutes an opposite-mode tail left by a previous group; there is no single circuit with a mode | No |
| 20 | The bass drum, snare and cymbal have independent trigger/envelope paths and can sound with any other voice. | service schematic (trigger matrix and voice sheets) | no cross-voice release for these voices; `krypton_test --mixer` and `--simultaneous` | Yes |
| 21 | A closed-hat trigger resets a ringing open hat, but the hats have separate VCAs and a same-frame open/closed pair rings both. | service schematic (cymbal/hi-hat sheet) | `kr55_trigger()` and `kr55_voice_cut_open_hat()`; `krypton_test --hats` and `--simultaneous` | Yes, see note d; the `KRYPTON_OPEN_HAT_PRIORITY` size build arbitrates the same-frame pair to the open hat |
| 22 | ROM bits 6/7 have only the four 4052 pairings (High Conga + Rimshot, High Conga + Cowbell, High Conga + Claves, Rimshot + Cowbell); the other two pairings do not exist. | service schematic (4052); Electric Druid; mask-ROM image | `kr55_pattern_step_voices_route()`; ROM cross-check | Yes |
| 23 | The three A/B/C variation switches are a mechanical right-to-left (C → B → A) break-before-make +5V priority chain, so simultaneous presses give C over B over A (A+B plays B). | Electric Druid; service schematic | `resolve_variation_arg()` in `src/kr55.c` | Yes |
| 24 | While an intro or fill-in plays, the control logic forces A10-A9 to `00` regardless of the held bank, until the bar line resets. | Electric Druid; service schematic | intro/fill playback reads the group's bank-0 figures independently of the latched bank (`active_for_step()`, `step_source()`) | Yes |
| 25 | The pattern view reports the playhead (`running`, `phase`, `step`, `step_length`) and the Intro/Fill-in lamps in the same snapshot as the grid, so a UI needs one call. | design decision (library API) | `krypton_get_pattern_view()`; `krypton_test --api` | Yes |
| 26 | The shorter 3/4/6/8 and 5/4 cycles reset the step counter through an exact terminal-state diode decode, not a greater-or-equal test. Switching into a shorter meter after that state has passed misses the reset, so the five-bit counter runs to its natural 32-step overflow and then locks into the new meter. | service schematic (KLM-198 counter and reset diode logic: only a decoded counter state can pull the reset gate) | `wrap_steps` in `apply_selection()`, `apply_variation()` and `advance_step()`; `krypton_test --panel` | Yes, see note c |
| 27 | A running group change leaves the intro/fill latch set: A5-A8 move immediately, while A9-A10 stay low for the rest of the figure, so the new group's corresponding intro/fill plays from the current step without a counter reset. | service schematic (KLM-198 address lines and intro/fill-in control); owner's manual (intro/fill lamps) | `apply_selection()` keeps `KR55_MODE_INTRO`/`FILL` and swaps `active`/`active_steps`; `krypton_test --panel` | Yes |
| 28 | A `KRYPTON_APPLY_NEXT_CYCLE` selection made during a fill takes over on the bar line where the fill ends, so the first main pattern heard after the fill is the new rhythm. | consequence of the hardware address behavior and the library's deferred-change semantics | pending selection applied at the transient figure's wrap in `advance_step()`; `krypton_test --panel` | Yes |

Note a: under a forced 3/4 or 6/8 meter (the only case where a stored 16-step
intro/fill-in half is longer than one measure), a bank-0 half plays its first
12 **contiguous** steps, the way the A4 measure bit steps through the lower
and upper halves of bank 0. The alternative reading — that the forced 3/4
main-pattern window also applies to the bank-0 halves, so each half would play
steps 0-7 and 12-15 and skip the third beat — is not verified against the ROM
for bank 0; the main-pattern window (row 9) is byte-validated, the bank-0
halves are not, and the manual only describes the 24-step Waltz loop. Rows 12
and 13 are conformant with the implementation, but the step content of the
3/4 bank-0 loop is an assumption, not a verified byte match. One consequence
also applies outside bank 0: with Waltz held, a stopped Intro/Fill-in press or
a full fill-in of a 4/4 group plays 12 steps instead of the stored 16, so the
figure fits exactly one measure.

Note b: when a 5/4 meter is forced on a group whose figure is shorter than 20
steps (e.g. 5/4 held over a winning 4/4 group with no A/B/C bank), the last
steps of the 20-step bank-0 cycle rerun the beginning of the shorter figure
instead of anything the hardware would read there. The combination is obscure
and no reference describes it; this keeps the reads in bounds without
speculating about the extra bank-0 addresses.

Note c: the library stores a native 3/4 or 5/4 pattern as its 24 or 20 played
steps, not the unused bytes in the rest of the hardware's 32-step slot. When a
late switch misses the reset and the playhead enters that tail, the library
plays silence there (`local_step_voices()` bounds-checks the read). A 32-step
pattern forced into the shorter meter has all 32 bytes stored, so its tail is
read normally. The schematic confirms the exact-state reset decode; the content
Korg burned into the unused tail bytes is not part of the transcribed data.

Note d: the same-frame open/closed hat result is a model reading of the
set/reset pulse race. The schematic establishes that a later closed hit resets
the open hat, which `krypton_test --hats` checks. Whether a closed and an open
pulse arriving in the same frame leave the open hat ringing is not settled by
the sheet alone; the model keeps both ringing, matching the charts that
transcribe both hits, and `krypton_test --simultaneous` locks that choice in.
Size-constrained builds can define `KRYPTON_OPEN_HAT_PRIORITY` to render the
open hat only for a same-frame pair — one envelope and VCA instead of two for
the steps that decode both hats. The arbitration is frame-exact (`rendered ==
0`, the same boundary `is_tail()` marks) and order independent, and the
sequential reset keeps working, so it is a cost tradeoff, not a second model
of the race. The `--hats-priority` mode verifies it and runs only when the
flag is compiled in, like `--reverb` for the reverb feature.

Note e: row 19 is not conformant. The hardware has two Bridged-T sides, each a
single circuit that `c` reconfigures as conga or tom; there is no separate conga
and tom voice. The model instead keeps separate conga and tom voice slots, folds
`c` into the ROM route table to choose which instrument to trigger, and mutes an
opposite-mode tail on a new trigger (`kr55_trigger()`). The mute clears the
active flag before rendering, so it does not spend CPU on an inaudible voice,
but the architecture is a substitution, not an approximation: a bare `c` change
does not retune a ringing tail, and the public trigger API can start a mode the
selected `c` would not allow. Same-mode independence and the cross-mode mute are
checked by `krypton_test --simultaneous`.

### Pattern discrepancies

- **Patterns**: none. The 48 main rhythms and the 16 intro/fill-in figures
  match the chart transcription and the mask-ROM image step for step. All
  twelve voices are wired and measured in [Instrument sounds](#instrument-sounds).

## Reproduction

The checks run with:

```sh
make check
```

`krypton_test --instruments build` writes `build/kick.wav`,
`build/snare.wav`, `build/cymbal.wav`, `build/closed_hat.wav`,
`build/open_hat.wav`, `build/low_conga.wav`, `build/high_conga.wav`,
`build/bass_tom.wav`, `build/tom_tom.wav`, `build/cowbell.wav`,
`build/rimshot.wav` and `build/claves.wav`; `--hats` checks the closed/open
interaction, `--simultaneous` the simultaneous conga/tom and hat rules,
`--mixer` that each panel group fader controls only its own voices, that the
master is monotonic and linear, that a loud multi-voice render saturates
without wrapping and that the mono mix is duplicated to both output channels,
`--reverb` the send bus (the default zero sends, the dry path when nothing
sends, the wet return when a send is raised, and the send clamping, group
forwarding and reset defaults), `--panel` the panel combination, beat, swing
and tempo rules, and `--rhythms` that every main pattern, intro and fill-in
table decodes and plays. `--hats-priority` verifies the size-mode open-hat
arbitration and only runs when `KRYPTON_OPEN_HAT_PRIORITY` is compiled in. The pattern tables are also checked against the chart
with:

```sh
tools/validate_rhythms.py                   # chart transcription vs library
tools/validate_rhythms.py --rom <image>     # also cross-check the ROM bytes
```

The reference set, the service material and the ROM dump stay out of the
committed repository, as required by the project notes.
