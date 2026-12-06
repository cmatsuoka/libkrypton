/*
 * kr55_voice.c - per-voice state and the fixed parameter table.
 *
 * The parameter table holds the KR-55's fixed synthesis constants: nothing in
 * the audio path is configurable at run time. The implemented voices are all
 * twelve: the bass drum, the snare, the cymbal, the two hats, the two congas,
 * the two toms, the cowbell, the rimshot and the claves.
 *
 * Envelope times reach kr55_env2_set_times() in the microseconds the shared
 * layer's coefficient helper expects. That helper maps a segment time t to
 * coef = 1 / (0.4 * (t + 100 us) * fs), so the actual time constant is about
 * 0.4 * t. The values below are the fit parameters that land the measured
 * envelopes (a single ~48 ms decay for the kick, ~26 ms body and ~32 ms
 * rattle for the snare); the pitch-sweep and attack times use the
 * literal-time-constant helper and are written as the physical times.
 *
 * Tuning against the reference one-shots (see docs/validation.md when the
 * first report lands): the kick's recorded decay is one exponential of about
 * 48-50 ms to its -70 dB point at ~367 ms, not a 20 ms + 100 ms pair; the
 * snare's rattle is a bright broadband burst (a flat plateau from ~500 Hz to
 * ~11 kHz, about half the sample's energy in 3-8 kHz) with the body tone
 * carrying a strong even partial from an asymmetric saturator. */

#include <string.h>

#include "kr55_internal.h"

#define Q30_PERCENT(percent) \
    ((int32_t)(((int64_t)(percent) * KR55_Q30_ONE) / 100))

#define Q16_PERCENT(percent) \
    ((int32_t)(((int64_t)(percent) * KR55_Q16_ONE) / 100))

struct kr55_voice_config {
    uint8_t engine;

    uint32_t f_start_hz;
    uint32_t f_end_hz;
    uint32_t pitch_us;

    uint32_t env_fast_us;
    uint32_t env_slow_us;
    int32_t env_fast_amp_q30;
    int32_t env_slow_amp_q30;
    uint32_t env_attack_us;

    int32_t body_gain_q16;

    uint32_t noise_fast_us;
    uint32_t noise_slow_us;
    int32_t noise_fast_amp_q30;
    int32_t noise_slow_amp_q30;

    uint32_t noise_hp_hz;
    uint32_t out_lp_hz;

    int32_t gate_threshold_q30;
    uint32_t gate_release_us;

    int32_t rattle_gain_q16;
    int32_t trim_q16;

    int32_t shaper_drive_q16;
    int32_t shaper_scale_q16;

    uint32_t metal_tone_hz;     /* cymbal slow low-pass / hat band-pass centre */
    uint32_t metal_tone_q88;    /* 0 selects the cymbal low-pass, else the
                                 * hat band-pass resonance */
    uint32_t metal_hp_hz;       /* cymbal ting-path high-pass, 0 for the hats */
    int32_t metal_slow_gain_q16;/* cymbal slow-path weight */
    uint32_t metal_hold_us;     /* open-hat full-gain plateau */
    uint32_t metal_body_hp_hz;  /* cymbal body-path high-pass, 0 to bypass */
    uint32_t metal_body_air_hz; /* cymbal body-path air shelf corner, 0 off */
    int32_t metal_body_air_gain_q16; /* cymbal body-path air shelf weight */
    uint32_t metal_body_hp_us;  /* cymbal attack-only body high-pass time */
    uint32_t wash_attack_us;    /* cymbal noise-wash onset ramp */
    int32_t wash_gain_q16;      /* cymbal sub-6 kHz noise-wash weight */

    int32_t sub_gain_q16;       /* body sub-oscillator mix, tom-tom only */
    int32_t sub_ratio_q16;      /* body sub-oscillator frequency ratio (Q16) */
    uint32_t pitch_bend_us;     /* quadratic pitch-glide length, 0 = one-pole */
    uint32_t start_phase;       /* body phase loaded at trigger, 28-bit */
    uint32_t overshoot_hz;      /* extra strike pitch, 0 = off */
    uint32_t overshoot_us;      /* strike pitch decay time constant */
    uint32_t upper_start_hz;    /* second body mode start, 0 = off */
    uint32_t upper_end_hz;      /* second body mode settled pitch */
    uint32_t upper_pitch_us;    /* second body mode sweep time constant */
    uint32_t upper_decay_us;    /* second body mode decay time constant */
    int32_t upper_gain_q16;     /* second body mode level after the clip */
    int32_t feed_gain_q16;      /* trigger feedthrough level, Q16 */
};

/* The bass drum: a 59 -> 54 Hz body over ~25 ms with one ~48 ms decay stage
 * (measured: single exponential, -70 dB at ~367 ms). The second stage carries
 * 10 % at the same rate so the two-stage envelope sums to the measured single
 * exponential exactly. The asymmetric saturator adds the measured second
 * harmonic; the ~1.5 ms attack lands the measured ~4.4 ms peak time. The
 * trigger pulse reaches the output through the non-inverting op-amp as a
 * short negative feedthrough shaped by the shared feed envelope; `feed_gain`
 * is that pulse's level. */
static const struct kr55_voice_config voice_config[KRYPTON_INSTR_COUNT] = {
    [KRYPTON_INSTR_BASS_DRUM] = {
        KR55_ENGINE_KICK,
        59u, 54u, 25000u,
        120000u, 120000u, Q30_PERCENT(90), Q30_PERCENT(10), 1500u,
        Q16_PERCENT(83),
        0u, 0u, 0, 0,
        0u, 0u,
        0, 0u,
        0, KR55_Q16_ONE,
        .feed_gain_q16 = Q16_PERCENT(280)
    },
    /* The snare: a 248 -> 237 Hz body (~30 ms tail) over a ~1 ms attack, plus
     * the bright rattle: white bus through a 600 Hz high-pass just above the
     * body's level, shaped by its own 2 ms / 92 ms envelope. The long rattle
     * slow stage reproduces the capture's high-frequency plateau through the
     * first ~70 ms, where a ~30 ms tail decayed several dB too fast. The end
     * gate then closes at about -8.4 dB (just before 70 ms) and releases
     * through a ~30 ms fade; that acceleration supplies the measured T20/T40
     * (76/126 ms) and the ~210 ms end. The 45 % rattle gain is the fitted
     * body/rattle balance after the output shaper. */
    [KRYPTON_INSTR_SNARE] = {
        KR55_ENGINE_SNARE,
        248u, 237u, 60000u,
        10000u, 75000u, Q30_PERCENT(35), Q30_PERCENT(65), 1000u,
        Q16_PERCENT(100),
        5000u, 230000u, Q30_PERCENT(25), Q30_PERCENT(75),
        600u, 11000u,
        (int32_t)(((int64_t)380000 * KR55_Q30_ONE) / 1000000), 76000u,
        Q16_PERCENT(45), KR55_Q16_ONE
    },
    /* The cymbal is the shared Ring1 bus through the sheet's VCA chain: a
     * fast "ting" branch into the ting VCA over a ~48 ms decay, summed with a
     * slower body branch over a ~180 ms decay. The ting coupling sits at
     * ~8.5 kHz so the attack carries the reference's >10 kHz tilt instead of
     * a 4.8 kHz mid band. The body branch keeps a 21 kHz ceiling and uses a
     * 1.5 kHz high-pass only during the attack: its crossfade weight starts
     * at unity and decays over 40 ms, so the sub-3 kHz thump is removed but
     * the sustained body/wash stays full-band. A parallel 9 kHz high-pass at
     * 30 % adds the reference's rising air-band wash above 10 kHz. The
     * sub-6 kHz wash is the shared red noise high-passed at 2.5 kHz through
     * its own 80 ms attack and short/long envelope (125/610 ms fit), added
     * after the metallic gate so it keeps the recorded noise tail after the
     * metallic VCA fades without the dense sub-2 kHz haze. The
     * ~3 kHz low-passed rectifier of Ring1 is the VCA control feedthrough: it
     * amplitude modulates the metallic path with the ring's own beat
     * content, which is what produces the strong +/-beat sidebands of the
     * recorded sample. The end gate closes the metallic tail as the recorded
     * fade does. */
    [KRYPTON_INSTR_CYMBAL] = {
        KR55_ENGINE_CYMBAL,
        0u, 0u, 0u,
        130000u, 460000u, Q30_PERCENT(90), 0, 2000u,
        0,
        125000u, 610000u, Q30_PERCENT(60), Q30_PERCENT(40),
        2500u, 3000u,
        (int32_t)(((int64_t)45000 * KR55_Q30_ONE) / 1000000), 3000000u,
        Q16_PERCENT(28), Q16_PERCENT(200),
        0, 0,
        21000u, 0u, 8500u, Q16_PERCENT(10), 0u, 1500u,
        9000u, Q16_PERCENT(30), 40000u,
        80000u, Q16_PERCENT(5)
    },
    /* The closed hat is the shared Ring1 bus through a ~10 kHz band-pass and a
     * two-speed envelope (15 ms and 45 ms with the slow stage at 50 %), the
     * circuit's initial "ting" over a softer body. The exponential's own tail
     * rings far past the sample, so the end gate closes near 73 ms and
     * releases over ~4.5 ms, giving a T20/T40 near 66/86 ms and a ~100 ms end
     * against the measured 62/94/106 ms. The gate time is a fit through the
     * same 0.4x helper. */
    [KRYPTON_INSTR_CLOSED_HAT] = {
        KR55_ENGINE_CLOSED_HAT,
        0u, 0u, 0u,
        37500u, 112500u, Q30_PERCENT(100), Q30_PERCENT(50), 500u,
        0,
        0u, 0u, 0, 0,
        0u, 0u,
        (int32_t)(((int64_t)95000 * KR55_Q30_ONE) / 1000000), 11000u,
        0, Q16_PERCENT(200),
        0, 0,
        10000u, 181u, 0u, 0, 0u
    },
    /* The open hat is one Ring1 element held open by the circuit's flip-flop.
     * The VCA stays at full gain for a ~120 ms plateau (the reference's
     * amplitude-modulated sustain), then `metal_slow` decays the tail with a
     * ~60 ms time constant; the end gate starts its release near 250 ms,
     * reproducing the measured accelerating fade. A 900 Hz high-pass ahead of
     * the 10 kHz band-pass removes the Ring1 difference products that would
     * otherwise leave a sub-800 Hz haze through the long plateau; the capture
     * has no such floor. A later closed-hat trigger cuts the tail through
     * `cut_gain_q30`. */
    [KRYPTON_INSTR_OPEN_HAT] = {
        KR55_ENGINE_OPEN_HAT,
        0u, 0u, 0u,
        150000u, 150000u, Q30_PERCENT(100), 0, 2000u,
        0,
        0u, 0u, 0, 0,
        0u, 0u,
        (int32_t)(((int64_t)114500 * KR55_Q30_ONE) / 1000000), 37500u,
        0, Q16_PERCENT(200),
        0, 0,
        10000u, 181u, 900u, 0, 120000u
    },
    /* The low conga: a 154 -> 131 Hz body over a 60 ms pitch sweep with one
     * ~45 ms decay stage (the two stages share a rate and carry 90 % / 10 %
     * so they sum to a single exponential, as the measured sample does). A
     * short 700 Hz-low-passed noise burst is the conga's attack; it also
     * carries the trigger bleed the hardware mixes into this voice. The
     * default -3 dB level is folded into the existing body and attack gains,
     * so it costs no extra per-sample work. */
    [KRYPTON_INSTR_LOW_CONGA] = {
        KR55_ENGINE_CONGA,
        154u, 131u, 60000u,
        160000u, 160000u, Q30_PERCENT(90), Q30_PERCENT(10), 2000u,
        (int32_t)(((int64_t)7071 * KR55_Q16_ONE) / 10000),
        2000u, 8000u, Q30_PERCENT(60), Q30_PERCENT(40),
        0u, 700u,
        (int32_t)(((int64_t)5000 * KR55_Q30_ONE) / 1000000), 20000u,
        (int32_t)(((int64_t)849 * KR55_Q16_ONE) / 10000), KR55_Q16_ONE
    },
    /* The high conga is calibrated to an Electric Druid high-conga capture:
     * the body sweeps 176 -> 166 Hz (172.5 -> 166.5 Hz by the harness
     * method) over a ~50 ms time constant. The one-shot's natural tail is
     * still audible at its end, so the shared end gate closes at 0.5 % with
     * a short release, bounding the voice at the captured ~281 ms (T20/T40
     * 108/231 ms). The capture also has a short, brighter attack click than
     * the low conga, so the high conga's noise attack is low-passed at
     * 5 kHz, carries 24 %, and uses a 1 ms ramp (the low conga keeps its
     * 700 Hz / 12 % / 2 ms soft thump). */
    [KRYPTON_INSTR_HIGH_CONGA] = {
        KR55_ENGINE_CONGA,
        176u, 166u, 50000u,
        128000u, 128000u, Q30_PERCENT(90), Q30_PERCENT(10), 1000u,
        Q16_PERCENT(100),
        2000u, 8000u, Q30_PERCENT(60), Q30_PERCENT(40),
        0u, 5000u,
        (int32_t)(((int64_t)5000 * KR55_Q30_ONE) / 1000000), 10000u,
        Q16_PERCENT(24), KR55_Q16_ONE
    },
    /* The bass tom is the tom-tom generator run lower: the same low-clipped
     * body, quadratic pitch bend, sub-octave and red-noise bed. The Concrete
     * low-tom capture matches the high tom's spectral shape at a ~0.65
     * frequency scale, so the body sweeps 160 -> 121 Hz with a slower decay;
     * its near-pure low tone also runs a much smaller sub-octave than the
     * tom-tom. The noise bed keeps the tom-tom's general shape (same fast/slow
     * envelope and high-/low-pass corners) but a lower gain, so it stays a
     * little quieter. The 3.5x mix-placement trim is folded into the body
     * scale and noise gain at setup, so the fitted levels stay separate and no
     * per-sample trim is needed. */
    [KRYPTON_INSTR_BASS_TOM] = {
        .engine = KR55_ENGINE_TOM,
        .f_start_hz = 160u,
        .f_end_hz = 121u,
        .pitch_us = 80000u,
        .env_fast_us = 150000u,
        .env_slow_us = 150000u,
        .env_fast_amp_q30 = Q30_PERCENT(90),
        .env_slow_amp_q30 = Q30_PERCENT(10),
        .env_attack_us = 800u,
        .body_gain_q16 = Q16_PERCENT(100),
        .noise_fast_us = 30000u,
        .noise_slow_us = 450000u,
        .noise_fast_amp_q30 = Q30_PERCENT(85),
        .noise_slow_amp_q30 = Q30_PERCENT(15),
        .noise_hp_hz = 80u,
        .out_lp_hz = 350u,
        .gate_threshold_q30 =
            (int32_t)(((int64_t)3200 * KR55_Q30_ONE) / 1000000),
        .gate_release_us = 38000u,
        .rattle_gain_q16 = Q16_PERCENT(200),
        .trim_q16 = Q16_PERCENT(350),
        .shaper_drive_q16 = Q16_PERCENT(100),
        .shaper_scale_q16 = Q16_PERCENT(3),
        .sub_gain_q16 = Q16_PERCENT(1),
        .sub_ratio_q16 = (int32_t)(((int64_t)50 * KR55_Q16_ONE) / 100),
        .pitch_bend_us = 150000u
    },
    /* The tom-tom is the same circuit and engine, calibrated to an Electric
     * Druid tom-tom capture. The capture is not a clean tone: its ~200 Hz
     * energy is a diffuse two-mode ring over a strong low bed, so the body
     * is run at a low 4 % clip scale with an 8 % sub-octave at half the
     * swept pitch (116 -> 96 Hz) to supply the missing under-100 Hz content.
     * The bed is the shared red noise through an 80 Hz high-pass and a
     * 350 Hz low-pass (fast 30 ms / slow 450 ms, 85/15 %), summed after the
     * body clip. The
     * end gate follows the louder of body and noise, so the bed sets the
     * ~726 ms audible end. The pitch still reads 221 -> 196 Hz by the harness
     * method, the reference's upper mode, with the 2.5x mix-placement trim
     * folded into the body scale and noise gain at setup. */
    [KRYPTON_INSTR_TOM_TOM] = {
        KR55_ENGINE_TOM,
        230u, 184u, 80000u,
        190000u, 190000u, Q30_PERCENT(90), Q30_PERCENT(10), 800u,
        Q16_PERCENT(100),
        30000u, 450000u, Q30_PERCENT(85), Q30_PERCENT(15),
        80u, 350u,
        (int32_t)(((int64_t)3200 * KR55_Q30_ONE) / 1000000), 38000u,
        Q16_PERCENT(350), Q16_PERCENT(250),
        Q16_PERCENT(100), Q16_PERCENT(3),
        .sub_gain_q16 = Q16_PERCENT(8),
        .sub_ratio_q16 = (int32_t)(((int64_t)50 * KR55_Q16_ONE) / 100),
        .pitch_bend_us = 105000u
    },
    /* The cowbell is the shared Ring2 bus shaped by a short two-stage
     * envelope and a release fade. The fit values below are the physical
     * stages mapped through the microsecond helper (0.4x): 50 -> ~20 ms fast,
     * 155 -> ~62 ms slow. The fast stage carries the peak and the slow stage
     * 40 % keeps the two-tone ring. The gate closes once the envelope falls
     * to 10 % of full scale, roughly 23 dB below the initial fast+slow sum,
     * which puts the fade after T20; the 85 ms release fit (~34 ms through
     * the helper) then supplies the measured T40 and the bounded tail. */
    [KRYPTON_INSTR_COWBELL] = {
        KR55_ENGINE_COWBELL,
        0u, 0u, 0u,
        50000u, 155000u, Q30_PERCENT(100), Q30_PERCENT(40), 2000u,
        0,
        0u, 0u, 0, 0,
        0u, 0u,
        Q30_PERCENT(10), 85000u,
        0, KR55_Q16_ONE
    },
    /* The rimshot is a fixed 484 Hz body clipped at full amplitude before its
     * VCA, so the measured odd harmonics stay constant while the separate
     * 3 ms output attack ramp gives the waveform its rise. The 9 ms fit
     * stages give a ~3.6 ms effective decay (12/20 ms T20/T40, ~33 ms end).
     * The 2.75x clip drive plus the 0.34 dry feed lands the measured 3rd
     * (~16 %), 5th (~5 %) and 7th (~2 %) harmonics; the 0.07 scale undoes
     * the clip table's 10x range and keeps the peak near unity. A low-level
     * Ring1 bleed with its own 5/16 ms envelope supplies the sample's
     * high-frequency metallic tail. The +3 dB placement gain is folded into
     * the body, dry and bleed scales at setup so it costs no per-sample
     * trim multiply. */
    [KRYPTON_INSTR_RIMSHOT] = {
        KR55_ENGINE_RIMSHOT,
        484u, 484u, 0u,
        9000u, 9000u, Q30_PERCENT(90), Q30_PERCENT(10), 3000u,
        Q16_PERCENT(34),
        5000u, 16000u, Q30_PERCENT(50), Q30_PERCENT(50),
        0u, 0u,
        0, 0u,
        Q16_PERCENT(4), Q16_PERCENT(141),
        Q16_PERCENT(275), Q16_PERCENT(7)
    },
    /* The claves are a fixed 2450 Hz body with a very short decay and a mild
     * 3x clip for the measured ~3-4 % third harmonic. The end gate closes at
     * -20 dB and releases over ~2 ms, which is what turns the exponential
     * into the measured 8/10 ms T20/T40 and ~17 ms end. */
    [KRYPTON_INSTR_CLAVES] = {
        KR55_ENGINE_CLAVES,
        2450u, 2450u, 0u,
        8500u, 8500u, Q30_PERCENT(90), Q30_PERCENT(10), 500u,
        Q16_PERCENT(100),
        0u, 0u, 0, 0,
        0u, 0u,
        Q30_PERCENT(10), 5000u,
        0, KR55_Q16_ONE,
        Q16_PERCENT(300), Q16_PERCENT(10)
    }
};

void kr55_voice_setup(struct kr55_voice *voice, krypton_instr instr,
                      uint32_t sample_rate)
{
    const struct kr55_voice_config *config;
    uint8_t engine;

    if (voice == 0) {
        return;
    }

    memset(voice, 0, sizeof(*voice));
    voice->instr = (uint8_t)instr;
    voice->group = (uint8_t)kr55_mixer_group_for_instr(instr);

    if (instr >= KRYPTON_INSTR_COUNT) {
        voice->engine = KR55_ENGINE_NONE;
        return;
    }

    config = &voice_config[instr];
    engine = config->engine;
    voice->engine = engine;
    voice->rattle_gain_q16 = config->rattle_gain_q16;
    voice->feed_gain_q16 = config->feed_gain_q16;
    voice->body_gain_q16 = (config->body_gain_q16 != 0) ? config->body_gain_q16
                                                        : KR55_Q16_ONE;
    voice->trim_q16 = (config->trim_q16 != 0) ? config->trim_q16
                                              : KR55_Q16_ONE;
    voice->shaper_drive_q16 = config->shaper_drive_q16;
    voice->shaper_scale_q16 = config->shaper_scale_q16;

    if (engine == KR55_ENGINE_NONE) {
        return;
    }

    kr55_body_init(&voice->body,
                   config->f_start_hz, config->f_end_hz, config->pitch_us,
                   config->env_fast_us, config->env_slow_us,
                   config->env_fast_amp_q30, config->env_slow_amp_q30,
                   config->env_attack_us, sample_rate);
    kr55_body_set_start_phase(&voice->body, config->start_phase);
    kr55_body_set_sub(&voice->body, config->sub_gain_q16,
                      config->sub_ratio_q16);
    kr55_body_set_bend(&voice->body, config->pitch_bend_us, sample_rate);
    kr55_body_set_overshoot(&voice->body, config->overshoot_hz,
                            config->overshoot_us, sample_rate);
    if (config->upper_gain_q16 != 0) {
        kr55_body_init(&voice->upper,
                       config->upper_start_hz, config->upper_end_hz,
                       config->upper_pitch_us,
                       config->upper_decay_us, config->upper_decay_us,
                       KR55_Q30_ONE, 0, config->env_attack_us, sample_rate);
        /* Lock the mode to the body's third harmonic so the two add in phase
         * instead of beating against each other. */
        kr55_body_set_start_phase(&voice->upper, config->start_phase * 3u);
        voice->upper_gain_q16 = config->upper_gain_q16;
    }

    switch (engine) {
    case KR55_ENGINE_CYMBAL:
        /* Two single-stage VCAs: the ting and the body decay multiply
         * different signal paths, so they cannot share one summed
         * envelope. The low-passed rectifier (VCA control feedthrough), its
         * DC tracker and the end gate complete the sheet's voice. */
        kr55_env2_set_times(&voice->metal_fast,
                            config->env_fast_us, config->env_fast_us,
                            config->env_fast_amp_q30, 0, sample_rate);
        kr55_env2_set_attack(&voice->metal_fast, config->env_attack_us,
                             sample_rate);
        kr55_env2_set_times(&voice->metal_slow,
                            config->env_slow_us, config->env_slow_us,
                            KR55_Q30_ONE, 0, sample_rate);
        kr55_env2_set_attack(&voice->metal_slow, config->env_attack_us,
                             sample_rate);
        kr55_biquad_set_lowpass(&voice->metal_tone, config->metal_tone_hz,
                                sample_rate);
        kr55_biquad_set_highpass(&voice->metal_hp, config->metal_hp_hz,
                                 sample_rate);
        if (config->metal_body_hp_hz != 0u) {
            kr55_biquad_set_highpass(&voice->metal_body_hp,
                                     config->metal_body_hp_hz, sample_rate);
        }
        if (config->metal_body_air_hz != 0u) {
            kr55_biquad_set_highpass(&voice->metal_body_air,
                                     config->metal_body_air_hz, sample_rate);
        }
        /* The body high-pass shapes only the attack transient: its
         * crossfade weight starts at unity and decays over
         * `metal_body_hp_us`, leaving the sustained wash full-band. */
        voice->metal_body_hp_env_coef_q30 =
            kr55_one_pole_coef_us(config->metal_body_hp_us, sample_rate);
        voice->metal_body_air_gain_q16 = config->metal_body_air_gain_q16;
        /* The sub-6 kHz wash is the shared red noise through its own slow
         * envelope, independent of the metallic VCA chain. */
        kr55_env2_set_times(&voice->noise_env,
                            config->noise_fast_us, config->noise_slow_us,
                            config->noise_fast_amp_q30,
                            config->noise_slow_amp_q30, sample_rate);
        kr55_env2_set_attack(&voice->noise_env, config->wash_attack_us,
                             sample_rate);
        if (config->noise_hp_hz != 0u) {
            kr55_biquad_set_highpass(&voice->noise_hp, config->noise_hp_hz,
                                     sample_rate);
        }
        voice->wash_gain_q16 = config->wash_gain_q16;
        kr55_biquad_set_lowpass(&voice->out_lp, config->out_lp_hz,
                                sample_rate);
        kr55_dc_block_init(&voice->snare_dc, 20u, sample_rate);
        kr55_end_gate_init(&voice->gate, config->gate_threshold_q30,
                           config->gate_release_us, sample_rate);
        voice->metal_slow_gain_q16 = config->metal_slow_gain_q16;
        /* The cymbal's filters run before saturating adds, so folding the
         * trim into them would change its envelope. Fold it into the three
         * level constants applied after those adds instead. */
        if (voice->trim_q16 != KR55_Q16_ONE) {
            voice->metal_fast.fast_amp =
                (int32_t)(((int64_t)voice->metal_fast.fast_amp *
                           (int64_t)voice->trim_q16) >> 16);
            voice->metal_fast.slow_amp =
                (int32_t)(((int64_t)voice->metal_fast.slow_amp *
                           (int64_t)voice->trim_q16) >> 16);
            voice->metal_slow_gain_q16 =
                kr55_mul_q16(voice->metal_slow_gain_q16, voice->trim_q16);
            voice->wash_gain_q16 =
                kr55_mul_q16(voice->wash_gain_q16, voice->trim_q16);
            voice->trim_q16 = KR55_Q16_ONE;
        }
        break;

    case KR55_ENGINE_CLOSED_HAT:
        kr55_env2_set_times(&voice->metal_fast,
                            config->env_fast_us, config->env_slow_us,
                            config->env_fast_amp_q30,
                            config->env_slow_amp_q30, sample_rate);
        kr55_env2_set_attack(&voice->metal_fast, config->env_attack_us,
                             sample_rate);
        kr55_biquad_set_bandpass(&voice->metal_tone, config->metal_tone_hz,
                                 config->metal_tone_q88, sample_rate);
        kr55_end_gate_init(&voice->gate, config->gate_threshold_q30,
                           config->gate_release_us, sample_rate);
        /* Fold the voice trim into the band-pass feeding the VCA. */
        if (voice->trim_q16 != KR55_Q16_ONE) {
            kr55_biquad_scale(&voice->metal_tone, voice->trim_q16);
            voice->trim_q16 = KR55_Q16_ONE;
        }
        break;

    case KR55_ENGINE_OPEN_HAT:
        /* The decay envelope starts only after the hold plateau; the VCA gain
         * itself is a separate ramp. */
        kr55_env2_set_times(&voice->metal_slow,
                            config->env_slow_us, config->env_slow_us,
                            Q30_PERCENT(100), 0, sample_rate);
        kr55_env2_set_attack(&voice->metal_slow, 0u, sample_rate);
        kr55_biquad_set_bandpass(&voice->metal_tone, config->metal_tone_hz,
                                 config->metal_tone_q88, sample_rate);
        kr55_biquad_set_highpass(&voice->metal_hp, config->metal_hp_hz,
                                 sample_rate);
        kr55_end_gate_init(&voice->gate, config->gate_threshold_q30,
                           config->gate_release_us, sample_rate);
        /* Fold the voice trim into the band-pass feeding the VCA. */
        if (voice->trim_q16 != KR55_Q16_ONE) {
            kr55_biquad_scale(&voice->metal_tone, voice->trim_q16);
            voice->trim_q16 = KR55_Q16_ONE;
        }
        voice->metal_hold_samples =
            (uint32_t)(((uint64_t)config->metal_hold_us * sample_rate) /
                       1000000u);
        voice->metal_attack_coef_q30 =
            kr55_one_pole_coef_us(config->env_attack_us, sample_rate);
        voice->cut_gain_q30 = KR55_Q30_ONE;
        voice->cut_coef_q30 = kr55_one_pole_coef_us(2000u, sample_rate);
        break;

    case KR55_ENGINE_KICK:
        kr55_dc_block_init(&voice->dc, 20u, sample_rate);
        /* Trigger feedthrough: a fast rise into the R3*C2 decay, summed at
         * the output as a short negative pulse (see the kick engine). */
        kr55_env2_set_times(&voice->feed_env, 1400u, 1400u, KR55_Q30_ONE, 0,
                            sample_rate);
        kr55_env2_set_attack(&voice->feed_env, 400u, sample_rate);
        break;

    case KR55_ENGINE_SNARE:
        kr55_env2_set_times(&voice->noise_env,
                            config->noise_fast_us, config->noise_slow_us,
                            config->noise_fast_amp_q30,
                            config->noise_slow_amp_q30,
                            sample_rate);
        kr55_env2_set_attack(&voice->noise_env, config->env_attack_us,
                             sample_rate);
        kr55_biquad_set_highpass(&voice->noise_hp, config->noise_hp_hz,
                                 sample_rate);
        kr55_biquad_set_lowpass(&voice->out_lp, config->out_lp_hz,
                                sample_rate);
        kr55_dc_block_init(&voice->snare_dc, 20u, sample_rate);
        kr55_end_gate_init(&voice->gate, config->gate_threshold_q30,
                           config->gate_release_us, sample_rate);
        break;

    case KR55_ENGINE_CONGA:
        kr55_env2_set_times(&voice->noise_env,
                            config->noise_fast_us, config->noise_slow_us,
                            config->noise_fast_amp_q30,
                            config->noise_slow_amp_q30,
                            sample_rate);
        kr55_env2_set_attack(&voice->noise_env, config->env_attack_us,
                             sample_rate);
        kr55_biquad_set_lowpass(&voice->out_lp, config->out_lp_hz,
                                sample_rate);
        kr55_end_gate_init(&voice->gate, config->gate_threshold_q30,
                           config->gate_release_us, sample_rate);
        break;

    case KR55_ENGINE_TOM:
        /* The tom-tom's captured noise bed: raw white through a high-pass and
         * a gentle low-pass, over its own fast-click/long-tail envelope. The
         * bass tom leaves these at zero and its rattle gain at zero, which
         * disables the path. */
        kr55_env2_set_times(&voice->noise_env,
                            config->noise_fast_us, config->noise_slow_us,
                            config->noise_fast_amp_q30,
                            config->noise_slow_amp_q30, sample_rate);
        kr55_env2_set_attack(&voice->noise_env, config->env_attack_us,
                             sample_rate);
        if (config->noise_hp_hz != 0u) {
            kr55_biquad_set_highpass(&voice->noise_hp, config->noise_hp_hz,
                                     sample_rate);
        }
        if (config->out_lp_hz != 0u) {
            kr55_biquad_set_lowpass(&voice->out_lp, config->out_lp_hz,
                                    sample_rate);
        }
        kr55_end_gate_init(&voice->gate, config->gate_threshold_q30,
                           config->gate_release_us, sample_rate);
        /* Fold the mix-placement trim into the two post-shaper linear gains
         * so it costs no per-sample multiply: the body scale multiplies the
         * whole clipped body (sub-octave included) and the rattle gain the
         * noise bed, both after their saturating stages. */
        if (voice->trim_q16 != KR55_Q16_ONE) {
            voice->shaper_scale_q16 = kr55_mul_q16(voice->shaper_scale_q16,
                                                   voice->trim_q16);
            voice->rattle_gain_q16 = kr55_mul_q16(voice->rattle_gain_q16,
                                                 voice->trim_q16);
            voice->trim_q16 = KR55_Q16_ONE;
        }
        break;

    case KR55_ENGINE_COWBELL:
        kr55_env2_set_times(&voice->cowbell_env,
                            config->env_fast_us, config->env_slow_us,
                            config->env_fast_amp_q30,
                            config->env_slow_amp_q30,
                            sample_rate);
        kr55_env2_set_attack(&voice->cowbell_env, config->env_attack_us,
                             sample_rate);
        kr55_end_gate_init(&voice->gate, config->gate_threshold_q30,
                           config->gate_release_us, sample_rate);
        break;

    case KR55_ENGINE_RIMSHOT:
        kr55_env2_set_times(&voice->noise_env,
                            config->noise_fast_us, config->noise_slow_us,
                            config->noise_fast_amp_q30,
                            config->noise_slow_amp_q30,
                            sample_rate);
        kr55_env2_set_attack(&voice->noise_env, 0u, sample_rate);
        /* The body starts at full scale so the clip sees a constant
         * full-amplitude sine; the attack ramp is applied after the clip. */
        kr55_env2_set_attack(&voice->body.env, 0u, sample_rate);
        voice->attack_ramp_coef = kr55_one_pole_coef_us(config->env_attack_us,
                                                         sample_rate);
        /* Fold the +3 dB placement gain into the three existing generation
         * scales - the clipped body, the dry feed and the Ring1 bleed - so the
         * boost adds no per-sample multiply. */
        if (voice->trim_q16 != KR55_Q16_ONE) {
            voice->shaper_scale_q16 = kr55_mul_q16(voice->shaper_scale_q16,
                                                   voice->trim_q16);
            voice->body_gain_q16 = kr55_mul_q16(voice->body_gain_q16,
                                                voice->trim_q16);
            voice->rattle_gain_q16 = kr55_mul_q16(voice->rattle_gain_q16,
                                                  voice->trim_q16);
            voice->trim_q16 = KR55_Q16_ONE;
        }
        break;

    case KR55_ENGINE_CLAVES:
        kr55_end_gate_init(&voice->gate, config->gate_threshold_q30,
                           config->gate_release_us, sample_rate);
        break;

    default:
        break;
    }
}

void kr55_voice_init_all(struct kr55_context_s *ctx)
{
    unsigned int i;

    if (ctx == 0) {
        return;
    }

    for (i = 0u; i < (unsigned int)KRYPTON_INSTR_COUNT; i++) {
        kr55_voice_setup(&ctx->voices[i], (krypton_instr)i,
                         ctx->sample_rate);
    }
}

void kr55_voice_trigger(struct kr55_voice *voice)
{
    if (voice == 0) {
        return;
    }

    voice->rendered = 0u;

    switch (voice->engine) {
    case KR55_ENGINE_KICK:
        voice->active = 1;
        kr55_engine_kick_trigger(voice);
        break;

    case KR55_ENGINE_SNARE:
        voice->active = 1;
        kr55_engine_snare_trigger(voice);
        break;

    case KR55_ENGINE_CYMBAL:
        voice->active = 1;
        kr55_engine_cymbal_trigger(voice);
        break;

    case KR55_ENGINE_CLOSED_HAT:
        voice->active = 1;
        kr55_engine_closed_hat_trigger(voice);
        break;

    case KR55_ENGINE_OPEN_HAT:
        voice->active = 1;
        kr55_engine_open_hat_trigger(voice);
        break;

    case KR55_ENGINE_CONGA:
        voice->active = 1;
        kr55_engine_conga_trigger(voice);
        break;

    case KR55_ENGINE_TOM:
        voice->active = 1;
        kr55_engine_tom_trigger(voice);
        break;

    case KR55_ENGINE_COWBELL:
        voice->active = 1;
        kr55_engine_cowbell_trigger(voice);
        break;

    case KR55_ENGINE_RIMSHOT:
        voice->active = 1;
        kr55_engine_rimshot_trigger(voice);
        break;

    case KR55_ENGINE_CLAVES:
        voice->active = 1;
        kr55_engine_claves_trigger(voice);
        break;

    default:
        break;
    }
}

void kr55_voice_cut_open_hat(struct kr55_voice *voice)
{
    if ((voice == 0) || (voice->engine != KR55_ENGINE_OPEN_HAT) ||
        (voice->active == 0)) {
        return;
    }

    /* Start the short release without touching the envelope states, so the
     * open hat fades out over ~2 ms instead of clicking off. */
    voice->cutting = 1;
    voice->cut_gain_q30 = KR55_Q30_ONE;
}

int32_t kr55_voice_process(struct kr55_voice *voice,
                           const struct kr55_bus_frame *bus)
{
    int32_t out;

    if ((voice == 0) || (voice->active == 0)) {
        return 0;
    }

    switch (voice->engine) {
    case KR55_ENGINE_KICK:
        out = kr55_engine_kick_process(voice);
        break;

    case KR55_ENGINE_SNARE:
        out = kr55_engine_snare_process(voice, bus);
        break;

    case KR55_ENGINE_CYMBAL:
        out = kr55_engine_cymbal_process(voice, bus);
        break;

    case KR55_ENGINE_CLOSED_HAT:
        out = kr55_engine_closed_hat_process(voice, bus);
        break;

    case KR55_ENGINE_OPEN_HAT:
        out = kr55_engine_open_hat_process(voice, bus);
        break;

    case KR55_ENGINE_CONGA:
        out = kr55_engine_conga_process(voice, bus);
        break;

    case KR55_ENGINE_TOM:
        out = kr55_engine_tom_process(voice, bus);
        break;

    case KR55_ENGINE_COWBELL:
        out = kr55_engine_cowbell_process(voice, bus);
        break;

    case KR55_ENGINE_RIMSHOT:
        out = kr55_engine_rimshot_process(voice, bus);
        break;

    case KR55_ENGINE_CLAVES:
        out = kr55_engine_claves_process(voice);
        break;

    default:
        voice->active = 0;
        return 0;
    }

    voice->rendered = 1u;

    /* The fixed per-voice trim keeps the hardware's resistor-weighted summing
     * balance; unity is the identity, so skip the multiply for it. */
    if (voice->trim_q16 == KR55_Q16_ONE) {
        return out;
    }
    return kr55_sat_i64_to_i32(kr55_mul_q31_gain(out, voice->trim_q16));
}
