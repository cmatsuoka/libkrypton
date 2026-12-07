# Instrument synthesis

libkrypton renders the twelve voices of the Korg KR-55 with a small set of
fixed-point engines. Every parameter is a compile-time constant: the panel
exposes no synthesis controls, so the values in `src/kr55_voice.c` are the
instrument. The audio path is integer-only.

This build wires **all twelve voices**: the bass drum, the snare, the cymbal,
the two hi-hats, the two congas, the two toms, the cowbell, the rimshot and the
claves.

| # | Instrument | Rhythm code | Engine | Status |
|---:|---|---|---|---|
| 0  | Bass Drum  | BD  | `KR55_ENGINE_KICK`   | implemented |
| 1  | Snare      | SD  | `KR55_ENGINE_SNARE`  | implemented |
| 2  | Cymbal     | CY  | `KR55_ENGINE_CYMBAL` | implemented |
| 3  | Closed Hat | HH1 | `KR55_ENGINE_CLOSED_HAT` | implemented |
| 4  | Open Hat   | HH2 | `KR55_ENGINE_OPEN_HAT` | implemented |
| 5  | Low Conga  | LC  | `KR55_ENGINE_CONGA` | implemented |
| 6  | High Conga | HC  | `KR55_ENGINE_CONGA` | implemented |
| 7  | Bass Tom   | BT  | `KR55_ENGINE_TOM`   | implemented |
| 8  | Tom-Tom    | TT  | `KR55_ENGINE_TOM`   | implemented |
| 9  | Rim-Shot   | RS  | `KR55_ENGINE_RIMSHOT` | implemented |
| 10 | Claves     | CL  | `KR55_ENGINE_CLAVES`  | implemented |
| 11 | Cow Bell   | CB  | `KR55_ENGINE_COWBELL` | implemented |

The rhythm codes are the ones used by `docs/rhythms.md`. The default sample rate
is 44,100 Hz (`KRYPTON_DEFAULT_SAMPLE_RATE`).

The tables below list the nominal values. Frequencies are Hz, times are
microseconds, envelope amplitudes and filter coefficients are Q30 (1.0 =
`1 << 30`), and gains are Q16 (65536 = 1.0). Audio samples are Q31.

## Shared building blocks

### Oscillator and sine table

A 28-bit phase accumulator. `inc = round(freq * 2^28 / sample_rate)`, and a
sample is a linearly interpolated lookup in the shared 1024-entry sine table.
The table is rebuilt once from the flash-resident first quadrant; every pitched
voice uses the same oscillator. A "frequency" always means the fundamental of
that voice.

### Two-stage exponential envelope

The voice envelope (`struct kr55_env2`) is the sum of a fast and a slow
one-pole decay, each started at full scale on the trigger and scaled by its
amplitude on output, with a short one-pole attack ramp multiplied on top:

```text
env(t) = (Af·exp(-t/τf) + As·exp(-t/τs)) · attack(t)
```

The two states and the amplitudes are Q30. The sum can reach 2.0, which Q30
holds and Q31 does not, so the output is saturated in Q30. The attack ramp
multiplies the output without touching the states; end gates read
`kr55_env2_level()` (the un-ramped fast + slow sum) so a voice is never judged
silent during its own attack.

The decay rates come from the shared microsecond helper:

```text
coef = 1 / ((t_us + 100) * 0.4 * sample_rate)   (Q30)
```

The +100 µs and 0.4 factors mean `t_us` is a fit parameter, not a hard end
point; the effective time constant is about `0.4 * t_us`. Pitch sweeps and the
attack ramp use a literal-time-constant helper instead,
`coef = 1/(tau * fs)`, because they are physical times.

Two stages that share one rate with amplitudes summing to 100 % add to a
single exponential; the kick, both congas, both toms, the rimshot and the
claves use that form so the two-stage structure renders one measured decay.

```text
value
  1.0 │      ,-.
      │    ,'   `-.
      │  ,'       `-.
  0.0 │/'           `-.._        (attack ramp -> fast+slow decay)
      └─────────────────────→ time
```

This staged envelope (`struct kr55_env`, attack → decay → idle, with an
optional HOLD) has been removed; the shared layer now only keeps the
one-time-constant exponential decay shown above.

### End gate

A threshold comparator followed by a one-pole release and a per-voice idle
flag (`struct kr55_end_gate`). While the input level is at or above the
threshold the gate opens to unity; once it falls below, the gate closes through
the release one-pole, then idles the voice. The release time goes through the
same microsecond helper as the envelope rates, so table values like the
closed hat's 11 ms are fit parameters with a ~4.5 ms effective fade. The gate
is used by the snare, the cymbal, both hats, the cowbell, the claves, the high
conga and both toms to bound tails that the envelopes alone do not accelerate.

### Biquad

A direct-form I biquad in Q30 coefficients with Q31 state. Three RBJ shapes are
available:

- **high-pass**, fixed `Q = 1/sqrt(2)`;
- **band-pass**, with a per-voice resonance in Q8.8;
- **low-pass**, fixed `Q = 1/sqrt(2)`.

The `set_*_coeffs()` variants write coefficients without clearing the state, so
a run-time change does not click; the `set_*()` variants also clear the state.
All voices are configured with the `set_*()` variants at setup; a trigger
resets a filter's state explicitly with `kr55_biquad_clear()`.

### Swept sine body

A sine-table oscillator whose phase increment sweeps exponentially from a start
frequency to an end frequency, scaled by the two-stage envelope
(`struct kr55_body`). This is the pitched part of the kick, the snare body,
both congas and both toms.
The phase increment is interpolated once per sample; the pitch rate is a true
one-pole time constant. A pitch time of zero pins the oscillator at the end
frequency.

```text
                 ┌──────────────┐
 trigger ───────>│  pitch sweep │── inc ──┐
                 └──────────────┘         │
                 ┌──────────────┐         ▼
                 │   envelope   │───────>(×)──> body
                 └──────────────┘
```

### Shapers and DC blocker

`kr55_softclip_q31()` is a symmetric soft clip over [-3, 3], interpolated from a
256-entry table. It can return up to ±10× full scale, so it returns `int64_t`.

`kr55_kick_saturate()` is the asymmetric kick shaper:

```text
y = x + (a * x^2) >> 31          a ≈ 0.195
```

The even `x^2` term adds the measured second harmonic, and it also biases the
waveform upward. `struct kr55_dc_block` removes that offset with a one-pole
tracker at a ~20 Hz corner.

### Noise and PRNG

The noise source is a 32-bit xorshift. The shared noise bus feeds it through two
cascaded half-gain one-poles ("red" noise); the frame also carries the raw white
sample (`noise_raw`) for voices that want to shape the junction noise
themselves. The snare rattle uses the raw source; the congas and the tom-tom
use the filtered "red" source through an extra low-pass.

## Shared metallic and noise buses

Each context owns one Ring1 sample, one Ring2 sample and one noise sample,
generated per sample (`src/kr55_buses.c`) — but only for the buses actually
needed by the voices active in the current buffer: when no active voice
consumes a bus, its generator (PRNG, ring oscillators, filters) is skipped
until the next `krypton_trigger`. The noise bus is consumed by the snare (the
raw white sample), the congas' attack burst, the tom-tom's noise bed and the
cymbal's wash; Ring2 feeds the cowbell. Ring1 is the common source of the
cymbal and both hats, so all three carry the same partial grid.

### Ring1

Three (high, low) comparator pairs from the KLM-199 sheet, XORed by a 4070 and
summed into the Q15 base junction, then a 100 Hz high-pass:

| Pair | High `a` | Low `b` |
|---:|---:|---:|
| 0 | 8425 Hz | 261 Hz |
| 1 | 8948 Hz | 628 Hz |
| 2 | 13246 Hz | 1413 Hz |

The values are the recorded unit's trimmer settings (1–4 % flat of the
schematic's 8529/9073/13500 Hz and 272/633/1458 Hz). The comparator outputs are
squares, so each core is a half-cycle band-limited pulse (PolyBLEP edges) and
the pair product is their XOR. That product carries the full `n·a ± m·b` comb,
which is the recorded metallic grid **and** its dense inter-partial texture. The
three weighted pair products are summed, with the cross-pair intermodulation
(the Q15 base-junction term) computed at twice the sample rate and filtered
through the capture chain's ~20.5 kHz antialias pair. A small junction-capacitance
derivative of the cross sum weights the IM lines by frequency, which lifts the
recorded sum family (`f0+f1` = 16480 Hz, `f0+f4` = 20520 Hz). The junction has
finite headroom, so the bus is scaled to unity before the high-pass.

Pair 2's low comparator carries the KLM-199 XOR input capacitance (a ~2.2 nF
cap against the ~22 kΩ source, a 3.2 kHz one-pole on its square). It leaves the
1413 Hz fundamental nearly intact and suppresses its ninth harmonic, whose
difference against the 13246 Hz partner would otherwise fold a 529 Hz line into
the low Ring1 family.

The sheet also routes the board's noise generator through VR10 into the 4070
network. The model feeds that noise into the summing node band-limited above
about 6 kHz, so it adds the metallic-band sideband floor and not a low hiss;
the level is the VR10 trim. The generator's low-passed red copy is *not*
injected at baseband: the recorded cymbal's sub-5 kHz band carries no such
haze, and a baseband red tap measured several decibels too much noise below
3 kHz on the cymbal one-shot. The hats keep their floor from the same white
sideband tap band-passed at 10 kHz.

The high oscillator is at 13246 Hz, so the fixed frequencies assume a sample
rate of at least about 32 kHz. The validated configuration is 44.1 kHz.

### Ring2

Two pulses, 716 Hz and 3826 Hz on the recorded unit (nominal 731/3946 Hz; duty
45 % and 43 %), mixed dry with their XOR product, then a ~250 Hz high-pass:

| Term | Weight (Q30) |
|---|---:|
| dry 1 (716 Hz) | 0.11 |
| dry 2 (3826 Hz) | 0.125 |
| XOR product | 0.135 |

The relative fit is dry1 0.88, dry2 1.0 and XOR 1.08; the whole set is halved
for the cowbell's default -6 dB level and also keeps the filtered excursion
well below saturation. The level is set here in generation rather than by a
per-sample output trim. The duties sit near
half-cycle because the measured cowbell has weak even harmonics and strong odd
ones (2148/3579/11480 Hz); a narrow pulse would over-emphasise the 2f lines and
tilt the octave-band balance. The dry terms carry a duty-asymmetry DC term that
the 250 Hz high-pass removes. The product-of-signs form flips only the XOR
term, which the fitted weights absorb.

### Noise bus

`xorshift32` through two one-pole low-passes (shift 1 each, so each stage's
corner is near 5.1 kHz at 44.1 kHz). The frame carries:

- `noise_raw` — the unfiltered white sample;
- `noise` — the filtered "red" sample.

## Bass drum engine

A swept sine body, an asymmetric saturator and a DC blocker, plus the trigger
pulse that the non-inverting op-amp feeds through to the output:

```text
             ┌───────────────┐   ┌──────────┐   ┌──────────┐
 trigger ───>│ body 59→54 Hz │──>│ saturate │──>│ DC block │──┐
        │    └───────────────┘   └──────────┘   └──────────┘  │
        │    ┌───────────────────────────┐                    (+)
        └───>│ pulse 0.4 ms rise, 1.4 ms │────────────────────┘──> voice
             └───────────────────────────┘
```

| Parameter | Value | Meaning |
|---|---:|---|
| start pitch | 59 Hz | attack pitch |
| end pitch | 54 Hz | settled pitch |
| pitch time | 25 ms | sweep time constant |
| fast decay | 120 ms fit | 90 % of the envelope, ~48 ms effective |
| slow decay | 120 ms fit | 10 % of the envelope, shares the fast rate |
| attack | 1.5 ms | amplitude ramp |
| body gain | 0.83 (Q16) | level into the shaper |
| saturator | a = 200/1024 ≈ 0.195 | second-harmonic drive |
| DC blocker | 20 Hz | removes the saturator offset |
| trigger pulse | 0.4 ms rise / 1.4 ms decay, 2.8× feed gain (≈ −1.15× body peak) | feedthrough click |
| trim | unity | fixed output trim |

The decay is a fit parameter, so the effective time constant is about
`0.4 * 120 ms ≈ 48 ms`, which is the single exponential measured from the
reference. The saturator adds the measured second harmonic; the DC
blocker that follows removes its offset. The voice idles when the body envelope
ends.

The trigger pulse is the feedthrough path on the KLM-199 sheet: the trigger
reaches the op-amp's non-inverting input through `C2`/`R3`, and the
Bridged-T gives unity feedback at DC, so a short negative pulse appears at the
output. Its `R3·C2 ≈ 10 kΩ · 0.14 µF ≈ 1.4 ms` decay is the click heard at
the strike; the reference waveform shows it as a negative lobe that peaks about
0.4 ms after the trigger and returns to zero in roughly 2 ms, before the body's
first positive peak. It is added after the body's saturator/DC path so it keeps
its own shape, and it is not a change to the oscillator's start phase: the body
still begins at the zero crossing and its later lobes match the reference. The
feed envelope runs at a 2.8× gain; the pulse is short enough that it reaches
the output rail, so it measures about −1.15× the body peak in the render.

See `docs/validation.md` for the measured envelope and spectral distances.

## Snare engine

A pitched body plus a bright filtered-noise rattle, followed by the output
shaper, output roll-off and end gate:

```text
               ┌──────────────────┐
  trigger ────>│ body 248→237 Hz  │──> (× body gain) ──────────┐
               └──────────────────┘                            │
                ┌───────────┐                                  │
                │ noise_raw │──> HP 600 Hz ──> (× rattle env)─(+)
                └───────────┘                                  │
                                                               │
               ┌───────────────────────────────────────────────┘
               ▼
           even term ──> softclip ──> DC block ──> LP 11kHz ──> end gate ──> voice
```

| Parameter | Value | Meaning |
|---|---:|---|
| body start / end | 248 / 237 Hz | pitched body |
| body pitch time | 60 ms | sweep time constant |
| body fast decay | 10 ms fit | 35 % of the body envelope |
| body slow decay | 75 ms fit | 65 % of the body envelope |
| body attack | 1 ms | amplitude ramp |
| body gain | 1.0 (Q16) | level into the mixer |
| rattle fast decay | 5 ms fit | 25 % of the rattle envelope |
| rattle slow decay | 230 ms fit | 75 % of the rattle envelope |
| rattle high-pass | 600 Hz | noise shaping |
| rattle gain | 0.45 (Q16) | body/rattle balance |
| shaper even term | 0.5 (Q30) | mild second-harmonic drive |
| shaper rescale | ÷10 | undoes the soft-clip table scale |
| output DC blocker | 20 Hz | removes the shaper offset |
| output low-pass | 11 kHz | output roll-off |
| gate threshold | 380000/10^6 ≈ −8.4 dB | closes after the rattle plateau |
| gate release | 76 ms fit | ~30 ms effective fade after the gate closes |
| trim | unity | fixed output trim |

The rattle uses `noise_raw`, the unfiltered white source, through its own
high-pass and its own two-stage envelope. The body and rattle are summed in
64-bit precision, driven through a mild even term and the symmetric soft clip,
then DC-blocked and low-passed. The end gate follows the rattle envelope: it
opens on the trigger and closes once the tail falls below the threshold,
releasing the whole voice. That acceleration supplies the measured T20/T40 and
the bounded tail; the body envelope alone cannot produce it.

The voice idles only when the body envelope, the rattle envelope and the gate
are all idle.

## Conga engine

The low and high conga share one engine. A swept sine body carries the drum,
and a short low-passed noise burst supplies the conga's attack and the trigger
bleed the hardware mixes into this voice. The low conga's reference is the
Concrete Collage capture; the high conga is calibrated to its own Electric
Druid one-shot at 176 → 166 Hz, which sits above the low conga's 154 → 131 Hz as the
circuit's nominal ratio predicts, and whose tail is trimmed while still
audible. These figures are the tuned engine bodies: the harness pitch windows
read the renders 147.0 → 131.5 and 172.5 → 166.5 Hz against capture reads of
147.5 → 131.0 (Concrete) and 173.5 → 166.5 Hz (Electric Druid); see
`docs/validation.md`.

```text
              ┌──────────────────┐
 trigger ────>│ body 154→131 Hz  │──> (× body gain) ──> (× end gate*) ─┐
              │ (high 176→166)   │                                     │
              └──────────────────┘                                     │
               ┌───────────┐                                           ▼
               │ red noise │──> LP 700 Hz ──> (× attack env) ─────────(+)──> voice
               └───────────┘
    * the end gate is enabled on the high conga only
```

| Parameter | Low conga | High conga | Meaning |
|---|---:|---:|---|
| body start / end | 154 / 131 Hz | 176 / 166 Hz | pitched body |
| body pitch time | 60 ms | 50 ms | sweep time constant |
| body fast decay | 160 ms fit | 128 ms fit | 90 % of the body envelope |
| body slow decay | 160 ms fit | 128 ms fit | 10 % of the body envelope |
| body attack | 2 ms | 1 ms | amplitude ramp |
| body gain | 0.707 (Q16) | 1.0 (Q16) | level into the mixer |
| attack fast decay | 2 ms fit | 2 ms fit | 60 % of the noise envelope |
| attack slow decay | 8 ms fit | 8 ms fit | 40 % of the noise envelope |
| attack low-pass | 700 Hz | 5000 Hz | soft thump (low) / brighter click (high) |
| attack gain | 0.085 (Q16) | 0.24 (Q16) | body/attack balance |
| end gate threshold | 0.5 % | 0.5 % | bounds the trimmed conga tail |
| end gate release | 20 ms fit | 10 ms fit (~4 ms) | short final fade |
| trim | unity | unity | fixed output trim |

Through the microsecond helper the low conga's 160 ms fit value is an
effective time constant of about 64 ms; the high conga's 128 ms fit is about
51 ms. Both congas' captures are cut while their tails are still audible, so
both run the shared end gate: it closes at the 0.5 % level (about −46 dB, after
T40) and fades through a few milliseconds, bringing the render to the captured
tails (the low conga to 359 ms and the high conga to 283 ms) instead of the
envelope's much longer natural tail. Measured with the same 2 ms envelope, the
high conga lands at T20/T40 107/231 ms with a 283 ms end against the capture's
108/231/281 ms (see `docs/validation.md`). The high conga's attack is brighter
than the low conga's: the captured onset has a short mid/high click, so its
noise attack is low-passed at 5 kHz at 24 % with a 1 ms ramp (the low conga
keeps the 700 Hz / 12 % / 2 ms soft thump). That lifts the 50 ms centroid from
176 to 191 Hz against the capture's 192 Hz and trims the envelope distance to
1.12 dB without changing the envelope marks. The hardware shares one pink-noise
attack sub-circuit between the two congas; the engine instead calibrates a
separate attack per voice, so a same-step pair has two attack bursts (see
[Circuit fidelity notes](#circuit-fidelity-notes)).

## Tom engine

The low/high conga and the bass/tom-tom are the same switched Bridged-T
circuit, selected by the pattern's `c` line. The toms share the congas' swept
body but take two conga-only parts out of the path: there is **no low-passed
noise attack** (IC5.3/IC5.1 switch that burst for the congas only), and the trigger
pulse feeds the resonator directly, so the onset is an abrupt near-full-scale
strike. The tom setting also changes the clipping-branch resistance (the 3M2
diode network); it is large enough that only the top of the attack waveform
bends, adding the measured ~6 % third harmonic that fades as the amplitude
falls.

```text
             ┌───────────────────────────┐
  trigger ──>│ body (160→121/230→184 Hz) │──> (× env) ──> light clip ──┐
             └───────────────────────────┘                             │
                                                                       ▼
   sub-octave (×0.5) ─────────────────────────────────────────────────(+)
                                                                       │
    ┌───────────┐                                                      ▼
    │ red noise │──> HP 80 ──> LP 350 ──> (× noise env) ──────────────(+)
    └───────────┘                                                      │
                                                                       │
                            ┌──────────────────────────────────────────┘
                            ▼
                       end gate (level: max of body, noise envelopes) ──> voice
```

| Parameter | Low tom | Tom-tom | Meaning |
|---|---:|---:|---|
| body start / end | 160 / 121 Hz | 230 / 184 Hz | pitched body |
| pitch glide | 150 ms bend | 105 ms bend | quadratic `f = end + span·(1 − (t/T)²)` |
| body fast / slow decay | 150 ms fit | 190 ms fit | 90 % / 10 %, one rate |
| body attack | 0.8 ms | 0.8 ms | amplitude ramp |
| body gain | 1.0 (Q16) | 1.0 (Q16) | level into the shaper |
| clip drive | 1.0× (Q16) | 1.0× (Q16) | light diode branch |
| clip scale | 0.105 (Q16) | 0.075 (Q16) | diffuse body, incl. placement |
| sub-octave | 0.01 at ×0.5 | 0.08 at ×0.5 | low bed under the body |
| noise gain | 7.0 (Q16) | 8.75 (Q16) | red-noise bed level, incl. placement |
| noise fast / slow decay | 30 / 450 ms fit | 30 / 450 ms fit | 85 % click + 15 % tail |
| noise high-pass / low-pass | 80 / 350 Hz | 80 / 350 Hz | keeps the bed low and red |
| gate threshold | 0.32 % | 0.32 % | bounds the trimmed capture tail |
| gate release | 38 ms fit | 38 ms fit | short effective fade |
| trim | 3.5× | 2.5× | folded at setup, no per-sample multiply |

Both toms use the same path. The low tom is the tom-tom generator tuned lower,
not the separate one-body-plus-overshoot voice it used to be. The Concrete
Collage low-tom capture supplies the second reference: after a ~0.65 frequency
scale its spectral shape matches the high-tom capture (correlation 0.978), and
its T20/T40 lengthen by about the same 1/0.65 ratio, so it is the same
resonator/generator at a lower tuning rather than a different circuit model.
It shares the tom-tom's body
envelope: the body is tuned 160 → 121 Hz (about 157 Hz at the onset by the
pitch windows) and settles near 121 Hz. The render measures T20/T40 113/251 ms
against the capture's 120/252 ms by the second-reference methods in
`docs/validation.md`. Its noise bed uses the tom-tom's general shape (the same
fast/slow envelope and high-/low-pass corners) at a lower gain, so it stays a
little quieter; the shared bed deliberately extends the audible end to ~726 ms
rather than the capture's 366 ms. The sub-octave is nearly off. The captures are matched
without using their recorded levels, so the voice levels come from the
post-clip gains: both toms carry their kit placement as a setup-folded factor
on the body scale and noise gain (3.5× low tom, 2.5× tom-tom), following the
cymbal and hi-hat precedent, so no per-voice trim runs per sample. This
supersedes the earlier fit that tied the low tom to the ~2× rms ratio measured
between the two separately made captures.

The body follows the same `struct kr55_body` swept sine as the congas but uses
the optional **quadratic pitch bend** (`f = end + span·(1 − (t/T)²)`) instead of
the one-pole exponential sweep: it holds the attack pitch and then drops
faster, the shape both captures show. The light 3 % clip keeps the body diffuse.
The sub-octave at half the swept pitch supplies the under-100 Hz content, and
the red noise bed (a short click over a longer tail) is summed after the body
clip. The end gate follows the louder of the body and noise levels, so the
noise tail is not cut at the body's earlier mark.

The tom-tom is still calibrated to its original Electric Druid capture, not to a fixed
interval above the low tom. Its ~200 Hz energy is a diffuse two-mode ring over
a strong low bed, and its pitch holds high briefly and then bends down. The
remaining 1/3-octave distance (L1 0.77) is that capture's two-mode ~280–320 Hz
partials and its fast broadband trigger click, which the single sine-plus-clip
body does not reproduce (see `docs/validation.md`). Its gains carry the 2.5×
mix-placement factor, folded at setup; the capture's recorded level is not
used.

## Cowbell engine

The cowbell shapes the shared Ring2 bus with a short two-stage envelope and a
release fade that bounds the tail:

```text
 ┌───────────┐
 │ Ring2 bus │──> (× envelope) ──> (× release gate) ──> voice
 └───────────┘
```

| Parameter | Value | Meaning |
|---|---:|---|
| dry 1 / dry 2 | 716 / 3826 Hz | Ring2 oscillators |
| fast decay | 50 ms fit | 100 % of the fast stage, ~20 ms effective |
| slow decay | 155 ms fit | 40 % of the slow stage, ~62 ms effective |
| attack | 2 ms | amplitude ramp |
| gate threshold | 10 % | envelope level where the fade starts |
| gate release | 85 ms fit | ~34 ms effective fade |
| trim | unity | fixed output trim |

The two stages start at full scale, so the initial envelope sum is 1.4. The
fast stage sets the initial snap and the slow stage at 40 % keeps the two-tone
ring. The end gate follows the un-ramped envelope level: it holds the output at
unity until the level falls to 10 % (about 23 dB below the initial sum), then
closes through the release one-pole. That fade supplies the measured T40 and
bounds the tail; no exponential sum can produce the accelerating decay the
sample shows. The voice idles when both the envelope states and the gate are
empty.

T20 is set by the envelope and T40/duration by the fade. Measured against the
reference one-shot (T20 82 ms, T40 150 ms, duration 202 ms), the render lands
at about 81 / 137 / 215 ms, with an envelope distance of 3.05 dB and a
1/3-octave spectral L1 of 0.082; the octave-band energy fractions over the
comparison window (averaged 2048-point spectra, 512-sample hop) are within
about one point on every band. The Ring2 spectrum carries the 716, 3826,
3110, 4542, 2148 and 11480 Hz lines. See `docs/validation.md` for the full
comparison, including the octave-band table and the shorter T40 with longer
audible end.

## Cymbal engine

The cymbal is the circuit's passively mixed Ring1 elements split into three
VCAs: a fast bright "ting" (C26 1 nF / R44 33 K, the sheet's 4.8 kHz
coupling), a short low-band strike burst that carries the recorded attack's
sub-2 kHz kick, and the slower body VCA that carries the difference-tone
family. A white-noise wash with a slow decay supplies the broadband tail:

```text
    ┌───────┐     ┌────────────┐
    │ Ring1 │─┬──>│ HP 4.8 kHz │──> (×AM) ──> fast "ting" VCA ─────────┐
    └───────┘ │   └────────────┘                                       │
              │   ┌─────────┐  ┌────────────┐                          ▼
              ├──>│ LP 1.6k │─>│   strike   │─> short "strike" VCA ───(+) ─> gate ─┐
              │   └─────────┘  └────────────┘                          ▲           │
              │   ┌─────────┐  ┌────────────┐                          │           │
              └──>│ LP 3.6k │─>│ HP 150 Hz  │──────── body VCA ────────┘           │
                  └─────────┘  └────────────┘                                      │
                                                                                   │
                       ┌─────────────┐  ┌───────────┐                              ▼
                       │ white noise │─>│ HP 180 Hz │──> wash VCA -> wash gate -> (+)
                       └─────────────┘  └───────────┘                              │
                                                                                   ▼
                                                                                 voice
    (×AM) control: |Ring1| ──> LP 3 kHz ──> DC block 20 Hz; ting depth 0.28
    * the ting path adds +15 % of a 9 kHz high-pass and +40 % of the squared
      ting in 5.5-7 kHz; the body adds +25 % of src² in 2.8-4.5 kHz
```

| Parameter | Value | Meaning |
|---|---:|---|
| ting fast decay | 120 ms fit (~48 ms) | fast ting VCA stage |
| ting slow decay | 450 ms fit (~180 ms) | slow ting VCA stage |
| ting fast / slow amplitude | 0.496 / 0.113 (Q30) | the two ting stages |
| ting attack | 1.2 ms | amplitude ramp |
| ting coupling high-pass | 4.8 kHz | C26/R44, the sheet's Ring1 feed |
| ting air shelf | 9 kHz high-pass, +15 % | lifts the >10 kHz ting tail |
| ting difference band | squared ting, BP 5.5–7 kHz, ×0.40 | the 14659–{8164,8320,8685} lines |
| strike decay | 10 ms fit (~4 ms) | strike-burst VCA |
| strike low-pass | 1.6 kHz | the recorded strike's low band |
| strike amplitude | 0.283 (Q16) | strike-burst peak |
| body decay | 450 ms fit (~180 ms) | body VCA |
| body attack | 160 ms | the difference-tone family's slow rise |
| body band | LP 3.6 kHz, HP 150 Hz | body VCA band |
| body nonlinear | src² × 0.25, HP 2.8 kHz / LP 4.5 kHz | cascode-style body lines |
| body weight | 0.113 (Q16) | body VCA gain |
| ting AM control | abs(Ring1), LP 3 kHz, DC 20 Hz | VCA feedthrough, 0.28 depth (the `rattle_gain` slot) |
| wash source | shared white noise, HP 180 Hz | the recorded broadband tail |
| wash envelope | 2 ms ramp, 70/700 ms fit (50/47 %) | fast rise, long decay |
| wash gain | 0.0021 (Q16) | wash/metallic balance |
| wash end gate | 3.0 % / 120 ms fit | bounds the wash tail at the recorded end |
| gate threshold / release | 4.5 % / 2.0 s fit (~0.8 s) | bounds and fades the metallic tail |
| trim | 2.0 (Q16) | restores the level lost to the Ring1 headroom scale |
| mix placement | -3 dB | folded into the envelope and path gains at setup, no per-sample gain |

At setup the 2.0 trim and the -3 dB placement fold into the path gains, so the
ting stages run at 0.991/0.227, the strike at 0.566, the body at 0.227 and the
wash at 0.0042; no per-sample gain stage is added.

The attack transient is the reference's shape: the ting and the strike both
peak inside the first 5 ms, so every band starts at its maximum and decays.
The strike is low-passed at 1.6 kHz — the recorded burst's kick sits below the
ting's brightness — and its ~4 ms decay hands the low band over to the wash.
The body keeps the 150 Hz–3.6 kHz band and adds the squared-source band at
2.8–4.5 kHz, so its difference-tone family rises over the 160 ms attack rather
than at the strike. The parallel 9 kHz shelf and the squared-ting 5.5–7 kHz
band add the reference's rising air-band and mid-band lines.

The wash is the shared *white* noise (not the red copy) high-passed at 180 Hz,
so the tail's floor is flat from ~200 Hz to 16 kHz as the recorded tail is. It
rises within ~2 ms and decays through the 70/700 ms fit envelope (50/47 %,
about 28/280 ms effective). The wash has its own end gate (3 % threshold,
120 ms fit release) added after the metallic gate: it outlives the metallic
tail and ends at the recorded ~1.06 s.

The ting path carries the VCA control feedthrough: `abs(Ring1)` low-passed at
~3 kHz and DC-blocked, 0.28 depth on the ting. That control puts the ±beat
sidebands around the metallic lines. The strike and body paths are not
modulated by it in this model; their difference-tone content comes from the
squared-ring bands instead.

The render measures T20/T40/duration 161/508/1083 ms against the same-method
reference 150/451/1057 ms, and it carries the
8164/8320/8685/9576/11834/14659 Hz grid. The octave bands are
0.0/0.0/0.5/12.4/87.0 % against the reference's 0.0/0.0/0.1/4.3/95.5 %, so the
added squared-ring bands leave the render about 8 points high in 3–8 kHz and
correspondingly low in the air band; that is the main remaining spectral
delta. The 0.5–5 kHz line/noise contrast is 21–23 dB over the attack, against
the reference's 25–26 dB.

## Hi-hat engines

Both hats share one source path: the Ring1 bus through a ~10 kHz band-pass,
which is the transistor Bridged-T of the circuit. Only the envelope and the
flip-flop differ.

### Closed hi-hat

The closed hat uses the circuit's two-speed envelope, an initial fast "ting"
over a softer body, and an end gate that bounds the exponential's otherwise
far-too-long tail:

```text
 ┌───────┐  ┌────────────┐
 │ Ring1 │─>│ BP 10 kHz  │──> (× env) ──> (× end gate) ──> voice
 └───────┘  └────────────┘
```

| Parameter | Value | Meaning |
|---|---:|---|
| fast decay | 37.5 ms fit | fast stage, full scale (~15 ms effective) |
| slow decay | 112.5 ms fit | slow stage (~45 ms effective) |
| slow amplitude | 50 % | slow/fast balance |
| band-pass | 10 kHz | hat tone |
| attack | 0.5 ms | amplitude ramp |
| gate threshold | 9.5 % | closes near 73 ms |
| gate release | 11 ms fit | ~4.5 ms fast fade |
| trim | 2.0 (Q16) | restores the level lost to the Ring1 headroom scale |

Measured against the reference (same-method T20 62 ms, T40 94 ms, duration
106 ms) the render lands at 61/85/99 ms, with a 10 ms envelope distance of
1.27 dB. The end gate supplies the accelerating tail.

### Open hi-hat

The open hat is one Ring1 element held open by the circuit's flip-flop. The VCA
sits at full gain for a ~120 ms plateau, so the shared bus's own beating is the
early amplitude modulation, then a post-hold one-pole decays the tail and the
end gate accelerates the final fade. A later **closed** hit cuts the tail,
exactly as the hardware's comparator releases the VCA:

```text
 ┌───────┐  ┌────────────┐   ┌────────────┐   ┌──────────────┐
 │ Ring1 │─>│ HP 900 Hz  │──>│ BP 10 kHz  │──>│ hold → decay │──> (× gate) ──> voice
 └───────┘  └────────────┘   └────────────┘   └──────────────┘
```

| Parameter | Value | Meaning |
|---|---:|---|
| plateau | 120 ms | flip-flop holds the VCA open |
| decay | 150 ms fit | post-hold one-pole (~60 ms effective) |
| high-pass | 900 Hz | removes the Ring1 sub-800 Hz difference products |
| band-pass | 10 kHz | same tone as the closed hat |
| attack | 2 ms | amplitude ramp |
| gate threshold | 11.45 % | release starts near 250 ms |
| gate release | 37.5 ms fit | ~15 ms accelerating end fade |
| cut release | ~2 ms | closed-hat trigger releases the VCA |
| trim | 2.0 (Q16) | restores the level lost to the Ring1 headroom scale |

The same-method 2 ms RMS envelope of the reference has T20 225 ms (the AM lobe
peaks near 42 ms), T40 275 ms and a 303 ms duration; the render measures
239/277/321 ms with a 10 ms envelope distance of 1.19 dB. The summary's 184 ms
T20 uses a waveform-peak reference, not this RMS envelope. The closed hit starts
a short release; `krypton_test --hats` confirms the open tail is gone after it.

## Rimshot engine

The KLM-199 bridged-T resonator, rung by the trigger, feeding the output
diode clamp through a current-limiting resistor and the `C80`/`R137` output
coupling:

```text
                   ┌────────────────────┐   ┌──────────────┐   ┌────────────┐
  trigger ────────>│ bridged-T ~495 Hz  │──>│ diode clamp  │──>│ C80/R137 HP│──> voice
                   │ Q ~ 5, ~3.2 ms ring│   │(R136 current)│   │  ~1.6 kHz  │
                   └────────────────────┘   └──────────────┘   └────────────┘
```

| Parameter | Value | Meaning |
|---|---:|---|
| body pitch | 495 Hz | bridged-T `f0` (`R134 470k`, `R135 4.7k`, `C77/C78 6.8n`) |
| fast / slow decay | 8.5 ms fit each | one ~3.3 ms effective ring exponential |
| attack | 0.8 ms | forced response while the trigger pulse drives the bridge |
| clamp drive | 3.5× (Q16) | ring level into the diode rail |
| clamp rail | 0.5 full scale | flat-rail approximation of `D25`/`D26` |
| output high-pass | 1.6 kHz | `C80` (1 nF) into `R136` plus the light load |
| placement gain | +3 dB (1.41×) | voice-layer trim, like the other fixed voices |

The resonator output reaches the anti-parallel diode pair as a **current**
through `R136` (100 kΩ), so the clamp sits *after* the decaying ring. It is a
near-flat rail with a soft knee (the engine uses a flat-rail limit, the cheap
form of the diode log knee). The `C80`/`R137` high-pass then differentiates the
clamped shelves, producing a sharp peak just before every ring zero crossing
and a harmonic burst twice per cycle. Because the clamp engages only while the
ring is above the rail, the harmonics and the >2 kHz bursts fade faster than
the fundamental and the tail becomes a clean sine — exactly the measured
behaviour. The first clamped excursion is the onset spike, so there is no
separate trigger click, dry feed or Ring1 bleed.

The rendered voice measures T20/T40 12/20 ms and a 33 ms end, with a whole-shot
correlation of about 0.89 and a residual of 46 % of the reference RMS; the
octave shares are 0.0/96.1/3.7/0.2/0.0 % against the reference's
0.4/94.6/4.6/0.2/0.1 %. The early odd harmonics and the 958 Hz (2 × f0) burst
train now emerge from the clamp and output high-pass rather than from a
synchronous pulse added on top of the body.

## Claves engine

A fixed 2450 Hz sine, mildly clipped for the small third harmonic, with a fast
end gate:

```text
              ┌──────────────┐   ┌───────────┐   ┌──────────┐
 trigger ────>│ body 2450 Hz │──>│ soft clip │──>│ end gate │──> voice
              └──────────────┘   └───────────┘   └──────────┘
```

| Parameter | Value | Meaning |
|---|---:|---|
| body pitch | 2450 Hz | fixed, no sweep |
| fast / slow decay | 8.5 ms fit each | one ~3.4 ms effective exponential |
| attack | 0.5 ms | amplitude ramp |
| shaper drive | 3× (Q16) | adds the measured ~3–4 % third harmonic |
| shaper scale | 0.1 (Q16) | undoes the clip table's 10× range |
| gate threshold | 10 % | closes the gate at about −20 dB |
| gate release | 5 ms fit | ~2 ms effective fade |
| trim | unity | fixed output trim |

The gate is what turns the exponential into the measured 8/10 ms T20/T40 and
the short ~17 ms end: it closes once the body envelope falls to 10 % and then
releases quickly. The rendered voice measures T20/T40 8/11 ms and a 16 ms
audible end, matching the 8/10/17 ms reference closely.

## Mixing and level

The engines return a raw voice. The mixer stores one gain and one pan per
instrument, the master volume scales the summed channels, and the six panel
faders are conveniences over the instrument gains: each writes every
instrument its group carries.

```text
voices ──> (× per-instrument gain) ──> (× pan L/R) ──> L/R sums
        ──> (× master gain) ──> saturate ──> Q15 per channel
```

- **Trim** — `voice->trim_q16`; a fixed synthesis trim, folded into the
  engine's existing gains and filter constants at setup so it costs no
  per-sample multiply: unity for the body voices, 2.0 for the Ring1 voices
  (cymbal and both hats) to restore the level removed by the shared bus's
  0.5 headroom scale, and the toms' and rimshot's mix-placement factors. It
  is not a panel control.
- **Instrument gains** — one Q16 linear attenuator per instrument in `0..1`,
  default 1.0, set with `krypton_set_instr_gain()`; zero silences the voice.
  This matches the hardware level controls, which cannot boost.
- **Group gains** — the six panel faders from the manual, also `0..1`:
  Bass drum; Snare drum; Cymbal; Hi-hat (both hats); Tom-tom/conga (both
  congas and both toms); Rim-shot/cow bell/claves. Each is set with
  `krypton_set_group_volume()`, which forwards the value to the instruments
  the group carries, so the panel layout and the per-instrument levels cannot
  disagree. The master is the only stage that can boost.
- **Instrument pans** — one Q16 position per instrument in `0..65536`,
  default 32768 (center), set with `krypton_set_instr_pan()`: 0 is hard left,
  65536 is hard right, and the linear law puts half of a centered voice in
  each channel. The gain and the pan fold into one Q25 coefficient per
  channel, so a voice sample is scaled once per channel and a pan takes
  effect at once, also on a sounding voice.
- **Master volume** — a single Q16 linear gain in `0..2`, default 1.0, set
  with `krypton_set_master_volume()`. It scales both channel sums.
- **Limiting** — the channel sums are accumulated in `int64_t`; the output
  conversion removes one guard bit (a divide by two), so up to two full-scale
  voices can sum before the rail and the measured ~2.6× worst-case stack of
  legal simultaneous voices lands near 1.3× full scale, above the rail. A
  soft-knee limiter then maps the region from 0.80 of the Q15 rail to the
  rail with a curve that leaves the knee at slope 1 and reaches the rail at
  slope 0, rounding those dense hits into the rail instead of clipping; the
  final Q15 clamp catches the top code. Define `KRYPTON_OUTPUT_LIMITER` to
  include the limiter; the Makefile defines it by default. Remove that
  definition for the plain hard clamp.
- **Stereo delivery** — the pan split is the only difference between the
  channels. With every pan at its center default the mix is symmetric: both
  channels carry the same samples, each at half of the voice's post-gain
  level.

## Circuit fidelity notes

The voices are calibrated against the reference one-shots rather than built
component-for-component, so several engines deliberately approximate the
circuits described in the Electric Druid KR-55 analysis (see
`docs/references.md`) instead of reproducing their topology. The known deltas
follow; their measured effect on the reference comparison is in
`docs/validation.md`.

- **High conga tuning.** The article states that the High Conga/Tom-Tom
  Bridged-T uses 56 nF instead of the Low Conga/Bass Tom's 68 nF, which should
  push it *above* the low conga. The low conga is now tuned to 154→131 Hz from
  the Concrete Collage capture and the high conga stays on its Electric Druid
  capture at 176→166 Hz, so the two are in the nominal order; each voice follows its own
  recorded unit, so the absolute pitch is that of the captures rather than the
  schematic's exact ratio.
- **Tom-tom spectrum.** The Electric Druid tom-tom capture is a two-mode, noisy
  resonance with strong ~280–320 Hz partials and a broadband trigger click. The
  single swept sine plus the light clip reproduces the pitched body, the settled
  pitch and the octave-band balance, but not those extra modes or the click, so
  its 1/3-octave spectral L1 stays high (see `docs/validation.md`).
- **Snare.** The circuit's Bridged-T body output feeds the noise gate, so the
  rattle bursts share the body's pitch. The engine replaces the body with a
  swept sine and envelopes white noise independently, so it does not reproduce
  the body-frequency gating.
- **Conga bodies.** The two congas' Bridged-T resonators are replaced by the
  shared swept sine with fitted pitch and decay, plus the conga-only
  low-passed noise attack and trigger bleed. The captures fix pitch and decay;
  the resonant network itself is not simulated.
- **Tom bodies.** Both toms share the congas' Bridged-T circuit and are now
  modeled by the same generator: a swept sine through the light clip, with a
  quadratic pitch bend, a sub-octave and a red-noise bed. The low tom is the
  tom-tom path tuned lower rather than a separate voice; the captures' extra
  two-mode partials and broadband click are not reproduced (see below).
- **Conga/tom independence.** The `c` line is the only shared control: the low
  side switches between Low Conga and Bass Tom and the high side between High
  Conga and Tom Tom, but each side has its own Bridged-T circuit and trigger
  pin. Low and high therefore remain independent and can sound together on
  the same step (as Rumba does); a trigger in the other mode releases the
  voices of the previous mode. The hardware's shared Q10 pink-noise attack is
  not reproduced: each conga keeps its own calibrated attack envelope, so a
  same-step pair produces two attack bursts instead of one. This affects the
  attack texture only; the pitched bodies and the trigger rules stay
  independent.
- **Cymbal.** The article's prose describes two elements (a short ting and a
  longer filtered body), while the KLM-199 sheet shows a single cascode PNP
  VCA with a composite envelope and one output high-pass chain. The engine
  follows a three-path reading — ting, strike and body — with the squared-ting
  difference band and the squared-source body band, and adds a separate
  white-noise wash that is not in the circuit. The local investigation found
  the sheet's VCA nonlinearity is the missing mechanism for the capture's late
  difference-tone body, and that the schematic switches noise into the XOR
  network (multiplicative) rather than adding it at the summing node. The
  engine keeps the linear VCA and additive wash because they match the capture
  better at present; both are open deltas. The added squared-ring bands leave
  the render brighter in 3–8 kHz than the capture.
- **Hi-hats.** The Ring1 band-pass and flip-flop hold follow the circuit, but
  the far-too-long analog tail is bounded by an end-gate fade instead of the
  circuit's own decay.
- **Cowbell.** The Ring2 two-pulse dry/XOR mix and high-pass follow the sheet,
  but an end-gate fade replaces the natural exponential tail because the
  capture's T40-to-end drop accelerates.
- **Rimshot.** The resonator is a single clamped oscillator with a flat-rail
  diode approximation rather than the full bridged-T plus current-driven
  anti-parallel pair; the clamp-after-envelope and `C80`/`R137` high-pass
  reproduce the measured decay and burst train.
- **Claves.** The circuit is two chained Bridged-T stages with a diode "noise
  corer"; the engine uses one clipped sine and an end gate as a behavioral
  equivalent.
- **Bass drum.** The circuit is an op-amp Bridged-T; the engine uses a swept
  sine plus an asymmetric saturator. The saturator models the off-center-bias
  clipping, but the resonant network itself is not reproduced.
- **Noise source.** The circuit uses a reverse-biased transistor junction; the
  engine uses a digital xorshift PRNG. The two-pole "red" shaping matches the
  Sallen-Key slope, not the analog source.
- **Ring1 extras.** The engine adds cross-pair intermodulation and a VR10 noise
  injection that are not in the article's prose (they come from the KLM-199
  sheet); the article only describes the three XOR pair products being summed.
- **Envelopes and VCAs.** The analog envelope and VCAs are replaced by a
  two-stage exponential plus an end gate. The gate is a model invention: it
  bounds tails the analog circuit does not accelerate, and it is the reason
  the cowbell, hi-hats, claves, high conga and toms stop earlier than a literal
  envelope would.
