# MIDI and external sync

This page gathers everything the library does with MIDI: following an incoming
MIDI clock, the fixed swing used under that clock, and the policy for MIDI note
events. It consolidates the material that used to live in [api](api.md) and
[swing](swing.md); those pages link here for the details.

The library does not parse MIDI itself. A host decodes the MIDI byte stream and
drives the library through the public API. Two parts of that API are
MIDI-oriented:

- `krypton_clock_tick()` follows an external 24-PPQN MIDI clock.
- `krypton_trigger()` fires a voice; the host maps MIDI note numbers to
  `KRYPTON_INSTR_*` values.

## External MIDI clock

```c
void krypton_set_tempo(krypton_context ctx, uint16_t bpm, uint16_t frac_q16);
void krypton_clock_tick(krypton_context ctx);
```

### Entering and leaving the clock

`krypton_set_tempo(ctx, 0, 0)` is the sentinel of the external clock:

- The sample clock stops moving the playhead. `krypton_process()` still renders
  and decays the voices, but it no longer advances the pattern.
- `krypton_clock_tick()` advances the pattern instead, one MIDI clock per call.

Any other tempo value resumes the internal sample clock, including
`krypton_set_tempo(ctx, 0, n)` with `n > 0`. The internal clock is an exact
whole-plus-fraction sixteenth-note period, so a fractional tempo does not drift
across the bar. See [api](api.md#timing) for the internal tempo and swing
controls.

Switching clocks while the transport runs hands the current step over
unchanged: the step in play restarts its full length on the grid of the new
clock. Entering the external clock mid-step, the first arriving clock does not
cut the step in play; it counts its six (or 8/8/4/4) clocks before advancing.
The mirror image holds on the way back: leaving the external clock mid-step,
the first samples do not cut the step in play; it runs its full length at the
new tempo. Re-asserting the sentinel while it is already selected changes
nothing, so a host may re-send it without disturbing the timing.

### Feeding clocks

Call `krypton_clock_tick()` once per MIDI clock (`0xF8`) at the sample boundary
where the clock arrives, between `krypton_process()` calls. The first clock
after a start fires the first step; the clock that completes the step in play
advances the playhead and fires the next step. Clocks are ignored while the
external clock is not selected, while the transport is stopped, or while no
pattern is active.

The library is not thread-safe. Feed clocks where the setters run, never while
`krypton_process()` is executing on another thread. If the host receives MIDI
on a different thread from the audio callback, it should hand the clock events
to the audio thread and apply them at their sample offsets.

### Why 24 PPQN cannot drift

The clock is fixed at 24 clocks per quarter note. A straight sixteenth is
`24 / 4 = 6` clocks. The swing used under the external clock is locked to the
classic 2:1 triplet, so the four steps of a beat last:

```
straight:   6, 6, 6, 6   (24 clocks)
2:1 swing:  8, 8, 4, 4   (24 clocks)
```

Both schedules are exact integers that sum to 24 per quarter, so the step grid
is counted in whole clocks and cannot drift against the incoming clock. This is
the same guarantee the internal sample clock gets from its whole-plus-fraction
remainder, but here the fraction is zero at 24 PPQN.

### Sample accuracy

The external clock mirrors the sibling library's proven pattern: the sequencer
is evaluated at the sample boundary before that sample is rendered. A host that
splits its render at clock events, or calls `krypton_clock_tick()` from the audio
callback at the clock's frame offset, gets sample-accurate step triggers. If
clocks are only observed at buffer boundaries, the step is applied at the next
boundary; that is latency/jitter from the host, not drift from the library.

### Transport

`krypton_clock_tick()` does not start or stop the sequencer. Map the MIDI
transport messages yourself:

- `Start` (`0xFA`) and `Continue` (`0xFB`) typically call `krypton_start()`,
  which begins the selected pattern at its first step. The library has no
  separate "resume from a song position" entry point.
- `Stop` (`0xFC`) calls `krypton_stop()`; sounding voices decay normally.
- Song Position Pointer and beat-position alignment are host concerns: select
  the rhythm and start it so that the first clock lands on the intended bar.

## Swing under the external clock

The Swing Beat switch still works, the amount knob is ignored, and the amount is
locked to the 2:1 triplet.

- `KRYPTON_SWING_ONLY` applies the fixed 2:1 only to the Swing group and to any
  group selected while the Swing button is held.
- `KRYPTON_SWING_ALL_RHYTHMS` applies it to every pattern.
- `krypton_set_swing()` has no effect while the external clock is selected; the
  amount is not read.

Because the knob is ignored, `SWING_ALL_RHYTHMS` always swings under the
external clock. A straight synced performance is obtained with `SWING_ONLY`
and a non-Swing group. The variable taper described in [swing](swing.md) is the
behaviour of the internal sample clock only.

## MIDI notes and triggers

```c
void krypton_trigger(krypton_context ctx, krypton_instr instr, uint8_t velocity);
```

The library itself imposes no MIDI note map: the host maps incoming note numbers
to `KRYPTON_INSTR_*` values and calls `krypton_trigger()`. That keeps the library
independent of any MIDI convention and lets a host use its own layout.

### MIDI IN note map

The project's recommended MIDI IN map is General MIDI-compatible and is meant
for the GM percussion channel (channel 10). It is a host-side convention; the
library never sees note numbers.

| Note | GM percussion name | `krypton_instr` |
|---:|---|---|
| 36 | Bass Drum 1 | `KRYPTON_INSTR_BASS_DRUM` |
| 37 | Side Stick | `KRYPTON_INSTR_RIMSHOT` |
| 38 | Acoustic Snare | `KRYPTON_INSTR_SNARE` |
| 41 | Low Floor Tom | `KRYPTON_INSTR_BASS_TOM` |
| 42 | Closed Hi-Hat | `KRYPTON_INSTR_CLOSED_HAT` |
| 45 | Low Tom | `KRYPTON_INSTR_TOM_TOM` |
| 46 | Open Hi-Hat | `KRYPTON_INSTR_OPEN_HAT` |
| 49 | Crash Cymbal 1 | `KRYPTON_INSTR_CYMBAL` |
| 56 | Cowbell | `KRYPTON_INSTR_COWBELL` |
| 63 | Open High Conga | `KRYPTON_INSTR_HIGH_CONGA` |
| 64 | Low Conga | `KRYPTON_INSTR_LOW_CONGA` |
| 75 | Claves | `KRYPTON_INSTR_CLAVES` |

Only note-on triggers a voice. The KR-55 voices are one-shots, so note-off is
ignored: a hit decays on its own. Velocity is accepted and discarded. The KR-55
has no velocity control, and its voices key off the leading edge of a trigger,
so any value triggers identically. `velocity = 0` is reserved for gated voices
if any are added later and currently triggers like any other value.

The map is a project choice, not a hardware feature: the original KR-55 has no
MIDI. Notes outside the table are ignored; a host is free to remap any of them.

Host triggers obey the same voice-sharing rules as the pattern sequencer:

- The two Bridged-T channels each carry one conga or one tom, and the select
  line puts both in conga or tom mode. A bass tom releases a low conga and vice
  versa; the high conga and tom tom do the same; an instrument in one mode
  releases both instruments of the other mode. Low conga + high conga and bass
  tom + tom tom remain legal.
- The hats each have their own VCA off the shared Ring1 source, so hats fired
  together ring as one accent. A later closed hat releases a ringing open hat;
  an open hat never interrupts a closed hat's decay. In a build compiled with
  `KRYPTON_OPEN_HAT_PRIORITY` a same-frame pair plays the open hat only (see
  [api](api.md#single-voice-trigger)).

The trigger can be used for manual drums and to layer a host's own events over
the running sequencer. See [api](api.md#single-voice-trigger) for the trigger
reference and [instruments](instruments.md) for the voice definitions.

## Host sketch

```c
/* Setup. */
krypton_select_rhythm(ctx, KRYPTON_RHYTHM_RUMBA);
krypton_start(ctx);
krypton_set_tempo(ctx, 0, 0);        /* enter the external MIDI clock */

/* Audio callback: render up to each clock, then apply it at its boundary. */
for (;;) {
    size_t frames = frames_until_next_midi_event();
    krypton_process(ctx, out, frames);

    for (;;) {
        int event = next_midi_event();
        if (event == MIDI_NONE) break;
        if (event == MIDI_CLOCK) {
            krypton_clock_tick(ctx);
        } else if (event == MIDI_NOTE_ON) {
            krypton_trigger(ctx, note_to_instr(note), velocity);
        } else if (event == MIDI_START) {
            krypton_start(ctx);
        } else if (event == MIDI_STOP) {
            krypton_stop(ctx);
        }
    }
}

/* Back to the internal clock: any real tempo value. */
krypton_set_tempo(ctx, 120, 0);
```

## Implementation map

- `include/krypton.h`: `krypton_set_tempo()`, `krypton_clock_tick()`,
  `krypton_trigger()` and the `KRYPTON_INSTR_*` values.
- `src/kr55_pattern.c`: `kr55_pattern_set_tempo()` selects the external clock,
  `kr55_pattern_clock_tick()` counts clocks and fires steps, and
  `swing_is_active_external()` / `clock_step_ticks()` produce the fixed 2:1
  schedule.
- `src/kr55.c`: `krypton_process()` leaves the playhead alone in external mode;
  `krypton_trigger()` and `krypton_clock_tick()` are the public entry points.
- `test/main.c`: `--sync` checks the sentinel, the frozen playhead, straight
  6-clock stepping, the 8/8/4/4 triplet, the `SWING_ONLY` scope, and the
  mid-run clock-source switches.
- The MIDI IN note map above is documentation only; there is no note-number
  table in the library, so a host applies it before calling `krypton_trigger()`.
