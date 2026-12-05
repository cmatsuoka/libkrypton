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
- reference sources: the Korg Rhythm 55 preset beatbox set for most voices,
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

### Validation

#### Envelope and spectral summary

| Voice | Peak/centroid (Hz) sample / lib | T20 ms sample / lib | T40 ms sample / lib | Audible end ms sample / lib | Env dB | Spec L1 |
|---|---:|---:|---:|---:|---:|---:|
| Bass drum | 54 / 54 (peak) | 124 / 104 | 239 / 224 | 364 / 394 | 1.58 | 0.070 |
| Snare | 1349 / 1611 (centroid) | 76 / 75 | 126 / 129 | 210 / 211 | 3.59 | 0.302 |
| Low conga | 192 / 190 (centroid) | 106 / 99 | 226 / 205 | 333 / 373 | 2.89 | 0.096 |
| High conga | 192 / 191 (centroid) | 108 / 107 | 231 / 231 | 281 / 283 | 1.12 | 0.009 |
| Cowbell | 3721 / 3684 (centroid) | 82 / 81 | 150 / 137 | 202 / 215 | 3.05 | 0.082 |
| Rimshot | 553 / 520 (centroid) | 12 / 12 | 20 / 20 | 33 / 34 | 0.87 | 0.044 |
| Claves | 2484 / 2456 (centroid) | 8 / 8 | 10 / 11 | 17 / 16 | 0.86 | 0.004 |
| Cymbal | — | 150 / 151 | 451 / 500 | 1057 / 1157 | 3.68 | 0.186 |
| Closed hat | — | 60 / 61 | 92 / 85 | 107 / 99 | 1.27 | 0.278 |
| Open hat | — | 225 / 239 | 275 / 277 | 303 / 321 | 1.19 | 0.297 |
| Tom (bass) | 194 / 163 (centroid) | 157 / 151 | 341 / 345 | 462 / 466 | 0.92 | 0.072 |
| Tom-tom | 592 / 494 (centroid) | 44 / 117 | 351 / 299 | 710 / 726 | 3.27 | 0.768 |

The bass-drum peak is the first-50 ms FFT peak in 30 Hz–5 kHz; its T20/T40 use
the 5 ms envelope described above. The library T20, T40 and audible-end values
are the current `krypton_test --instruments` output; Env dB and Spec L1 come
from the reference analysis. The snare,
cowbell, rimshot, claves and tom are broadband/multi-tone voices, so their
centroid is the meaningful figure rather than a single noise peak. The metallic
rows carry the full six-frequency metallic grid
(8164/8320/8685/9576/11834/14659 Hz). The open hat's T20 is the same-method RMS
value; a waveform-peak reference reads 184 ms. Its T40 is reported for the
record but not gated by the test, because the capture's trim sets it.

The high conga and tom-tom rows use their Electric Druid one-shots. The high
conga is essentially identical on every metric. The tom-tom's raw T20 is the
capture's broadband click rather than a body measurement; its body decay agrees
with the bass tom and its octave-band split matches the capture (see
[Toms](#toms)). The low conga and bass tom rows record the Korg Rhythm 55
preset beatbox set; the Concrete Collage comparison in [Second reference set:
low conga, bass tom and
tom-tom](#second-reference-set-low-conga-bass-tom-and-tom-tom) supersedes them.

The gated comparisons use a per-instrument tolerance because the short voices
are dominated by window resolution and the captures are unit-specific. The
sustained voices (bass drum, congas, both toms, cowbell, cymbal, closed hat)
are held to ±15 % of the reference on pitch, T20, T40 and audible end, except
that the tom-tom's raw T20 is reported but not gated because the capture onset
is a broadband click. The snare uses a tightened ±5 % on T20, T40 and
duration; the short voices (rimshot, claves) use absolute windows of a few
milliseconds; and the open hat gates T20 and duration only, because the
capture's trim sets T40.

#### Octave bands

**Snare**

| Band | Sample | Library |
|---|---:|---:|
| 0–200 Hz | 2.9 % | 0.6 % |
| 200–800 Hz | 59.0 % | 62.1 % |
| 800 Hz–3 kHz | 10.9 % | 9.4 % |
| 3–8 kHz | 19.8 % | 19.6 % |
| 8–22 kHz | 7.4 % | 8.2 % |

The body/rattle balance and the 3–8 kHz region agree closely. The remaining
differences are the reference's low-frequency pedestal and a small excess of
library energy above 8 kHz.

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
| 200–800 Hz | 94.6 % | 96.7 % |
| 800 Hz–3 kHz | 4.6 % | 3.2 % |
| 3–8 kHz | 0.18 % | 0.04 % |
| 8–22 kHz | 0.14 % | 0.06 % |

The spectrum keeps the fundamental dominant. The library has about 2 points
more 200–800 Hz energy and 1.4 points less 800 Hz–3 kHz from the harmonic
balance. It also carries a high-frequency tail that keeps the 3–8 kHz and air
shares only slightly low; the 1/3-octave spectral distance is 0.044.

**Claves**

| Band | Sample | Library |
|---|---:|---:|
| 0–200 Hz | 0.0 % | 0.0 % |
| 200–800 Hz | 0.0 % | 0.0 % |
| 800 Hz–3 kHz | 99.7 % | 99.9 % |
| 3–8 kHz | 0.2 % | 0.1 % |
| 8–22 kHz | 0.1 % | 0.0 % |

Both sides are essentially a 2450 Hz line plus the small third harmonic.

#### Snare time-domain asymmetry

| Window | Sample | Library |
|---|---:|---:|
| 10–130 ms, mean upper − lower | +2.02 dB | +1.26 dB |
| mean absolute window difference | — | 1.70 dB |

The reference is positive-lobe dominant through the decay. The library follows
the same sign and is within about 1.7 dB per 5 ms window. After roughly
150 ms the reference becomes a one-sided positive pedestal; the library's tail
stays symmetric and then falls silent. That late pedestal is treated as a
capture artifact rather than instrument content (see
[Instrument discrepancies](#instrument-discrepancies)).

#### Congas

The low conga is now calibrated to the Concrete capture: it sweeps
147.0 → 131.5 Hz (reference 147.5 → 131.0 Hz) with T20/T40 150/310 ms and a
360 ms end, inside the ±15 % tolerance and within a few milliseconds of the
155/310/355 ms targets, with negligible energy above 800 Hz. The earlier Korg
Rhythm 55 preset-beatbox 190.5 → 183 Hz sweep is superseded (see [Second
reference set: low conga, bass tom and
tom-tom](#second-reference-set-low-conga-bass-tom-and-tom-tom)).

The high conga sweeps 172.5 → 166.5 Hz (capture 173.5 → 166.5 Hz), has a
99.9/0.1 % octave split (0–200 / 200–800 Hz) on both sides, and a brighter
onset giving a 0.5 % centroid difference; it is inside 5 % on every metric.

#### Toms

The bass tom is now the shared tom generator tuned lower and calibrated to the
Concrete low-tom capture. It sweeps 157.5 → 106.5 Hz by the harness method (the
underlying body runs 160 → 121 Hz), with T20/T40 114/236 ms and a 344 ms end
against the capture's 120/252/366 ms; the envelope distance is 2.31 dB and the
1/3-octave L1 0.088. The harness end pitch is pulled down by the matched
red-noise bed rather than by the body. The earlier Korg Rhythm 55
preset-beatbox 147.0 → 128.5 Hz sweep is superseded (see [Second reference set:
low conga, bass tom and
tom-tom](#second-reference-set-low-conga-bass-tom-and-tom-tom)).

The tom-tom is a two-mode ring whose ~200 Hz ridge bends down; the render
tracks 226 → 210 → 205 → 183 Hz. Its octave split is 27.6/72.1/0.2 % against
24.8/75.0/0.2 %, and the >1 kHz share is 0.470 % against 0.454 %; start and
settled pitch, the end, and the 200–800 Hz and >1 kHz shares agree within 5 %
(the 0–200 Hz share is 11.3 % high). The remaining gaps are the capture's
broadband click and ~280–320 Hz modes.

#### Mixer and hat interaction

`krypton_test --mixer` checks that each panel group fader controls only its own
voices, that the master is monotonic and linear, that a loud multi-voice render
saturates without wrapping, and that the mono mix is duplicated to both output
channels. `krypton_test --hats` checks the closed/open interaction.
`krypton_test --reverb` checks the send bus: the default zero sends, the dry
path when nothing sends, the wet return when a send is raised, and the send
clamping, group forwarding and reset defaults.

### Analysis

- **Bass drum**: both sides are dominated by the 54–60 Hz body. The library's
  spectral distance is 0.070 and the centroid matches (56 Hz over the first
  50 ms). The rendered tail is slightly longer at the −70 dB point (394 vs
  364 ms), the only material envelope difference.
- **Snare body**: the tuned body sits at the expected 248 → 237 Hz. The
  200–800 Hz share (the body) is about three points above the sample, and the
  800 Hz–3 kHz share differs by 1.5 points.
- **Snare rattle**: the 3–8 kHz share matches (19.8 % vs 19.6 %). The reference
  noise plateau lasts through about 70 ms and then accelerates; the render
  reproduces both the plateau and the measured T20/T40 (75/129 ms against
  76/126 ms).
- **Snare low band**: the sample carries about 2.9 % of its energy below 200 Hz,
  most of it in the last ~60 ms where the waveform becomes a small positive DC
  pedestal. The library has 0.6 %; this is recorded as a known delta.
- **Snare air band**: the library has 8.2 % above 8 kHz against the sample's
  7.4 %, a small excess in the noise edge.
- **Cowbell**: the 716/3826 Hz fundamentals, the 3110/4542 Hz sum and
  difference and the 2148/11480 Hz third harmonics are present. The
  1/3-octave L1 is 0.082 and the centroid is close (3684 vs 3721 Hz). T20
  matches (82 ms on both); T40 is shorter and the audible end longer than the
  capture (137/215 vs 150/202 ms), because the reference's T20→T40 segment is
  slower and its final drop steeper than the render's release shape.
- **Rimshot**: the 484 Hz body, the clipped 1452/2420/3388 Hz odd harmonics
  and the low-level high-frequency metallic tail are present. The spectral L1 is
  0.044 and the centroid is close (520 vs 553 Hz). T20/T40 and the audible end
  match within 2 ms (12/20/34 ms against 12/20/33 ms). The remaining delta is a
  slightly low 3–8 kHz and air share; the capture's ≈2.5 % flat fifth/seventh
  partials are a recorded difference.
- **Claves**: the 2450 Hz line and its small 7350 Hz third harmonic match
  closely; the spectral L1 is 0.004 and the centroid differs by only 28 Hz.
  T20/T40 are 8/11 ms against 8/10 ms and the end is 16 vs 17 ms.
- **Cymbal**: the six-frequency metallic grid (8164/8320/8685/9576/11834/14659 Hz)
  and the 17485 Hz sum are intact. The 1/3-octave L1 is 0.186. Over the reference
  window the octave bands are 0.0/0.0/0.1/1.6/98.3 % against
  0.0/0.0/0.1/4.3/95.6 %, so the 3–8 kHz share is lower and the air band
  higher. T20/T40/end are 151/500/1157 ms against 150/451/1057 ms. The
  2.5–6 kHz noise density matches the capture
  (200–800 Hz RMS 0.00129 vs 0.00119; 800 Hz–2 kHz 0.00171 vs 0.00161); the
  audible end is about 100 ms longer.
- **Closed hat**: the grid and the high flatness match the capture closely.
  Octave bands are 0.0/0.0/0.1/5.5/94.4 % against 0.0/0.0/0.1/5.2/94.7 %.
  T20/T40/end are 61/85/99 ms against 60/92/107 ms. The 1/3-octave L1 is 0.278
  and the 10 ms envelope distance 1.27 dB.
- **Open hat**: the sustained plateau and dense texture match the capture.
  Octave bands are 0.0/0.0/0.1/5.4/94.5 % against 0.0/0.0/0.1/4.7/95.2 %.
  T20/T40/end are 239/277/321 ms against 225/275/303 ms; the T20 is the
  same-method RMS value (a waveform-peak reference reads 184 ms). The
  1/3-octave L1 is 0.297 and the envelope distance 1.19 dB. The 900 Hz
  high-pass holds the 300–500 Hz and 500–800 Hz bands within about 1 dB of
  the capture; without it the Ring1 difference products leave several dB of
  sub-800 Hz haze through the long plateau.
- **High conga**: both sides are a single low partial that sweeps from about
  173 to 166 Hz, with essentially no energy above 800 Hz. The 1/3-octave L1 is
  0.009 and the 10 ms envelope distance 1.12 dB. The capture has a short
  mid/high onset click; the render's brighter attack brings the 50 ms centroid
  to 191 Hz against 192 Hz (0.5 %) while T20/T40/end agree (107/231/283 ms
  against 108/231/281 ms).
- **Tom-tom**: the capture's energy sits almost entirely below 800 Hz
  (24.8/75.0/0.2 % in 0–200 / 200–800 / 800 Hz–3 kHz); the render is
  27.6/72.1/0.2 %. The >1 kHz share is 0.470 % against 0.454 %, and the
  1/3-octave L1 is 0.77. The remaining 50 ms centroid gap (494 vs 592 Hz) is
  the capture's bright broadband click and two-mode ring, not a single low
  tone.

### Spectrograms

The [full instrument comparison sheet](all_instruments.png) shows each voice as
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

### Instrument discrepancies

- **Snare low-frequency pedestal**: the reference's final ~60 ms is a positive,
  nearly DC tail at about −50 dBFS. The library ends with a symmetric fade and
  silence. This is the largest remaining time-domain difference and is treated
  as a capture artifact, not modeled.
- **Snare audible end**: the library's −70 dB point is about 1 ms later than
  the sample's (211 vs 210 ms), and T20/T40 are within 5 %; all three envelope
  marks are inside the ±5 % duration tolerance.
- **Snare spectral distance**: the snare's 1/3-octave L1 is 0.302. Most of it
  comes from the low-band pedestal and the narrow body line rather than from a
  wrong noise color; the octave-band table and the 3–8 kHz share are close.
- **Bass-drum tail**: the library's −70 dB point is about 30 ms later than the
  sample's (394 vs 364 ms), also inside the ±15 % tolerance.
- **Cowbell tail shape**: T40 is 13 ms early and the audible end is 13 ms late
  against the reference. The capture's T20→T40 segment is slower and its final
  drop steeper than the render's release shape; the T20, centroid and octave
  bands match.
- **Rimshot high band**: T20/T40 and the audible end match within 1 ms. The
  remaining
  difference is spectral: the library's 800 Hz–3 kHz share is slightly low and
  its 3–8 kHz/air share is about 3× lower than the capture, despite the faint
  metallic tail. The low-frequency and harmonic balance match.
- **Claves**: T20 and the duration match; T40 is 1 ms late and the audible end
  1 ms early, both inside the short-voice window resolution.
- **Remaining metallic deltas**: the cymbal's 3–8 kHz share is about 2.5
  points low and its 8–22 kHz share about 3 points high; the sub-6 kHz noise
  density is close to the capture. The 1/3-octave L1 is 0.186.
- **High conga pitch is unit-specific**: the Electric Druid capture measures
  176→166 Hz, below the low conga, so the library's absolute pitch follows that
  recorded unit rather than the nominal ratio.
- **Tom-tom residual**: the octave-band split, low-frequency content and
  red-noise bed follow the Electric Druid capture, and the 1/3-octave L1 is
  0.77. The remaining differences are the capture's two-mode ~280–320 Hz
  partials and its
  fast broadband trigger click (the bed's own click is slower), which keep the
  50 ms centroid apart; the quiet body also shortens T40 to 299 ms against
  351 ms. This is recorded rather than chased.

## Second reference set: low conga, bass tom and tom-tom

The low conga, bass tom and tom-tom are checked against the Concrete Collage
capture set. This is an independent second reference, recorded through
different outboard gear, so the absolute level and the brightness/capture noise
differ from the Korg Rhythm 55 preset beatbox set; the comparison deliberately
ignores level. The low conga and bass tom use the Concrete set as their
calibration reference, and the tom-tom is compared against the Concrete high
tom while still following its Electric Druid capture. Where a row conflicts
with [Instrument sounds](#instrument-sounds), this section supersedes it.

The metrics use the same definitions as the primary-reference report. The
T20/T40 window is 5 ms for the low conga and 2 ms for both toms, matching the
harness. The reference column is the median over every Concrete shot for that
voice (8–12 shots each); the spread is noted where it matters. Pitch is the same
harness method used by `krypton_test --instruments`, with a wider search band
for the captures.

| Voice | Pitch ref / lib (Hz) | T20 ref / lib (ms) | T40 ref / lib (ms) | End ref / lib (ms) | Centroid ref / lib (Hz) | Env dB | Spec L1 |
|---|---:|---:|---:|---:|---:|---:|---:|
| Low conga | 147.5→131.0 / 147.0→131.5 | 155 / 150 | 310 / 310 | 355 / 360 | 243 / 160 | 0.89 | 0.071 |
| Bass tom | 156.5→121.8 / 157.5→106.5 | 120 / 114 | 252 / 236 | 366 / 344 | 413 / 375 | 2.31 | 0.088 |
| Tom-tom | 242.5→153.2 / 226.5→148.0 | 74 / 118 | 162 / 300 | 360 / 728 | 662 / 506 | 9.31 | 0.548 |

- **Low conga** is essentially matched on every metric: the envelope distance
  is under 1 dB, the 1/3-octave L1 is 0.071, and pitch, T20/T40 and end agree
  within a few milliseconds. The 50 ms centroid is lower than the capture
  because the capture's outboard noise lifts its attack centroid; the body and
  decay are the comparison targets here.
- **Bass tom** (the Concrete low-tom set) is close on the body: L1 0.088,
  envelope 2.31 dB, start pitch and T20/T40/end within ~20 ms. The harness end
  pitch of 106.5 Hz is pulled down by the now-matched red-noise bed, not by the
  body (the body settles near 120 Hz); the capture shows the same tendency with
  a shallower noise floor.
- **Tom-tom** has not been reworked for the new set, so it still follows the
  older Electric Druid capture: its body rings much longer than the Concrete
  high tom (T40 300 vs 162 ms, end 728 vs 360 ms) and the envelope distance is
  9.31 dB. It stays as-is at this checkpoint; the bass tom is the voice that
  was converted to the shared tom generator.

The low conga and bass tom are the accepted checkpoint voices. The tom-tom
remains on its Electric Druid calibration pending a later pass; the high conga
also stays on its Electric Druid one-shot and is not part of this checkpoint.

## Rhythm patterns

The rhythm data is compared against the chart transcription in
[rhythms.md](rhythms.md).

### Validation

Each pattern is compared voice by voice and step by step. A hit is a
(voice, step) cell where the chart shows `O`. `extra` counts library
hits the chart does not show and `missing` counts chart hits the
library does not fire; `compared` is their sum plus `match`, so
`accuracy` is the share of scored cells that agree.

#### Main rhythms

| Rhythm | Steps | compared | match | extra | missing | accuracy |
|---|---:|---:|---:|---:|---:|---:|
| 1A. Waltz | 24 | 12 | 12 | 0 | 0 | 100.0% |
| 1B. Jazz Waltz | 24 | 15 | 15 | 0 | 0 | 100.0% |
| 1C. Rock Waltz | 24 | 20 | 20 | 0 | 0 | 100.0% |
| 2A. Ballad 1 | 24 | 18 | 18 | 0 | 0 | 100.0% |
| 2B. Ballad 2 | 24 | 19 | 19 | 0 | 0 | 100.0% |
| 2C. Ballad 3 | 24 | 19 | 19 | 0 | 0 | 100.0% |
| 3A. 5/4 Beat 1 | 20 | 11 | 11 | 0 | 0 | 100.0% |
| 3B. 5/4 Beat 2 | 20 | 31 | 31 | 0 | 0 | 100.0% |
| 3C. 5/4 Beat 3 | 20 | 23 | 23 | 0 | 0 | 100.0% |
| 4A. Mambo | 32 | 43 | 43 | 0 | 0 | 100.0% |
| 4B. Rumba | 32 | 40 | 40 | 0 | 0 | 100.0% |
| 4C. Beguine | 32 | 41 | 41 | 0 | 0 | 100.0% |
| 5A. Pops 1 | 32 | 28 | 28 | 0 | 0 | 100.0% |
| 5B. Pops 2 | 32 | 28 | 28 | 0 | 0 | 100.0% |
| 5C. Pops 3 | 32 | 37 | 37 | 0 | 0 | 100.0% |
| 6A. Rock 4 | 32 | 29 | 29 | 0 | 0 | 100.0% |
| 6B. Rock 5 | 32 | 29 | 29 | 0 | 0 | 100.0% |
| 6C. Rock 6 | 32 | 34 | 34 | 0 | 0 | 100.0% |
| 7A. Rock 10 | 32 | 22 | 22 | 0 | 0 | 100.0% |
| 7B. Rock 11 | 32 | 35 | 35 | 0 | 0 | 100.0% |
| 7C. Rock 12 | 32 | 37 | 37 | 0 | 0 | 100.0% |
| 8A. Disco 4 | 32 | 48 | 48 | 0 | 0 | 100.0% |
| 8B. Disco 5 | 32 | 43 | 43 | 0 | 0 | 100.0% |
| 8C. Disco 6 | 32 | 56 | 56 | 0 | 0 | 100.0% |
| 9A. Fox Trot 1 | 32 | 18 | 18 | 0 | 0 | 100.0% |
| 9B. Shuffle 2 | 32 | 28 | 28 | 0 | 0 | 100.0% |
| 9C. March 3 | 32 | 32 | 32 | 0 | 0 | 100.0% |
| 10A. Swing 1 | 32 | 20 | 20 | 0 | 0 | 100.0% |
| 10B. Swing 2 | 32 | 26 | 26 | 0 | 0 | 100.0% |
| 10C. Swing 3 | 32 | 24 | 24 | 0 | 0 | 100.0% |
| 11A. Bossanova 1 | 32 | 29 | 29 | 0 | 0 | 100.0% |
| 11B. Bossanova 2 | 32 | 33 | 33 | 0 | 0 | 100.0% |
| 11C. Bossanova 3 | 32 | 50 | 50 | 0 | 0 | 100.0% |
| 12A. Cha-Cha | 32 | 48 | 48 | 0 | 0 | 100.0% |
| 12B. Samba | 32 | 47 | 47 | 0 | 0 | 100.0% |
| 12C. Afro | 32 | 50 | 50 | 0 | 0 | 100.0% |
| 13A. Enka | 32 | 26 | 26 | 0 | 0 | 100.0% |
| 13B. Tango | 32 | 22 | 22 | 0 | 0 | 100.0% |
| 13C. Habanera | 32 | 20 | 20 | 0 | 0 | 100.0% |
| 14A. Rock 1 | 32 | 28 | 28 | 0 | 0 | 100.0% |
| 14B. Rock 2 | 32 | 32 | 32 | 0 | 0 | 100.0% |
| 14C. Rock 3 | 32 | 38 | 38 | 0 | 0 | 100.0% |
| 15A. Rock 7 | 32 | 48 | 48 | 0 | 0 | 100.0% |
| 15B. Rock 8 | 32 | 33 | 33 | 0 | 0 | 100.0% |
| 15C. Rock 9 | 32 | 72 | 72 | 0 | 0 | 100.0% |
| 16A. Disco 1 | 32 | 44 | 44 | 0 | 0 | 100.0% |
| 16B. Disco 2 | 32 | 44 | 44 | 0 | 0 | 100.0% |
| 16C. Disco 3 | 32 | 28 | 28 | 0 | 0 | 100.0% |

#### Intro and fill-in

| Group | Rhythm family | Steps | Intro compared / match | Fill-in compared / match | Accuracy |
|---|---|---|---:|---:|---:|
| 1 | Waltz | 16 | 12 / 12 | 13 / 13 | 100.0% |
| 2 | Ballad | 12 | 20 / 20 | 20 / 20 | 100.0% |
| 3 | 5/4 Beat | 20 | 32 / 32 | 32 / 32 | 100.0% |
| 4 | Mambo/Rumba/Beguine | 16 | 33 / 33 | 19 / 19 | 100.0% |
| 5 | Pops group | 16 | 14 / 14 | 16 / 16 | 100.0% |
| 6 | Rock 4/5/6 | 16 | 21 / 21 | 32 / 32 | 100.0% |
| 7 | Rock 10/11/12 | 16 | 11 / 11 | 26 / 26 | 100.0% |
| 8 | Disco 4/5/6 | 16 | 10 / 10 | 22 / 22 | 100.0% |
| 9 | Fox Trot/Shuffle/March | 16 | 11 / 11 | 12 / 12 | 100.0% |
| 10 | Swing | 16 | 6 / 6 | 19 / 19 | 100.0% |
| 11 | Bossanova | 16 | 8 / 8 | 23 / 23 | 100.0% |
| 12 | Cha-Cha/Samba/Afro | 16 | 17 / 17 | 25 / 25 | 100.0% |
| 13 | Enka/Tango/Habanera | 16 | 28 / 28 | 18 / 18 | 100.0% |
| 14 | Rock 1/2/3 | 16 | 10 / 10 | 22 / 22 | 100.0% |
| 15 | Rock 7/8/9 | 16 | 29 / 29 | 29 / 29 | 100.0% |
| 16 | Disco 1/2/3 | 16 | 13 / 13 | 26 / 26 | 100.0% |

#### ROM cross-check

Every library pattern was also matched byte for byte against the
mask-ROM image. A main pattern occupies one of its group's three
32-byte variation blocks in banks 3, 2 and 1. A 3/4 or 6/8 bar uses
12 of the 16 steps in each physical ROM bar and skips addresses
23-20 and 7-4, so those patterns are read in the order 31-24, 19-16,
15-12, 11-8, 3-0; 5/4 blocks use addresses 12-31. The intro and
fill-in come from the lower and upper halves of bank 0 respectively
(the 5/4 group uses the whole 20-step bank-0 window for both, and the
6/8 Ballad uses the same 12-step triple window as its main pattern). Each
pattern is stored in the library in the chart's A/B/C order, which is
the order the validation compares. All 48 main patterns, 16 intros and
16 fill-ins are found in the image with no differences, which confirms
the chart transcription as well as the library table.

### Analysis

Across the 48 main rhythms, **1558 of 1558 compared hits match**:
no extra or missing hits, and every A/B/C variation agrees with the
chart. The 3/4 and 6/8 patterns use 24 steps and the 5/4 patterns 20;
all other main patterns use the full two-bar 32-step grid.

Across the 16 intros and 16 fill-ins, **629 of 629 compared hits
match**. The 6/8 Ballad intros and fill-ins use the same 12-step window
as its main pattern. The 5/4 group uses one 20-step figure for both, as the
chart notes, so its intro and fill-in rows are identical.

The byte-for-byte ROM match confirms both the chart transcription and the
library table independently of the step-by-step comparison.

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

The table collects the rhythm-engine rules introduced by the recent panel work
and records whether the implementation follows them. "Conformant" means the
behaviour is implemented and covered by `krypton_test --panel` or another check
listed by `make check`.

| # | Rule | Source | Implementation | Conformant |
|---:|---|---|---|---|
| 1 | A full fill-in is the closing bar of the phrase; the basic rhythm restarts at its first step afterwards, even when the fill was requested during the second measure. | `b4651e1` | `advance_step()` sets `return_step = 0` for a full fill | Yes |
| 2 | The short intro tail (final quarter of the cycle: last eight steps in 4/4, last six in 3/4 or 6/8) resumes the main pattern on the following bar line, not at the earlier phase. | `b4651e1` | short-fill branch returns on the next bar line | Yes |
| 3 | Swing is an eighth-note feel: it reaches the classic 2:1 triplet at half travel and the panel's 71:29 maximum (about 2.45:1) at full travel, and each eighth-note pair keeps its straight length so the clock does not drift. | `cf41541`; this change | `swing_displacement_q16()` and the on-beat/off-beat eighth lengthen/shorten in `latch_step()` | Yes |
| 4 | The analog tempo drop at high swing is deliberately not modelled; the average step clock stays exact. | `cf41541` | no tempo change is applied with swing | Yes (intentional) |
| 5 | The swing control is a 17-point piecewise-linear approximation of the panel's reverse-log taper, evaluated integer-only and clamped before the table lookup. | `718e9d0` | `kr55_swing_displacement_table[]` and the clamp in `swing_displacement_q16()` | Yes |
| 6 | The sixteen group switches are one series chain, so the highest group number wins the ROM address (the manual's rightmost/upper cases). | `a33aa15`; Electric Druid | `priority_group()` | Yes |
| 7 | WALTZ and 5/4 have direct counter-reset contacts and force their shorter cycle even when a higher button wins the ROM address; BALLAD only forces 24 steps when it is the winner, and the shortest active reset wins. | `a33aa15` | `meter_for()` | Yes |
| 8 | The `a`/`b`/`c` and `SWING` diodes are wired-OR, so every held button contributes voice routing and swing, not only the ROM winner. | `a33aa15`; Electric Druid | `resolve_selection()` ORs the routes and sets `swing_auto` for every held Swing button | Yes |
| 9 | A 32-step pattern forced to 3/4 reads the hardware address window, skipping the third beat of each physical bar, instead of truncating the first 24 contiguous steps. | `a33aa15` | `kr55_pattern_read_step()` and `kr55_triple_window[]` | Yes |
| 10 | The wired-OR routes drive both step firing and the pattern view. | `a33aa15` | `fire_step()` / `kr55_pattern_step_voices_at()` | Yes |
| 11 | With no rhythm button held, the pull-downs leave A5-A8 low, so the machine falls back to group 1 (Waltz), triple time (24 steps), all `a`/`b`/`c` lines low and no auto-swing. | this change | zero mask resolves through `priority_group()` / `meter_for()` in `apply_selection()` | Yes |
| 12 | With no A/B/C button latched, the bank lines stay at `00` and the group's bank 0 intro/fill-in figures loop as the running pattern: 16+16 steps in 4/4, 12+12 in 3/4 or 6/8, and the shared 20-step curve in 5/4. | this change | `KRYPTON_VARIATION_NONE`, `bank_steps_for()`, `active_for_step()` | Yes, see note a |
| 13 | With neither a rhythm nor an A/B/C button pressed, the Waltz intro and fill-in loop over the 24-step 3/4 cycle with toms and rimshot routing. | this change | rows 11 and 12 combined; `kr55_pattern_step_voices_at()` | Yes, see note a |
| 14 | From a stopped state with A/B/C released, Start/Stop alternates the intro and fill-in, while Intro/Fill-in loops the intro alone (the intro latch holds the counter reset). | this change | `kr55_pattern_start()` vs. `intro_loop` in `kr55_pattern_intro_fill()` / `advance_step()` | Yes |
| 15 | In 5/4, where the intro and fill-in are the same curve and the counter resets every 20 steps, Start/Stop and Intro/Fill-in produce the same one-bar loop. | this change | 5/4 `fill = intro`, `bank_steps_for(FIVE_FOUR) = 20` | Yes |
| 16 | The pattern view shows the bank 0 measure split (intro on the first measure, fill-in on the second) when no variation is latched. | this change | `kr55_pattern_step_voices_at()` used by `krypton_get_pattern_view()` | Yes |
| 17 | Low Conga/Bass Tom and High Conga/Tom Tom are two independent switched Bridged-T voices; only the `c` mode line is common. | service schematic, conga/tom sheet | `is_conga()` / `is_tom()` in `kr55_trigger()` | Yes |
| 18 | Low Conga + High Conga and Bass Tom + Tom Tom can sound together, including on the same step; a hit on one side does not release the other. | service schematic, conga/tom sheet | cross-mode release only; `krypton_test --simultaneous` | Yes |
| 19 | The shared `c` line selects conga or tom for both sides, so a trigger in one mode releases the voices of the other mode. | service schematic, conga/tom sheet | `kr55_trigger()` | Yes |
| 20 | The bass drum, snare and cymbal have independent trigger/envelope paths and can sound with any other voice. | service schematic, trigger matrix | no cross-voice release for these voices; `krypton_test --mixer` and `--simultaneous` | Yes |
| 21 | A closed-hat trigger resets a ringing open hat, but the hats have separate VCAs and a same-frame open/closed pair rings both. | service schematic, cymbal/hi-hat sheet | `kr55_trigger()` and `kr55_voice_cut_open_hat()`; `krypton_test --hats` and `--simultaneous` | Yes, see note d |
| 22 | ROM bits 6/7 have only the four 4052 pairings (High Conga + Rimshot, High Conga + Cowbell, High Conga + Claves, Rimshot + Cowbell); the other two pairings do not exist. | service schematic, trigger matrix | `kr55_pattern_step_voices_route()`; ROM cross-check | Yes |
| 23 | The three A/B/C variation switches are a mechanical right-to-left (C → B → A) break-before-make +5V priority chain, so simultaneous presses give C over B over A (A+B plays B). | Electric Druid | `resolve_variation_arg()` in `src/kr55.c` | Yes |
| 24 | While an intro or fill-in plays, the control logic forces A10-A9 to `00` regardless of the held bank, until the bar line resets. | Electric Druid | intro/fill playback reads the group's bank-0 figures independently of the latched bank (`active_for_step()`, `step_source()`) | Yes |
| 25 | The pattern view reports the playhead (`running`, `phase`, `step`, `step_length`) and the Intro/Fill-in lamps in the same snapshot as the grid, so a UI needs one call. | this change | `krypton_get_pattern_view()`; `krypton_test --api` | Yes |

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

Note c: the four conga/tom voices do not share one oscillator. The conga/tom
sheet shows a low Bridged-T stage switched by `c` between Low Conga and Bass
Tom and a second high stage switched between High Conga and Tom Tom, each with
its own trigger pin. Low and high therefore ring independently; see
[Simultaneous instrument rules](#simultaneous-instrument-rules). The model
gives each conga its own attack envelope rather than the shared Q10 burst, so
a same-step hit differs in attack texture but not in which voices fire.

Note d: the same-frame open/closed hat result is a model reading of the
set/reset pulse race. The schematic establishes that a later closed hit resets
the open hat, which `krypton_test --hats` checks. Whether a closed and an open
pulse arriving in the same frame leave the open hat ringing is not settled by
the sheet alone; the model keeps both ringing, matching the charts that
transcribe both hits, and `krypton_test --simultaneous` locks that choice in.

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
`build/rimshot.wav` and `build/claves.wav`, and `krypton_test --hats` checks
the closed/open interaction. `krypton_test --simultaneous` checks the
simultaneous conga/tom and hat rules. `krypton_test --panel` checks the panel
combination, beat, swing and tempo rules, and `krypton_test --rhythms` checks
that every main pattern, intro and fill-in table decodes and plays. The pattern
tables are also checked against the chart with:

```sh
tools/validate_rhythms.py                   # chart transcription vs library
tools/validate_rhythms.py --rom <image>     # also cross-check the ROM bytes
```

The reference set, the service material and the ROM dump stay out of the
committed repository, as required by the project notes.
