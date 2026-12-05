# libkrypton

An integer-only, 32-bit fixed-point C99 library that reconstructs the
KR-55 drum machine with twelve analogue percussion voices, the six panel
volume groups, and the 16-group rhythm engine with three A/B/C variations per
group plus per-group intro and fill-in figures and the panel's combination
rules. See the [demo](https://cmatsuoka.github.io/kr-79) to check what
it sounds like.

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

A soft-knee limiter is compiled into the output stage by default, remove
the `KRYPTON_OUTPUT_LIMITER` in the Makefile to disable it. A stereo reverb
effect is compiled in by default, undefine `KRYPTON_FX_REVERB` if you don't
need it.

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
