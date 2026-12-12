# API reference

`libkrypton` is the static library (link with `-lkrypton`); a host includes
`include/krypton.h` and touches nothing else. The header is self-contained,
needs only `<stddef.h>` and `<stdint.h>`, and is C99.

```c
#include <krypton.h>   /* or "krypton.h" with -Iinclude */
```

## Conventions

| Area | Rule |
|---|---|
| Public symbols | `krypton_` functions, `KRYPTON_` enums and macros |
| Internal symbols | `kr55_` sources and symbols, never visible through the header |
| Type names | no identifier ends in `_t`; structs are plain `struct` declarations; the context is the only `typedef`, `typedef void *krypton_context` |
| Numeric API | integers only. Gains are Q16 linear multipliers (`65536` = 1.0), pan positions are Q16 (`32768` = center), reverb sends are Q16 (`65536` = full send), tempo is whole BPM plus a Q16 fraction, swing is a Q16 amount; audio is Q31 internally and Q15 on the wire |
| Error handling | invalid arguments (null context, out-of-range enum, out-of-range value) are ignored or clamped as documented per call; nothing aborts or asserts |
| Aliasing | not thread-safe; see Threading below |

The `krypton_` / `kr55_` split means a host that includes only `krypton.h`
never sees an internal name, and both this library and its sibling can be
linked into one program without symbol collisions.

## Version

`KRYPTON_VERSION_MAJOR`, `KRYPTON_VERSION_MINOR` and `KRYPTON_VERSION_PATCH`
pack into `KRYPTON_VERSION_NUMBER` as `0x00MMmmpp`, usable in `#if`.

## Threading and allocation

- **Not thread-safe.** One context must be used by one thread at a time;
  `krypton_process()` and every setter (and trigger) must never run
  concurrently with each other. The render call is the audio path; configure
  the context before starting the stream.
- **Allocation policy:** `krypton_create_context()` makes the context
  allocation, the shared tables' allocation and, when the send reverb is
  compiled in, the reverb delay memory; `krypton_destroy_context()` releases
  them. `krypton_process()` and every setter, trigger and accessor allocate
  nothing and cannot fail by exhaustion. Release a context exactly once with
  `krypton_destroy_context()`; a context used after its release is undefined
  behavior. `krypton_destroy_context(NULL)` is a no-op.

## Context life cycle

```c
krypton_context krypton_create_context(uint32_t sample_rate);
void            krypton_destroy_context(krypton_context ctx);
void            krypton_set_sample_rate(krypton_context ctx, uint32_t sample_rate);
void            krypton_reset(krypton_context ctx);
```

`krypton_create_context()` returns a ready context or `NULL` when the
allocation fails. A `sample_rate` of 0 selects `KRYPTON_DEFAULT_SAMPLE_RATE`
(44100 Hz). A `0` to the setter also selects the default. All engines,
filters, envelopes and the step clock are rebuilt for the new rate; the
selected pattern, tempo, gain, pan and reverb-send settings survive, and a
running sequencer reschedules cleanly at the new rate.

`krypton_reset()` restores the power-on defaults (Waltz group variation A,
120 BPM, no swing, unity gains, zero reverb sends, stopped) and clears every
voice and the reverb tail, keeping the sample rate.

## Rendering

```c
void krypton_process(krypton_context ctx, int16_t *stereo_out, size_t frames);
```

Renders `frames` interleaved stereo frames into `stereo_out`. Every voice is
scaled by its per-instrument gain and split by its pan position (a linear
law: a centered voice, the default, is half in each channel), and the two
channel sums share the master volume. When the send reverb is compiled in and
an instrument sends to it, the wet return is added to the dry mix before the
master stage. The KR-55 has no velocity or accent control, so there is no
velocity input anywhere.

A null context, a null buffer or `frames == 0` renders silence (into the
buffer when one exists) rather than failing, and the buffer is cleared in
bounded chunks so the byte count cannot overflow `size_t` on 32-bit targets.
The call is bounded-time: everything inside is per-sample integer work; no
allocation, no locking.

## Single-voice trigger

```c
void krypton_trigger(krypton_context ctx, krypton_instr instr, uint8_t velocity);
```

`krypton_trigger()` fires one of the `KRYPTON_INSTR_*` voices; an
out-of-range instrument is ignored. The voice keys off the leading edge of
the trigger exactly as the pattern sequencer's step pulses do, so it can be
used both for manual drums and to layer a host's own events over the running
sequencer.

A host that receives MIDI maps its note numbers to `KRYPTON_INSTR_*` values
itself and calls `krypton_trigger()`; the library imposes no note map. The MIDI
note policy, velocity handling and voice-sharing rules are on
[midi.md](midi.md#midi-notes-and-triggers).

The trigger entry point applies the hardware's voice-sharing rules, so a host
cannot make the machine play voices it cannot. The two Bridged-T channels each
carry one conga or one tom, and one select line puts both channels in conga or
tom mode: a bass tom releases a low conga and a low conga releases a bass tom;
the high conga and tom tom do the same; and an instrument in one mode releases
both instruments of the other mode. Low conga + high conga and bass tom + tom
tom remain legal because they are the two separate channels in the same mode.
The hats each have their own VCA off the shared Ring1 source and one summed
output stage, so hats fired together ring as one accent — that is how the
hardware steps that decode both hats play, and their charts transcribe both
hits. The one cross-voice path on the board is the open hat's flip-flop: a
later closed hit releases a ringing open hat through its short fade, while an
open hit never interrupts a closed hat's own decay. The decoded congas and
toms never fire against each other. The gating matters for host triggers and
for tails that outlive a step or a pattern change.

Size-constrained builds may define `KRYPTON_OPEN_HAT_PRIORITY`: a hat pair
that fires in the same frame then drops the closed hat and plays the open hat
only, spending one envelope and VCA instead of two on the steps that decode
both hats. The arbitration is frame-exact and order independent — a trigger
that lands in a later frame is untouched, so a later closed hit still cuts a
ringing open tail, and a ringing closed hat's decay is never interrupted.
The default build keeps the hardware's both-hats accent.

**Velocity** is accepted and discarded on the trigger entry point. Any value
triggers identically; `velocity = 0` is reserved for the gated voices if any
are added later. This is deliberate: the KR-55's trigger line has no level
information, and the pattern ROM has no accent track.

## Rhythm selection and transport

```c
void krypton_select_rhythm(krypton_context ctx, uint32_t rhythm);
void krypton_select_rhythms(krypton_context ctx, uint32_t group_buttons,
                            krypton_variation variation);
void krypton_set_variation(krypton_context ctx, krypton_variation variation);
void krypton_start(krypton_context ctx);
void krypton_stop(krypton_context ctx);
void krypton_intro_fill(krypton_context ctx);
unsigned int krypton_intro_fill_lamps(const krypton_context ctx);
int krypton_running(const krypton_context ctx);
```

`krypton_select_rhythm()` takes one packed rhythm value: a
`KRYPTON_RHYTHM_*` named pattern, or a `KRYPTON_RHYTHM(group, variation)`
value for an arbitrary group and variation. The parameter is a plain
`uint32_t`, so the constructor and the OR-ed `KRYPTON_APPLY_NEXT_CYCLE` flag
both compile in C and C++. The variation part is the same A/B/C
button bitmask used by the other selection calls: A is bit 0 (value 1), B bit
1 (value 2) and C bit 2 (value 4), and `KRYPTON_VARIATION_NONE` is zero. A
packed value with an out-of-range group or variation, or with unknown bits
set, is ignored instead of being resolved to another pattern. While
the sequencer is running the new pattern takes over at the current playhead
position, so changing rhythms does not restart the beat; while it is stopped
the new pattern starts at its first step. If an intro or fill-in is playing,
its latch stays set and the new group's corresponding figure replaces it at
the same step. A switch into a shorter meter after its reset step has passed
misses that exact-state reset, so the playhead runs to the 32-step block
boundary before wrapping into the new meter.

`KRYPTON_RHYTHM_*` constants name every front-panel pattern, so the musical
name alone selects it:

```c
krypton_select_rhythm(ctx, KRYPTON_RHYTHM_MAMBO);   /* group 4, variation A */
krypton_select_rhythm(ctx, KRYPTON_RHYTHM_RUMBA);   /* group 4, variation B */
```

They are compile-time enum constants and add no code or data to the library.
The names follow the panel: `WALTZ`, `JAZZ_WALTZ`, `ROCK_WALTZ`, `BALLAD_1..3`,
`FIVE_FOUR_1..3`, `MAMBO`, `RUMBA`, `BEGUINE`, `POPS_1..3`, `ROCK_4..6`,
`ROCK_10..12`, `DISCO_4..6`, `FOX_TROT`, `SHUFFLE`, `MARCH`, `SWING_1..3`,
`BOSSANOVA_1..3`, `CHA_CHA`, `SAMBA`, `AFRO`, `ENKA`, `TANGO`, `HABANERA`,
`ROCK_1..3`, `ROCK_7..9`, `DISCO_1..3`. For an arbitrary pair, or the unlatched
intro/fill-in loop, build the value with the `KRYPTON_RHYTHM(group,
variation)` constructor; the packed layout is private:

```c
krypton_select_rhythm(
    ctx, KRYPTON_RHYTHM(KRYPTON_GROUP_12_CHA_CHA_SAMBA_AFRO,
                        KRYPTON_VARIATION_NONE));
```

Because the selection is a single integer, `KRYPTON_APPLY_NEXT_CYCLE` can be
OR-ed directly into it for a deferred change.

The owner's manual does not describe simultaneous A/B/C presses, but Electric
Druid's analysis shows the three switches are a mechanical break-before-make
+5V priority chain wired right-to-left C → B → A. The furthest-right button
therefore wins and cuts power to the others: any combination containing C
resolves to C, `A|B` resolves to B, and A alone stays A. The library resolves a
multi-button mask with the same priority. A mask with bits outside A/B/C is
ignored. While an intro or fill-in plays, the hardware forces the A9/A10 lines
to `00` regardless of the held buttons; the library likewise plays the group's
intro/fill figures for that interval.

`krypton_select_rhythms()` reproduces holding several group buttons at once:
bit n of `group_buttons` is group n (`bit 0` = `KRYPTON_GROUP_1_WALTZ`). The
sixteen switches are one series break-before-make +5V chain [Electric Druid],
so the highest set bit wins the ROM address (upper row ahead of the lower,
rightmost ahead of the rest). `5/4`
and `WALTZ` have direct counter-reset contacts and shorten the cycle even
when a higher button wins; `BALLAD` has no separate contact and only forces
24 steps when it is itself the winner, so `BALLAD` + a higher button stays in
4/4. The `a`/`b`/`c` and `SWING` diodes are wired-OR, so every held button
contributes its voice routing and swing even when it loses the ROM address.
A running sequencer keeps its playhead; a stopped one starts the selection at
its first step. During an intro or fill-in a running change swaps to the new
group's corresponding figure in place; a shorter meter whose reset step was
already passed runs on to the natural 32-step block boundary. A zero mask is
not an error: the group pull-downs then hold
A5-A8 low, so the selection falls back to Waltz in 3/4 with every `a`/`b`/`c`
line low and no auto-swing.

`KRYPTON_VARIATION_NONE` models the state in which no A/B/C button is latched.
A10-A9 then stay at `00`, so the selected group's intro and fill-in figures
become the running pattern and alternate measure by measure. The cycle
is 32 steps (16 intro + 16 fill-in) in 4/4, 24 steps (12 + 12) in 3/4 or 6/8,
and the shared 20-step curve in 5/4. With a zero group mask as well, this is
the Waltz intro/fill-in loop. `krypton_set_variation()` accepts the same value
and switches to the unlatched loop in place.

Or-ing `KRYPTON_APPLY_NEXT_CYCLE` (bit 16, above the sixteen group bits) into
`group_buttons` or into `variation` defers the change, mirroring the sibling
Mini Pops library's `POPS_APPLY_NEXT_CYCLE`. The flag works with all three
entry points.
While the sequencer is running the current cycle
finishes on the old selection and the new one takes over when the last step
wraps to the first, starting the new pattern at its first step. If an intro or
fill-in is already playing, the new selection takes over when that figure ends
rather than after another main-pattern cycle. A later deferred call replaces
an earlier one, and an immediate selection cancels a queued one; a deferred
call whose selection already runs clears the pending change instead. A
takeover on a main-pattern wrap also clears an armed intro/fill-in request — a
fill due on that boundary is dropped, so press the button again once the new
pattern is running. While stopped the change applies at once, with or
without the flag. To defer a single-group selection, pass that group's bit
together with `KRYPTON_APPLY_NEXT_CYCLE` to `krypton_select_rhythms()`, or OR
`KRYPTON_APPLY_NEXT_CYCLE` into the value passed to
`krypton_select_rhythm()`.

`krypton_set_variation()` changes the A/B/C variation without restarting the
playhead, like the hardware's A9/A10 address lines; the new variation takes
over at the current step. While an intro or fill-in plays, the unlatched
state is forced for that figure and the new variation takes over when the main
pattern resumes. Or-ing `KRYPTON_APPLY_NEXT_CYCLE` defers a standalone
variation change to the next cycle while running, and a stopped sequencer
applies it at once. While a deferred selection is pending, the variation
change is folded
into that pending selection instead: it is not applied to the running pattern
now, and the new variation takes over together with the deferred selection at
the cycle wrap.

- `krypton_start()` begins the selected pattern at its first step.
  Starting again while running restarts from the first step.
- `krypton_stop()` halts the clock; voices already sounding decay normally,
  as on the hardware.
- `krypton_running()` is non-zero while the clock runs.

`krypton_intro_fill()` is the panel's Intro/Fill-in button. Stopped, it plays
the group's intro and continues into the main pattern (groups without a
transcribed intro simply start the main pattern, and one without either does
nothing). Running the main pattern, it requests the fill-in for the next
measure. A full fill-in is the closing bar of the phrase, so the basic rhythm
always restarts at its first step afterwards; a fill requested during the
second measure therefore starts on the next cycle's first measure and still
returns to step one. During the final quarter of the cycle (the last two beats
of the second measure in 4/4 and the last six steps in 3/4 or 6/8) the request
instead plays the tail of the intro — the short fill — and the main
pattern resumes on the following bar line. A press is ignored while an intro
or fill is already playing. With `KRYPTON_VARIATION_NONE` selected, a stopped
press loops the intro alone instead of continuing into the fill-in, because
the intro latch keeps resetting the counter; Start/Stop instead alternates the
unlatched intro and fill-in loop. In 5/4 the two buttons give the same one-bar
loop.

`krypton_intro_fill_lamps()` returns the two control lamps as
`KRYPTON_LAMP_INTRO` (left) and `KRYPTON_LAMP_FILL_IN` (right) bits. Stopped,
the intro lamp is lit when the group has an intro; running, the fill-in lamp
is lit until the short-fill window opens, when the intro lamp returns. The
5/4 group keeps the intro lamp lit because its intro and fill-in are the same
stored curve. The lamps are pure status for a host UI; the sequencer keys off
its own state.

## Timing

```c
void krypton_set_tempo(krypton_context ctx, uint16_t bpm, uint16_t frac_q16);
void krypton_clock_tick(krypton_context ctx);
void krypton_set_swing(krypton_context ctx, int32_t swing_q16);
void krypton_set_swing_mode(krypton_context ctx, krypton_swing_mode mode);
```

Tempo is a whole BPM value plus a Q16 fraction of one BPM
(`frac_q16 = 0.25 BPM` is 16384). The panel range 38..380 BPM is a hard
clamp. The step clock is an exact whole-plus-fraction sample period, so
fractional tempos do not drift. The tempo sets one step clock for every
rhythm group; the meter changes the measure length, not the clock.

`krypton_set_tempo(ctx, 0, 0)` enters the external MIDI clock and
`krypton_clock_tick()` feeds it one clock at a time; any other tempo value
resumes the internal sample clock. The external clock, its 24-PPQN schedule,
the fixed 2:1 swing used under it and the sample-accuracy contract are covered
on [midi.md](midi.md#external-midi-clock).

Swing is a Q16 amount from 0 (straight sixteenths) to 65536, the maximum
feel: a 71:29 long-short pair of eighth notes (about 2.45:1), with the
off-beat eighth delayed by about 0.42 of a straight eighth note. The control
models the panel's reverse-log taper as a 17-point piecewise-linear
approximation, so half travel reaches the classic 2:1 triplet. The pair keeps
its straight length, so the bar clock does not drift. Values are clamped into
0..1. The switch position (`KRYPTON_SWING_ONLY`, `KRYPTON_SWING_ALL_RHYTHMS`)
decides which patterns the amount applies to; a Swing-button combination
always applies it for that selection. The full timing model, ROM evidence and
remaining calibration questions are on [swing.md](swing.md).

## Mixer

```c
void krypton_set_master_volume(krypton_context ctx, int32_t volume_q16);
void krypton_set_group_volume(krypton_context ctx, krypton_volume_group group,
                              int32_t volume_q16);
void krypton_set_group_pan(krypton_context ctx, krypton_volume_group group,
                           int32_t pan_q16);
void krypton_set_instr_gain(krypton_context ctx, krypton_instr instr,
                            int32_t gain_q16);
void krypton_set_instr_pan(krypton_context ctx, krypton_instr instr,
                           int32_t pan_q16);
void krypton_set_instr_reverb_send(krypton_context ctx, krypton_instr instr,
                                   int32_t send_q16);
int32_t krypton_get_instr_reverb_send(const krypton_context ctx,
                                      krypton_instr instr);
void krypton_set_group_reverb_send(krypton_context ctx,
                                   krypton_volume_group group,
                                   int32_t send_q16);
```

The master scales the whole mix. The six `KRYPTON_VOLUME_GROUP_*` faders
mirror the panel — bass drum; snare; cymbal; hi-hat; tom-tom/conga;
rimshot/cowbell/claves — and write every instrument their group carries, so a
group fader and `krypton_set_instr_gain()` drive the same stored level.
Instrument and group gains run 0..1 (0..65536 in Q16) with 1.0 as the default
and an invalid group or instrument ignored. They are attenuators, like the
hardware faders, so zero is exact silence and they cannot boost. The master
is the only gain that can exceed unity, up to 2.0, so a host can recover the
guard-bit attenuation or add headroom; see the master volume section below.

Instrument pan is a position 0..1 (0..65536), where 0 is hard left, 65536 is
hard right and 32768 — the default for every instrument — is center. The pan
law is linear, so a centered voice is half in each channel. The pan takes
effect at once, also on a voice that is already sounding; values outside the
range are clamped.

`krypton_set_group_pan()` is the pan counterpart of the group fader: it writes
the pan of every instrument its group carries, so it and
`krypton_set_instr_pan()` drive the same stored positions. This is a host
convenience — the panel faders set level only — but it keeps a whole group
together when the host needs to place it in the stereo field.

**Panel value vs DSP gain.** The panel controls are represented as plain Q16
linear multipliers on the instrument and master buses, exactly as if a
potentiometer fed a VCA. The per-instrument gains and pans are the same kind
of value, a host convenience the panel itself has no room for; the group
faders forward to the gains, so there is exactly one stored level per voice.
The per-voice synthesis levels (the resistor-weighted per-voice trims of the
hardware's summing network, the shaper drives and the like) are internal DSP
constants tuned against the reference renders; they are not public and cannot
be set. The output conversion reserves one guard bit: the channel sums
are scaled down by two, which places the measured ~2.6× peak of every legal
simultaneous voice above the Q15 rail. A soft-knee limiter starts at 0.80 of
the rail
and joins the rail with zero slope, so the densest mixes and master-boosted
peaks are rounded instead
of clipped; a final Q15 clamp still prevents wrap. Define
`KRYPTON_OUTPUT_LIMITER` to include the limiter; the Makefile does so by
default. Remove that definition to restore the plain hard clamp.

### Send reverb

Build with `KRYPTON_FX_REVERB` to compile the optional stereo reverb. The
Makefile defines it by default; remove that definition to build the plain dry
library. It is a send effect: every instrument has its own send level, and the
wet return is added to the dry mix.

`send_q16` is 0..65536: 0 sends nothing, 1.0 sends the instrument's post-gain,
post-pan signal to the bus at full level. Each instrument may use a different
send level. A null context or an out-of-range instrument is ignored; the getter
returns 0 in those cases. `krypton_set_group_reverb_send()` writes every
instrument its group carries, symmetric with the group volume and pan controls.

The reverb's room size, level, damping and width are fixed at build time, so
the send level is the only per-instrument reverb control. The defaults give a
comb scale of about 1.20x, a 50% wet return, 10% damping and 70% width.
Override them with the build macros `KR55_FX_ROOM_SIZE_Q16`,
`KR55_FX_LEVEL_Q16`, `KR55_FX_DAMPING_Q16` and `KR55_FX_WIDTH_Q16` (Q16 values,
65536 = 1.0).

The send levels default to 0, so enabling the reverb does not change the
factory mix until a send is raised. The bus is bypassed completely when no
instrument sends to it; the delay memory is allocated once with the context.
Without the build macro the reverb never renders, but the send values are
stored.

## Pattern view

```c
#define KRYPTON_PATTERN_MAX_STEPS 32

typedef enum {
    KRYPTON_PLAY_MAIN = 0,
    KRYPTON_PLAY_INTRO,
    KRYPTON_PLAY_FILL,
    KRYPTON_PLAY_PHASE_COUNT = 3
} krypton_play_phase;

struct krypton_pattern_view {
    krypton_rhythm_group group;
    krypton_variation variation;
    unsigned int step_count;         /* 0, 20, 24 or 32 sixteenth steps */
    unsigned int beats_per_measure;  /* 3, 4 or 5 */
    unsigned int intro_available;
    unsigned int fill_available;
    unsigned int running;            /* non-zero while the clock runs */
    krypton_play_phase phase;        /* MAIN, INTRO or FILL */
    unsigned int step;               /* current step in the playing figure */
    unsigned int step_length;        /* steps in the playing figure */
    unsigned int lamps;              /* KRYPTON_LAMP_* bitmask */
    uint32_t step_voices[KRYPTON_PATTERN_MAX_STEPS];
};

int krypton_get_pattern_view(const krypton_context ctx,
                             struct krypton_pattern_view *view);
```

A read-only snapshot of the selected pattern for host UIs. `variation` is the
resolved variation bit (`KRYPTON_VARIATION_A`, `B`, `C` or `NONE`), never a
multi-button mask. `step_count` is the effective length after the beat
buttons trimmed it (two 4/4 bars, a 3/4 or a 5/4 measure); `beats_per_measure`
is 3, 4 or 5 on the fixed sixteenth-note grid (four steps per beat). `intro_available`/`fill_available`
report what `krypton_intro_fill()` can play for this selection; for the 5/4
group both are set because its fill-in is its intro curve.

`group_buttons` and `variation_buttons` mirror the pressed panel buttons as
the host last asserted them, not the resolved winners. `group_buttons` is the
held rhythm-button mask (bit n = group n, several bits possible) and
`variation_buttons` is the held A/B/C button bitmask (`A|B` stays `A|B`) or
`KRYPTON_VARIATION_NONE` when nothing is latched. A deferred selection
reports its buttons at once, while `group` and `variation` above keep the
running pattern until it takes over at the cycle wrap. The power-on default
reports the Waltz button and variation A; an invalid argument leaves both
button fields as they were.

`step_voices[s]` is the complete decoded grid: for step s, one bit per voice
the step fires, `bit v = (1u << v)` with `v` a `KRYPTON_INSTR_*` value.
Steps at or beyond `step_count` are zero, and a group/variation without a
stored pattern reports `step_count == 0` with a zeroed grid instead of an
error. With `KRYPTON_VARIATION_NONE` the grid shows the unlatched loop: the
intro
over the first measure and the fill-in over the second (the shared curve
throughout 5/4). The call returns 1 when `view` was filled and 0 when `ctx` or `view`
is null (a null context also leaves `view` untouched). The snapshot is not
atomic against a running sequencer; hosts wanting a stable view can read it
while stopped or after `krypton_stop()`.

The same snapshot carries the playhead, so a host can paint the grid and mark
the playing step with one call. `running` is non-zero while the clock
advances. `phase` says which figure `step` indexes: `KRYPTON_PLAY_MAIN` is the
selected cycle, so `step` indexes `step_voices[]` directly (including the
intro/fill-in loop); `KRYPTON_PLAY_INTRO` and `KRYPTON_PLAY_FILL` are a
transient intro or fill-in figure, so `step` indexes that figure instead and a
host showing the main grid should hide the marker. `step_length` is the length
of the figure in `phase`; it equals `step_count` in the main phase and the
figure's own length during an intro or fill. While stopped, `running` is zero,
`phase` is `KRYPTON_PLAY_MAIN` and `step` rests at zero until the next start.
`lamps` carries the same `KRYPTON_LAMP_*` bits as
`krypton_intro_fill_lamps()`, folded in so a UI needs only this one call.
