/*
 * play_rhythm.c - example host for the Korg KR-55 library.
 *
 * Renders a rhythm the way a real-time host would: an audio callback pulls
 * fixed-size blocks from krypton_process() between hardware interrupts, on
 * top of a context that was set up once at startup. The rendered audio is
 * written as a 16-bit stereo WAV file.
 *
 * This file includes only the public header. Everything it uses is the
 * krypton_ API of include/krypton.h.
 *
 * Usage:
 *   play_rhythm [group 1-16] [a|b|c] [bpm] [seconds] [out.wav]
 *
 * Defaults: group 4 (Mambo/Rumba/Beguine), variation b, 120 BPM, 2 s,
 * play_rhythm.wav.
 */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "krypton.h"

#define EXAMPLE_SAMPLE_RATE KRYPTON_DEFAULT_SAMPLE_RATE

/* One callback block. krypton_process() accepts any length, so this is a
 * host choice; a typical real-time callback pulls 64..512 frames. */
#define EXAMPLE_BLOCK_FRAMES 256u

/* The block-rendering entry an audio thread would call. It runs off the main
 * flow of the host, so the context must be fully set up before the first
 * call, and the setters must not run while it is running. The library
 * allocates nothing inside the call. */
static void audio_callback(krypton_context ctx, int16_t *out, size_t frames)
{
    krypton_process(ctx, out, frames);
}

static const char *variation_name(krypton_variation variation)
{
    switch (variation) {
    case KRYPTON_VARIATION_A:
        return "A";
    case KRYPTON_VARIATION_B:
        return "B";
    case KRYPTON_VARIATION_C:
        return "C";
    default:
        return "none";
    }
}

static void print_pattern(const struct krypton_pattern_view *view)
{
    static const char *const voice_names[KRYPTON_INSTR_COUNT] = {
        "bass drum", "snare", "cymbal", "closed hat", "open hat", "low conga",
        "high conga", "bass tom", "tom tom", "rimshot", "claves", "cowbell"
    };
    unsigned int s;
    unsigned int v;

    printf("group %u, variation %s\n", (unsigned int)view->group + 1u,
           variation_name(view->variation));
    printf("pattern: %u steps, %u beats/measure, intro %s, fill-in %s\n",
           view->step_count, view->beats_per_measure,
           view->intro_available ? "yes" : "no",
           view->fill_available ? "yes" : "no");
    if (view->step_count == 0u) {
        printf("the selected pattern is not stored in the ROM\n");
        return;
    }

    for (v = 0u; v < (unsigned int)KRYPTON_INSTR_COUNT; v++) {
        printf("%-10s ", voice_names[v]);
        for (s = 0u; s < view->step_count; s++) {
            putchar((view->step_voices[s] & (1u << v)) != 0u ? 'O' : '-');
        }
        putchar('\n');
    }
}

static int write_wav(const char *path, const int16_t *interleaved,
                     size_t frames)
{
    const uint32_t byte_rate = EXAMPLE_SAMPLE_RATE * 4u;
    const uint32_t data_bytes = (uint32_t)(frames * 4u);
    const uint8_t header[44] = {
        'R', 'I', 'F', 'F',
        (uint8_t)(36u + data_bytes), (uint8_t)((36u + data_bytes) >> 8),
        (uint8_t)((36u + data_bytes) >> 16), (uint8_t)((36u + data_bytes) >> 24),
        'W', 'A', 'V', 'E', 'f', 'm', 't', ' ',
        16u, 0u, 0u, 0u, 1u, 0u, 2u, 0u,
        (uint8_t)EXAMPLE_SAMPLE_RATE, (uint8_t)(EXAMPLE_SAMPLE_RATE >> 8),
        (uint8_t)(EXAMPLE_SAMPLE_RATE >> 16), (uint8_t)(EXAMPLE_SAMPLE_RATE >> 24),
        (uint8_t)byte_rate, (uint8_t)(byte_rate >> 8),
        (uint8_t)(byte_rate >> 16), (uint8_t)(byte_rate >> 24),
        4u, 0u, 16u, 0u, 'd', 'a', 't', 'a',
        (uint8_t)data_bytes, (uint8_t)(data_bytes >> 8),
        (uint8_t)(data_bytes >> 16), (uint8_t)(data_bytes >> 24)
    };
    FILE *file = fopen(path, "wb");

    if (file == 0) {
        fprintf(stderr, "play_rhythm: cannot open %s for writing\n", path);
        return -1;
    }
    if ((fwrite(header, 1u, sizeof(header), file) != sizeof(header)) ||
        (fwrite(interleaved, sizeof(int16_t), frames * 2u, file) !=
         frames * 2u)) {
        fprintf(stderr, "play_rhythm: writing %s failed\n", path);
        fclose(file);
        return -1;
    }
    fclose(file);
    printf("wrote %s (%u frames)\n", path, (unsigned int)frames);
    return 0;
}

int main(int argc, char **argv)
{
    struct krypton_pattern_view view;
    krypton_context ctx;
    int16_t *block;
    int16_t *audio;
    size_t total_frames;
    size_t rendered = 0u;
    size_t frames;
    unsigned int group_arg = (unsigned int)KRYPTON_GROUP_4_MAMBO_RUMBA_BEGUINE;
    unsigned int variation_arg = (unsigned int)KRYPTON_VARIATION_B;
    uint32_t rhythm;
    unsigned int bpm = 120u;
    unsigned int milliseconds = 2000u;
    const char *path = "play_rhythm.wav";
    int status;

    /* The library is integer-only; the host may use whatever it likes. */
    if (argc > 1) {
        unsigned int button = (unsigned int)atoi(argv[1]);

        if ((button < 1u) || (button > (unsigned int)KRYPTON_RHYTHM_GROUP_COUNT)) {
            fprintf(stderr, "play_rhythm: group must be 1..%u\n",
                    (unsigned int)KRYPTON_RHYTHM_GROUP_COUNT);
            return 1;
        }
        group_arg = button - 1u;
    }
    if (argc > 2) {
        switch (argv[2][0]) {
        case 'a':
        case 'A':
            variation_arg = (unsigned int)KRYPTON_VARIATION_A;
            break;
        case 'b':
        case 'B':
            variation_arg = (unsigned int)KRYPTON_VARIATION_B;
            break;
        case 'c':
        case 'C':
            variation_arg = (unsigned int)KRYPTON_VARIATION_C;
            break;
        default:
            fprintf(stderr, "play_rhythm: variation must be a, b or c\n");
            return 1;
        }
    }
    if (argc > 3) {
        bpm = (unsigned int)atoi(argv[3]);
        if (bpm == 0u) {
            fprintf(stderr, "play_rhythm: invalid bpm\n");
            return 1;
        }
    }
    if (argc > 4) {
        milliseconds = (unsigned int)(atof(argv[4]) * 1000.0);
    }
    if (argc > 5) {
        path = argv[5];
    }

    /* Setup: allocate once, select and start. Nothing is allocated after
     * this; the render loop below is the audio path. */
    ctx = krypton_create_context(EXAMPLE_SAMPLE_RATE);
    if (ctx == 0) {
        fprintf(stderr, "play_rhythm: cannot create the context\n");
        return 1;
    }

    if (krypton_get_pattern_view(ctx, &view) == 0) {
        fprintf(stderr, "play_rhythm: pattern view failed\n");
        krypton_destroy_context(ctx);
        return 1;
    }
    print_pattern(&view);

    /* A fixed rhythm needs no arguments at all: the named constants select
     * it directly, e.g. krypton_select_rhythm(ctx, KRYPTON_RHYTHM_MAMBO).
     * This host takes a group and a variation on the command line, so the
     * KRYPTON_RHYTHM() constructor builds the same packed value from them. */
    rhythm = KRYPTON_RHYTHM((krypton_rhythm_group)group_arg,
                            (krypton_variation)variation_arg);
    krypton_select_rhythm(ctx, rhythm);
    krypton_set_tempo(ctx, (uint16_t)bpm, 0u);
    krypton_start(ctx);

    if (krypton_get_pattern_view(ctx, &view) == 0) {
        fprintf(stderr, "play_rhythm: pattern view failed\n");
        krypton_destroy_context(ctx);
        return 1;
    }
    print_pattern(&view);

    total_frames = (size_t)EXAMPLE_SAMPLE_RATE * milliseconds / 1000u;
    audio = (int16_t *)malloc(total_frames * 2u * sizeof(int16_t));
    block = (int16_t *)malloc(EXAMPLE_BLOCK_FRAMES * 2u * sizeof(int16_t));
    if ((audio == 0) || (block == 0)) {
        fprintf(stderr, "play_rhythm: out of memory\n");
        free(audio);
        free(block);
        krypton_destroy_context(ctx);
        return 1;
    }

    /* The render loop: one call per block, exactly like an audio callback.
     * The tail block is the remainder after the last whole callback. */
    while (rendered < total_frames) {
        frames = (total_frames - rendered < EXAMPLE_BLOCK_FRAMES)
                     ? total_frames - rendered
                     : EXAMPLE_BLOCK_FRAMES;

        audio_callback(ctx, block, frames);
        memcpy(audio + rendered * 2u, block, frames * 2u * sizeof(int16_t));
        rendered += frames;
    }

    krypton_stop(ctx);
    krypton_destroy_context(ctx);
    free(block);

    status = write_wav(path, audio, rendered);
    free(audio);
    return (status == 0) ? 0 : 1;
}
