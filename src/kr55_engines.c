/*
 * kr55_engines.c - per-voice trigger/process engines for the Krypton library.
 *
 * Each engine is a small state machine that consumes its fixed constants from
 * the table in kr55_voice.c, so nothing here is configurable at run time:
 *
 *   Bass drum:  sin(59 -> 54 Hz) * env(48 ms), asymmetric saturator, then a
 *               ~20 Hz DC blocker that removes the saturator's offset. The
 *               trigger reaches the output through the non-inverting op-amp,
 *               so a short negative feedthrough pulse rides on the body.
 *   Snare:      sin(248 -> 237 Hz) * env plus the shared white-noise bus
 *               high-passed at 400 Hz and shaped by its own envelope. The mix
 *               goes through a soft asymmetric saturator (the knee shape and
 *               the strong measured even partial), a ~20 Hz DC blocker, an
 *               ~11 kHz output roll-off and the end gate that bounds the tail.
 *   Conga:      sin(154 -> 131 Hz) * env over a 60 ms pitch sweep, plus a
 *               short low-passed noise attack carrying the trigger bleed.
 *               The high conga reuses the engine at 176 -> 166 Hz and bounds
 *               its trimmed reference tail with the shared end gate.
 *   Tom:        the congas' swept body run through the light clipping branch,
 *               plus (bass tom) a short strike pitch overshoot for the bright
 *               first cycles, and a red noise bed from the shared noise bus
 *               with its own long two-stage envelope, bounded by an end gate
 *               that follows the louder of body and noise. Both toms share the
 *               bed's general shape; the bass tom runs it at a lower gain. The
 *               bass tom is the native tuning; the tom-tom is the higher
 *               switch position, calibrated to its own capture.
 *   Cowbell:    the shared Ring2 bus (716/3826 Hz XOR plus dry) shaped by a
 *               short two-stage envelope, then bounded by a release fade.
 *   Rimshot:    a fixed 484 Hz sine clipped at full amplitude, mixed with a
 *               dry feed and a low-level Ring1 bleed, with a separate attack
 *               ramp after the clip.
 *   Claves:     a fixed 2450 Hz sine, mildly clipped, with a fast end gate.
 *   Cymbal:     the shared Ring1 bus through a fast ting VCA and a slow,
 *               low-passed body VCA, summed and high-passed.
 *   Closed hat: the band-passed Ring1 bus through a two-speed envelope, then
 *               an end gate that bounds the tail.
 *   Open hat:   the Ring1 bus through a 900 Hz high-pass and the 10 kHz
 *               band-pass, then a single long envelope, held by the flip-flop
 *               and released by a later closed-hat hit.
 *
 * All samples are Q31; envelope values and filter coefficients are Q30. All
 * products that cross formats go through 64-bit intermediates.
 */

#include "kr55_internal.h"

/* Snare shaper: the captured one-shot shows no railed samples, only a smooth
 * knee, and its half-cycle lobe peaks stay within about 15 % of each other,
 * so the even term ahead of the soft-clip LUT must stay mild (a ~ 0.5): it
 * adds the measured 2nd-harmonic line while the lobes keep the captured
 * balance. Heavier drive half-wave-rectifies the body and inverts the lobe
 * balance, which the measured one-shot does not have. The even term also
 * biases the waveform, which the voice removes with its DC blocker. */
#define KR55_SNARE_CLIP_DRIVE_NUM 1
#define KR55_SNARE_CLIP_DRIVE_DEN 1
#define KR55_SNARE_SOFT_DIV 10
#define KR55_SNARE_SAT_Q30 ((int32_t)(((int64_t)500 * KR55_Q30_ONE) / 1000))

/* Snare rattle and conga attack: the shared noise bus through a per-voice
 * filter and envelope, scaled by the voice's fixed noise gain. */
static int32_t shaped_noise(struct kr55_voice *voice, struct kr55_env2 *env,
                            struct kr55_biquad *filter,
                            const struct kr55_bus_frame *bus,
                            int use_raw_noise)
{
    int32_t noise = 0;
    int32_t env_value;
    int32_t shaped;

    if (bus != 0) {
        noise = kr55_biquad_process(filter, use_raw_noise ? bus->noise_raw
                                                          : bus->noise);
    }
    env_value = kr55_env2_process(env);

    shaped = kr55_mul_q30_q31(env_value, noise);
    return kr55_sat_i64_to_i32(kr55_mul_q31_gain(shaped,
                                                 voice->rattle_gain_q16));
}

/* Body-voice shaper: drive the body into the symmetric soft clip, then undo
 * the table's 10x range with the voice scale. Used by the rimshot, the claves
 * and the toms. */
static int32_t clip_shaped_body(struct kr55_voice *voice, int32_t body)
{
    int64_t driven = kr55_mul_q31_gain(body, voice->shaper_drive_q16);
    int64_t shaped = kr55_softclip_q31(driven);

    return kr55_sat_i64_to_i32(kr55_mul_q31_gain(shaped,
                                                 voice->shaper_scale_q16));
}

void kr55_engine_kick_trigger(struct kr55_voice *voice)
{
    kr55_body_trigger(&voice->body);
    kr55_dc_block_reset(&voice->dc);

    /* The bass drum's trigger is not mixed to the output explicitly, but the
     * trigger pulse reaches the non-inverting op-amp input (C2/R3 on the
     * KLM-199 sheet), so a copy appears at the output. It is a short negative
     * pulse: the ~1.4 ms R3*C2 decay is the click heard at the strike. */
    kr55_env2_trigger(&voice->feed_env);
}

int32_t kr55_engine_kick_process(struct kr55_voice *voice)
{
    int32_t body = kr55_body_process(&voice->body);
    int32_t shaped;
    int32_t out;
    int64_t bleed;

    /* The saturator's even term is the measured second harmonic; because it
     * also biases the waveform upward, the DC blocker follows it. */
    shaped = kr55_kick_saturate(body);
    out = kr55_dc_block_process(&voice->dc, shaped);

    /* Add the trigger feedthrough after the body path so it keeps its own
     * shape instead of being biased by the saturator. The negative pulse is
     * the trigger polarity. */
    bleed = kr55_mul_q31_gain(((int64_t)kr55_env2_process(&voice->feed_env))
                                  << 1,
                              voice->feed_gain_q16);

    if (kr55_body_idle(&voice->body)) {
        voice->active = 0;
    }

    return kr55_sat_i64_to_i32((int64_t)out - bleed);
}

void kr55_engine_snare_trigger(struct kr55_voice *voice)
{
    kr55_body_trigger(&voice->body);
    kr55_env2_trigger(&voice->noise_env);

    /* The rattle filters are cleared so a retrigger cannot leak the previous
     * hit's state into the new attack. */
    kr55_biquad_clear(&voice->noise_hp);
    kr55_biquad_clear(&voice->out_lp);
    kr55_dc_block_reset(&voice->snare_dc);
    kr55_end_gate_reset(&voice->gate);
}

int32_t kr55_engine_snare_process(struct kr55_voice *voice,
                                  const struct kr55_bus_frame *bus)
{
    int32_t rattle;
    int32_t gate;
    int64_t body64;
    int64_t mixed;
    int64_t shaped;
    int32_t shaped_q31;
    int32_t filtered;

    int32_t body = kr55_body_process(&voice->body);

    rattle = shaped_noise(voice, &voice->noise_env, &voice->noise_hp, bus, 1);

    /* Mix in int64_t: the rattle overdrive is allowed past unity so the
     * shaper sees the same crest the hardware's diode stage sees. */
    body64 = kr55_mul_q31_gain(body, voice->body_gain_q16);
    mixed = body64 + (int64_t)rattle;

    /* The even term ahead of the shaper, then the soft knee at 1.25x drive
     * rescaled to a soft rail; only a saturating clamp finally limits the
     * rarest co-peaks. */
    shaped = mixed
        + ((((mixed * mixed) >> 31) * (int64_t)KR55_SNARE_SAT_Q30) >> 30);
    shaped = kr55_softclip_q31(shaped * KR55_SNARE_CLIP_DRIVE_NUM
                               / KR55_SNARE_CLIP_DRIVE_DEN);
    shaped_q31 = kr55_sat_i64_to_i32(shaped / (int64_t)KR55_SNARE_SOFT_DIV);

    shaped_q31 = kr55_dc_block_process(&voice->snare_dc, shaped_q31);
    filtered = kr55_biquad_process(&voice->out_lp, shaped_q31);

    /* The end gate follows the rattle envelope: it opens on the trigger and
     * closes once the tail falls below the threshold, releasing the whole
     * voice. The body envelope alone cannot produce the measured
     * accelerating tail, which is the gate's job. */
    gate = kr55_end_gate_process(&voice->gate, kr55_env2_level(&voice->noise_env));

    if (kr55_body_idle(&voice->body) &&
        kr55_env2_idle(&voice->noise_env) &&
        (voice->gate.idle != 0)) {
        voice->active = 0;
    }

    return kr55_mul_q30_q31(gate, filtered);
}

void kr55_engine_conga_trigger(struct kr55_voice *voice)
{
    kr55_body_trigger(&voice->body);
    kr55_env2_trigger(&voice->noise_env);

    /* The attack filter is cleared so a retrigger cannot leak the previous
     * hit's noise state into the new strike. */
    kr55_biquad_clear(&voice->out_lp);
    kr55_end_gate_reset(&voice->gate);
}

int32_t kr55_engine_conga_process(struct kr55_voice *voice,
                                  const struct kr55_bus_frame *bus)
{
    int32_t body = kr55_body_process(&voice->body);
    int32_t attack;
    int32_t out;
    int64_t mixed;

    attack = shaped_noise(voice, &voice->noise_env, &voice->out_lp, bus, 0);

    mixed = kr55_mul_q31_gain(body, voice->body_gain_q16)
          + (int64_t)attack;

    out = kr55_sat_i64_to_i32(mixed);

    /* The high conga's reference one-shot is cut before the exponential tail
     * has decayed, so that voice uses the shared end gate. The low conga sets
     * a zero threshold and keeps its naturally decaying tail. */
    if (voice->gate.threshold_q30 != 0) {
        int32_t gate = kr55_end_gate_process(&voice->gate,
                                             kr55_env2_level(&voice->body.env));

        out = kr55_mul_q30_q31(gate, out);
        if (kr55_body_idle(&voice->body) &&
            kr55_env2_idle(&voice->noise_env) && (voice->gate.idle != 0)) {
            voice->active = 0;
        }
    } else if (kr55_body_idle(&voice->body) &&
               kr55_env2_idle(&voice->noise_env)) {
        voice->active = 0;
    }

    return out;
}

/* The toms share the congas' switched Bridged-T circuit but use the circuit's
 * light clipping branch. The body is a swept sine through the symmetric clip.
 * Both toms are the same generator: a low-clipped body with an optional
 * quadratic pitch bend, a sub-octave bed and a red-noise bed that tracks the
 * strike (a fast click over a long tail). The noise is the shared red-noise
 * bus through a per-voice high-pass and low-pass, shaped by its own two-stage
 * envelope. The low tom runs the same path at lower frequencies and a lower
 * noise gain; the fields that are zero simply disable the optional sub, bend,
 * noise or second mode. The end gate follows the louder of the body and noise
 * levels, so a noise tail is not cut at the body's earlier mark. */
static int32_t shaped_tom_noise(struct kr55_voice *voice,
                                const struct kr55_bus_frame *bus)
{
    int32_t noise = 0;
    int32_t env_value;

    if (bus != 0) {
        noise = kr55_biquad_process(&voice->noise_hp, bus->noise);
        noise = kr55_biquad_process(&voice->out_lp, noise);
    }
    env_value = kr55_env2_process(&voice->noise_env);
    noise = kr55_mul_q30_q31(env_value, noise);
    return kr55_sat_i64_to_i32(kr55_mul_q31_gain(noise,
                                                 voice->rattle_gain_q16));
}

void kr55_engine_tom_trigger(struct kr55_voice *voice)
{
    kr55_body_trigger(&voice->body);
    if (voice->upper_gain_q16 != 0) {
        kr55_body_trigger(&voice->upper);
    }
    kr55_end_gate_reset(&voice->gate);
    if (voice->rattle_gain_q16 != 0) {
        kr55_env2_trigger(&voice->noise_env);
        kr55_biquad_clear(&voice->noise_hp);
        kr55_biquad_clear(&voice->out_lp);
    }
}

int32_t kr55_engine_tom_process(struct kr55_voice *voice,
                                const struct kr55_bus_frame *bus)
{
    int32_t body = kr55_body_process(&voice->body);
    int32_t out = clip_shaped_body(voice, body);
    int32_t level = kr55_env2_level(&voice->body.env);
    int32_t gate;
    uint8_t upper_idle = 1;

    if (voice->upper_gain_q16 != 0) {
        int32_t upper = kr55_body_process(&voice->upper);

        out = kr55_sat_i64_to_i32((int64_t)out +
                                  kr55_mul_q31_gain(upper,
                                                    voice->upper_gain_q16));
        upper_idle = kr55_body_idle(&voice->upper);
    }

    if (voice->rattle_gain_q16 != 0) {
        int32_t noise = shaped_tom_noise(voice, bus);
        int32_t noise_level = kr55_env2_level(&voice->noise_env);

        out = kr55_sat_i64_to_i32((int64_t)out + (int64_t)noise);
        if (noise_level > level) {
            level = noise_level;
        }
    }

    gate = kr55_end_gate_process(&voice->gate, level);
    out = kr55_mul_q30_q31(gate, out);

    if (kr55_body_idle(&voice->body) &&
        upper_idle &&
        ((voice->rattle_gain_q16 == 0) ||
         kr55_env2_idle(&voice->noise_env)) &&
        (voice->gate.idle != 0)) {
        voice->active = 0;
    }

    return out;
}

void kr55_engine_cowbell_trigger(struct kr55_voice *voice)
{
    kr55_env2_trigger(&voice->cowbell_env);
    kr55_end_gate_reset(&voice->gate);
}

int32_t kr55_engine_cowbell_process(struct kr55_voice *voice,
                                    const struct kr55_bus_frame *bus)
{
    int32_t source = (bus != 0) ? bus->ring2 : 0;
    int32_t env = kr55_env2_process(&voice->cowbell_env);
    int32_t gate;
    int32_t out;

    /* The envelope and its release fade both scale the shared Ring2 bus; the
     * fade is what gives the sample its accelerating tail. */
    out = kr55_mul_q30_q31(env, source);
    gate = kr55_end_gate_process(&voice->gate,
                                 kr55_env2_level(&voice->cowbell_env));
    out = kr55_mul_q30_q31(gate, out);

    if (kr55_env2_idle(&voice->cowbell_env) && (voice->gate.idle != 0)) {
        voice->active = 0;
    }

    return out;
}

void kr55_engine_rimshot_trigger(struct kr55_voice *voice)
{
    kr55_body_trigger(&voice->body);
    kr55_env2_trigger(&voice->noise_env);
    voice->attack_ramp = 0;
}

int32_t kr55_engine_rimshot_process(struct kr55_voice *voice,
                                    const struct kr55_bus_frame *bus)
{
    uint32_t phase = voice->body.osc.phase;
    int32_t sine = kr55_sine_sample(&voice->body.osc);
    int32_t env = kr55_env2_process(&voice->body.env);
    int64_t body_out;
    int64_t bleed = 0;
    int64_t mixed;
    int32_t attack = voice->attack_ramp;
    int32_t step;

    int32_t shaped;
    int32_t dry;

    voice->body.osc.phase = (phase + voice->body.inc_end) & KR55_PHASE_MASK;

    /* Clip the full-amplitude sine before the VCA, then add a dry feed so the
     * harmonic balance keeps the measured strong fundamental. The body stays
     * in int64 here: the +3 dB placement gain pushes the clipped body plus dry
     * feed past Q31 unity, so the single saturation is deferred to the output
     * instead of flattening the peak before the envelope and attack ramp. */
    shaped = clip_shaped_body(voice, sine);
    dry = kr55_sat_i64_to_i32(kr55_mul_q31_gain(sine,
                                                voice->body_gain_q16));
    body_out = ((int64_t)env * ((int64_t)shaped + (int64_t)dry)) >> 30;

    /* The reference one-shot keeps a low-level Ring1 metallic bleed under the
     * drum, which is what gives its high-frequency tail. The bleed has its
     * own slow envelope so it outlives the clipped body. */
    if (bus != 0) {
        int32_t noise_env = kr55_env2_process(&voice->noise_env);

        bleed = ((int64_t)noise_env * bus->ring1) >> 30;
        bleed = kr55_mul_q31_gain(bleed, voice->rattle_gain_q16);
    } else {
        kr55_env2_process(&voice->noise_env);
    }

    mixed = body_out + bleed;

    /* Post-clip attack ramp: the clipped sine keeps its harmonics while the
     * output still starts from silence. */
    step = kr55_mul_q30(KR55_Q30_ONE - attack, voice->attack_ramp_coef);
    voice->attack_ramp = (step == 0) ? KR55_Q30_ONE
                                     : kr55_sat_add_q30(attack, step);

    if (kr55_body_idle(&voice->body) && kr55_env2_idle(&voice->noise_env)) {
        voice->active = 0;
    }

    /* One saturation for the whole voice, after the final gain stage. */
    return kr55_sat_i64_to_i32(((int64_t)voice->attack_ramp * mixed) >> 30);
}

void kr55_engine_claves_trigger(struct kr55_voice *voice)
{
    kr55_body_trigger(&voice->body);
    kr55_end_gate_reset(&voice->gate);
}

int32_t kr55_engine_claves_process(struct kr55_voice *voice)
{
    int32_t body = kr55_body_process(&voice->body);
    int32_t out = clip_shaped_body(voice, body);
    int32_t gate = kr55_end_gate_process(&voice->gate,
                                         kr55_env2_level(&voice->body.env));

    out = kr55_mul_q30_q31(gate, out);

    if (kr55_body_idle(&voice->body) && (voice->gate.idle != 0)) {
        voice->active = 0;
    }

    return out;
}

/* Metallic voices. Cymbal and both hats all read the shared Ring1 bus; only
 * their per-voice filters and VCAs differ, which is the circuit's structure.
 *
 * The cymbal is the KLM-198 sheet's VCA chain: RING1 through the ting
 * coupling into the dual-PNP VCA with its two-speed trigger envelope, mixed
 * with the wide body copy that carries the cross intermodulation's difference
 * tones. The body copy carries an attack-only high-pass (its crossfade weight
 * decays after the trigger) plus a parallel air-band shelf, so the sub-3 kHz
 * thump is removed without shaping the sustained wash and the >10 kHz band is
 * lifted. A separate red-noise wash with its own slow envelope, added after
 * the metallic gate, supplies the sub-6 kHz noise tail. The rectifier path
 * (|RING1| low passed, DC blocked) is the VCA control feedthrough that amplitude
 * modulates the metallic grid by the beat content of the ring signal
 * itself; its depth is the difference between the tiny intermodulation
 * beat lines and the much stronger +/-beat sidebands in the reference
 * one-shots. The end gate bounds the tail the way the recorded sample's
 * fade does. */

void kr55_engine_cymbal_trigger(struct kr55_voice *voice)
{
    kr55_env2_trigger(&voice->metal_fast);
    kr55_env2_trigger(&voice->metal_slow);
    kr55_biquad_clear(&voice->metal_hp);
    kr55_biquad_clear(&voice->metal_tone);
    kr55_biquad_clear(&voice->metal_body_hp);
    kr55_biquad_clear(&voice->metal_body_air);
    kr55_biquad_clear(&voice->out_lp);
    kr55_biquad_clear(&voice->noise_hp);
    kr55_env2_trigger(&voice->noise_env);
    voice->metal_body_hp_env_q30 = KR55_Q30_ONE;
    kr55_dc_block_reset(&voice->snare_dc);
    kr55_end_gate_reset(&voice->gate);
}

int32_t kr55_engine_cymbal_process(struct kr55_voice *voice,
                                   const struct kr55_bus_frame *bus)
{
    int32_t src = (bus != 0) ? bus->ring1 : 0;
    int32_t ting_src;
    int32_t ting;
    int32_t body;
    int32_t body_env;
    int32_t am;
    int32_t ting_out;
    int32_t body_out;
    int32_t gate_value;
    int32_t rect;
    int32_t rect_dc;
    int32_t body_full;
    int32_t body_hp;
    int32_t hp_env;
    int32_t wash;
    int32_t out;

    ting_src = (bus != 0) ? kr55_biquad_process(&voice->metal_hp, src) : 0;
    body_full = (bus != 0) ? kr55_biquad_process(&voice->metal_tone, src) : 0;
    body_hp = (bus != 0)
              ? kr55_biquad_process(&voice->metal_body_hp, body_full) : 0;

    /* Apply the body high-pass only while the attack crossfade is open: the
     * weight starts at unity and decays over `metal_body_hp_us`, so the
     * sustained wash keeps the full mid band. */
    hp_env = voice->metal_body_hp_env_q30;
    body = kr55_sat_add_q31(body_full,
        kr55_mul_q30(kr55_sat_sub_q31(body_hp, body_full), hp_env));
    if (hp_env != 0) {
        int32_t dec = kr55_mul_q30(hp_env,
                                   voice->metal_body_hp_env_coef_q30);

        voice->metal_body_hp_env_q30 = (dec == 0) ? 0 : hp_env - dec;
    }

    {
        int32_t air = (bus != 0)
                      ? kr55_biquad_process(&voice->metal_body_air, body) : 0;

        body = kr55_sat_add_q31(body,
            kr55_sat_i64_to_i32(kr55_mul_q31_gain(air,
                voice->metal_body_air_gain_q16)));
    }
    ting = kr55_env2_process(&voice->metal_fast);
    body_env = kr55_env2_process(&voice->metal_slow);

    /* The sub-6 kHz wash is the shared red noise, shaped by its own slow
     * envelope and added after the metallic gate so it keeps its long tail. */
    {
        int32_t noise = (bus != 0)
                        ? kr55_biquad_process(&voice->noise_hp, bus->noise) : 0;

        wash = kr55_mul_q30_q31(kr55_env2_process(&voice->noise_env), noise);
        wash = kr55_sat_i64_to_i32(kr55_mul_q31_gain(wash,
                                                     voice->wash_gain_q16));
    }

    /* The VCA control bleed: |Ring1| low passed at ~3 kHz, DC blocked, and
     * applied as an AM depth on the metallic path. */
    rect = kr55_abs_i32(src);
    rect_dc = (bus != 0) ? kr55_biquad_process(&voice->out_lp, rect) : 0;
    rect_dc = kr55_dc_block_process(&voice->snare_dc, rect_dc);
    am = kr55_sat_add_q30(KR55_Q30_ONE,
                          (int32_t)(((int64_t)voice->rattle_gain_q16
                                     * (int64_t)rect_dc) >> 17));

    ting_out = kr55_mul_q30_q31(am, ting_src);
    ting_out = kr55_mul_q30_q31(ting, ting_out);
    body_out = kr55_mul_q30_q31(body_env, body);
    body_out = kr55_sat_i64_to_i32(kr55_mul_q31_gain(body_out,
                voice->metal_slow_gain_q16));

    gate_value = kr55_end_gate_process(&voice->gate,
                                       kr55_env2_level(&voice->metal_slow));

    out = kr55_mul_q30_q31(gate_value,
                           kr55_sat_add_q31(ting_out, body_out));
    out = kr55_sat_add_q31(out, wash);

    if (kr55_env2_idle(&voice->metal_fast)
        && kr55_env2_idle(&voice->metal_slow)
        && kr55_env2_idle(&voice->noise_env)
        && (voice->gate.idle != 0)) {
        voice->active = 0;
    }

    return out;
}

void kr55_engine_closed_hat_trigger(struct kr55_voice *voice)
{
    kr55_env2_trigger(&voice->metal_fast);
    kr55_biquad_clear(&voice->metal_tone);
    kr55_end_gate_reset(&voice->gate);
}

int32_t kr55_engine_closed_hat_process(struct kr55_voice *voice,
                                       const struct kr55_bus_frame *bus)
{
    int32_t src = (bus != 0) ? bus->ring1 : 0;
    int32_t tone = kr55_biquad_process(&voice->metal_tone, src);
    int32_t env = kr55_env2_process(&voice->metal_fast);
    int32_t out = kr55_mul_q30_q31(env, tone);
    int32_t gate = kr55_end_gate_process(&voice->gate,
                                         kr55_env2_level(&voice->metal_fast));

    out = kr55_mul_q30_q31(gate, out);

    if (kr55_env2_idle(&voice->metal_fast) && (voice->gate.idle != 0)) {
        voice->active = 0;
    }

    return out;
}

void kr55_engine_open_hat_trigger(struct kr55_voice *voice)
{
    kr55_biquad_clear(&voice->metal_hp);
    kr55_biquad_clear(&voice->metal_tone);
    kr55_end_gate_reset(&voice->gate);
    voice->metal_hold_remaining = voice->metal_hold_samples;
    voice->metal_decay_started = 0;
    voice->metal_attack_q30 = 0;
    voice->cutting = 0;
    voice->cut_gain_q30 = KR55_Q30_ONE;
}

int32_t kr55_engine_open_hat_process(struct kr55_voice *voice,
                                     const struct kr55_bus_frame *bus)
{
    int32_t src = (bus != 0) ? bus->ring1 : 0;
    int32_t highpassed = kr55_biquad_process(&voice->metal_hp, src);
    int32_t tone = kr55_biquad_process(&voice->metal_tone, highpassed);
    int32_t level;
    int32_t gain;
    int32_t step;
    int32_t out;
    int32_t gate;

    /* The flip-flop holds the VCA at unity, so the source's own beating is the
     * envelope, until the plateau ends. Then the post-hold one-pole decays the
     * tail. */
    if (voice->metal_hold_remaining > 0u) {
        voice->metal_hold_remaining--;
        level = KR55_Q30_ONE;
    } else {
        if (voice->metal_decay_started == 0u) {
            kr55_env2_trigger(&voice->metal_slow);
            voice->metal_decay_started = 1u;
        }
        level = kr55_env2_process(&voice->metal_slow);
    }

    /* The attack ramp rises the plateau from silence; it does not feed the end
     * gate, which must see the full plateau level. */
    step = kr55_mul_q30(KR55_Q30_ONE - voice->metal_attack_q30,
                        voice->metal_attack_coef_q30);
    voice->metal_attack_q30 = (step == 0) ? KR55_Q30_ONE
        : kr55_sat_add_q30(voice->metal_attack_q30, step);
    gain = kr55_mul_q30(level, voice->metal_attack_q30);

    out = kr55_mul_q30_q31(gain, tone);
    gate = kr55_end_gate_process(&voice->gate, level);
    out = kr55_mul_q30_q31(gate, out);

    /* A closed-hat trigger closes the hardware's flip-flop and releases the
     * open VCA. The short cut ramp avoids a click; the plateau and decay keep
     * running so the two paths agree when the release finishes. */
    if (voice->cutting) {
        int32_t dec = kr55_mul_q30(voice->cut_gain_q30, voice->cut_coef_q30);

        voice->cut_gain_q30 = (dec == 0) ? 0 : voice->cut_gain_q30 - dec;
    }
    out = kr55_mul_q30_q31(voice->cut_gain_q30, out);

    if ((voice->cutting != 0) && (voice->cut_gain_q30 == 0)) {
        voice->active = 0;
    } else if ((voice->metal_hold_remaining == 0u) &&
               (voice->metal_decay_started != 0u) &&
               kr55_env2_idle(&voice->metal_slow) &&
               (voice->gate.idle != 0)) {
        voice->active = 0;
    }

    return out;
}
