# libkrypton

An integer-only, 32-bit fixed-point C99 library that reconstructs the
KR-55 drum machine with twelve analogue percussion voices, the six panel
volume groups, and the 16-group rhythm engine with three A/B/C variations per
group plus per-group intro and fill-in figures and the panel's combination
rules.

Every voice is scaled by a per-instrument gain and pan — the pan law is
linear and centre is the default, so a centred mix puts half of each voice in
each channel — under one master volume, rendered into a caller-supplied
interleaved stereo buffer. There is no floating point in the audio path, the
coefficient setup or the public API, and no target-specific I/O: the caller
pulls blocks with `krypton_process()` and feeds whatever sink it has.

The model is documented in the shipped sources and `docs/`: the voice
circuits in `docs/instruments.md`, the decoded rhythm ROM in `docs/rhythms.md`,
the measured tolerances in `docs/validation.md`, and the public surface in
`docs/api.md`.

## Naming

| Thing | Name |
|---|---|
| Archive | `libkrypton.a`, link with `-lkrypton` |
| Public header | `include/krypton.h` |
| Public API | `krypton_` functions, `KRYPTON_` enums (`krypton_process()`, `KRYPTON_INSTR_BASS_DRUM`) |
| Internal implementation | `src/kr55_*` sources using `kr55_` symbols (`kr55_env2`, `kr55_pattern_select`) |

The `krypton_` / `kr55_` split is deliberate: a host that includes only
`krypton.h` never sees an internal name, and the `kr55_` symbols coexist with
other fixed-point DSP libraries in one link.

## Building

```sh
make            # builds libkrypton.a
make check      # builds the krypton_test harness and runs every check
make example    # builds play_rhythm, the example block-rendering host
```

Requires a C99 compiler. The build asks the compiler to prove the no-float
constraint where the warnings exist (`-Wfloat-conversion
-Wdouble-promotion` with `-Werror`). The archive and the test harness are
built at the repository root; intermediates land in `build/`.

A soft-knee limiter is compiled into the output stage by default so
master-boosted peaks are rounded before the Q15 rail instead of clipped. The
feature is included when `KRYPTON_OUTPUT_LIMITER` is defined; the Makefile
defines it by default. Remove that definition from the Makefile to build the
plain hard clamp. The one guard bit is present either way.

A stereo send reverb is also compiled in by default. It is included when
`KRYPTON_FX_REVERB` is defined; the Makefile defines it by default. Remove that
definition from the Makefile to build the plain dry library — the reverb
control API stays available, but the effect never renders. The sends default
to zero, so the factory mix is unchanged until a host raises one.

`krypton_test` modes include `--api` (every public entry point, the MIDI note
map, range clamping, reset-to-default and the pattern view), `--instruments`
(every voice rendered and measured), `--rhythms` (all 48 main patterns plus
intros/fill-ins decoded step-for-step), `--panel` (the combination rules,
beat priority and the two-lamp state machine) and `--reverb` (the send bus and
its controls). See `docs/validation.md` for what the numbers mean.

## Quick start

```c
#include <krypton.h>

void play_two_bars(int16_t *out, size_t frames)
{
    krypton_context ctx = krypton_create_context(44100u);

    krypton_select_rhythm(ctx, KRYPTON_GROUP_4_MAMBO_RUMBA_BEGUINE,
                          KRYPTON_VARIATION_B);
    krypton_set_tempo(ctx, 120u, 0u);
    krypton_start(ctx);
    while (frames) {
        size_t block = frames < 256u ? frames : 256u;

        krypton_process(ctx, out, block);
        out += block * 2u;
        frames -= block;
    }
    krypton_stop(ctx);
    krypton_destroy_context(ctx);
}
```

`examples/play_rhythm.c` is a complete host in this shape: select a rhythm,
render through an audio-callback style function, write a WAV.

## Layout

```
include/krypton.h      public API
src/                   the library: context, buses, DSP, engines, voices,
                       pattern sequencer, mixer, tables
examples/play_rhythm.c example host (includes only the public header)
test/                  krypton_test harness
tools/                 sine-table generator, pattern validation tooling
docs/                  api.md, instruments.md, rhythms.md, validation.md,
                       references.md
```
