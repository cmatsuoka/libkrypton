/*
 * kr55_dsp.c - shared fixed-point DSP primitives for the Krypton library.
 *
 * The oscillator, the RBJ biquad and the soft-clip shaper keep the formats of
 * the shared fixed-point DSP layer. A low-pass biquad design is added because
 * only high-pass and band-pass were available before.
 *
 * New in this project:
 *   - the two-stage exponential envelope (kr55_env2),
 *   - the end gate (kr55_end_gate),
 *   - the asymmetric kick saturator (kr55_kick_saturate) and the DC blocker
 *     that removes its offset from the kick path (kr55_dc_block),
 *   - the swept sine body model (kr55_body), with the true-time-constant
 *     coefficient
 *     helper they share (kr55_one_pole_coef_us).
 *
 * All samples are Q31. Envelope values and filter coefficients are Q30,
 * because both need values slightly outside [-1, 1).
 */

#include "kr55_internal.h"

#define Q30_ONE KR55_Q30_ONE
#define Q31_ONE ((int64_t)1 << 31)

/* Phase increment for a frequency in Hz. The single rounding rule every
 * frequency setting in the library shares, so oscillator and body increments
 * cannot drift apart. */
static uint32_t hz_to_inc(uint32_t freq_hz, uint32_t sample_rate)
{
    uint64_t numerator = ((uint64_t)freq_hz << 28) + (sample_rate / 2u);

    return (uint32_t)(numerator / sample_rate);
}

/* Phase increment for a frequency in Hz. */
void kr55_osc_set_freq(struct kr55_osc *osc, uint32_t freq_hz,
                       uint32_t sample_rate)
{
    osc->inc = hz_to_inc(freq_hz, sample_rate);
}

int32_t kr55_sine_sample(const struct kr55_osc *osc)
{
    return kr55_q15_to_q31(kr55_sine_interp(osc->phase));
}

/* Envelope coefficient for a segment time in microseconds.
 *
 * coef = 1 / ((t + 100us) * 0.4 * sample_rate), in Q30. */
int32_t kr55_env_coef_us(uint32_t time_us, uint32_t sample_rate)
{
    int64_t denominator = ((int64_t)time_us + 100) * (int64_t)sample_rate;
    int64_t numerator = (int64_t)2500000 * (int64_t)Q30_ONE;
    int64_t coef = numerator / denominator;

    if (coef > (int64_t)Q30_ONE) {
        coef = Q30_ONE;
    }
    if (coef < 0) {
        coef = 0;
    }
    return (int32_t)coef;
}

/* One-pole coefficient for a literal time constant, coef = 1 - exp(-1/(tau*fs)).
 * For the voice lengths here the first-order form 1/(tau*fs) is within a
 * fraction of a cent, and it avoids exp() at setup just as the envelope helper
 * does. A zero time constant means no sweep/decay: the coefficient is unity so
 * the state reaches zero in one step. */
int32_t kr55_one_pole_coef_us(uint32_t tau_us, uint32_t sample_rate)
{
    int64_t denominator = (int64_t)tau_us * (int64_t)sample_rate;
    int64_t numerator = (int64_t)1000000 * (int64_t)Q30_ONE;
    int64_t coef;

    if (denominator <= 0) {
        return Q30_ONE;
    }

    coef = numerator / denominator;
    if (coef > (int64_t)Q30_ONE) {
        coef = Q30_ONE;
    }
    if (coef < 0) {
        coef = 0;
    }
    return (int32_t)coef;
}

/* Each output term is bounded by its own amplitude, so the fast+slow sum
 * needs the saturating add only when the two amplitudes together can
 * exceed int32 (two Q30 amplitudes of 1.0 or more each). No table entry
 * today needs it -- the closest is the closed hat's two stages summing to
 * 1.5 -- but the fits are generated data, so the per-sample add stays plain
 * behind this check instead of saturating unconditionally. */
static uint8_t env2_level_saturates(int32_t fast_amp, int32_t slow_amp)
{
    return (uint8_t)((fast_amp < 0) || (slow_amp < 0) ||
                     (((int64_t)fast_amp + (int64_t)slow_amp) >
                      (int64_t)INT32_MAX));
}

/* Re-derive level_saturates from the current amplitudes. Config paths that
 * scale the amplitudes outside set_times() (the cymbal's trim fold) must
 * call this, or the per-sample plain add could overflow once the scaled sum
 * passes int32. */
void kr55_env2_refresh_saturates(struct kr55_env2 *env)
{
    env->level_saturates = env2_level_saturates(env->fast_amp,
                                                env->slow_amp);
}

/* Two-stage exponential envelope: a fast and a slow one-pole decay summed at
 * the configured amplitudes, with a short one-pole attack ramp multiplied on
 * the output.
 *
 * The rates come from the shared microsecond helper, so a time constant is a
 * fit parameter in microseconds rather than a per-sample exp() call. Never
 * call exp() in the audio path. */
void kr55_env2_set_times(struct kr55_env2 *env,
                         uint32_t fast_us, uint32_t slow_us,
                         int32_t fast_amp_q30, int32_t slow_amp_q30,
                         uint32_t sample_rate)
{
    env->fast_coef = kr55_env_coef_us(fast_us, sample_rate);
    env->slow_coef = kr55_env_coef_us(slow_us, sample_rate);
    env->fast_amp = fast_amp_q30;
    env->slow_amp = slow_amp_q30;

    /* When both stages share a rate their two decay states are identical at
     * every sample, so the sum collapses to a single state at the combined
     * amplitude. Folding the slow amplitude into the fast term here lets the
     * existing zero-slow-amplitude path skip the slow decay and output
     * multiply; the sum differs only by the rounding of the two separate
     * products (about 1 LSB of output).
     *
     * The folded fast_amp can reach INT32_MAX (just under 2.0 in Q30), and
     * after trigger the decay states start at their amplitudes and only
     * shrink, so each multiply below pairs a value of at most INT32_MAX with
     * a coefficient of at most Q30_ONE: the product stays in int64 and shifts
     * back down to at most INT32_MAX. The same holds for the level times the
     * attack ramp, so kr55_mul_q30_unsat stays in range -- revisit if the
     * amplitude bound ever grows. */
    if ((slow_amp_q30 != 0) && (env->fast_coef == env->slow_coef)) {
        env->fast_amp = kr55_sat_add_q30(env->fast_amp, env->slow_amp);
        env->slow_amp = 0;
    }

    env->level_saturates = env2_level_saturates(env->fast_amp,
                                                env->slow_amp);

    env->fast = 0;
    env->slow = 0;
    env->attack = 0;
    env->attack_coef = Q30_ONE;
    env->level = 0;
}

/* Attack ramp rate: a true one-pole time constant via the literal helper, so
 * attack_us of 0 (or an unset rate) is an immediate ramp. */
void kr55_env2_set_attack(struct kr55_env2 *env, uint32_t attack_us,
                          uint32_t sample_rate)
{
    if (attack_us == 0u) {
        env->attack_coef = Q30_ONE;
        return;
    }
    env->attack_coef = kr55_one_pole_coef_us(attack_us, sample_rate);
}

void kr55_env2_trigger(struct kr55_env2 *env)
{
    /* Each term starts already scaled by its amplitude, so the output is the
     * plain sum of the two states and no per-sample amplitude multiply is
     * needed. The attack ramp restarts from zero; the end-gate input
     * (kr55_env2_level) is not affected by the ramp. */
    env->fast = env->fast_amp;
    env->slow = env->slow_amp;
    env->attack = 0;
    env->level = kr55_sat_add_q30(env->fast_amp, env->slow_amp);
}

int32_t kr55_env2_process(struct kr55_env2 *env)
{
    int32_t dec;
    int32_t fast_term;
    int32_t slow_term;
    int32_t level;

    /* One-pole decay toward zero: value -= value * coef. The state x rate
     * product stays in int64_t inside the non-saturating multiply. Once the product rounds
     * to zero the tail is far below audibility, so the decay snaps to zero
     * instead of stalling there; kr55_env2_idle() relies on this. */
    dec = kr55_mul_q30_unsat(env->fast, env->fast_coef);
    env->fast = (dec == 0) ? 0 : env->fast - dec;
    fast_term = env->fast;

    /* A zero slow amplitude is a single-stage envelope (the metallic and hat
     * VCAs): the slow state stays zero, so skip its decay entirely. */
    if (env->slow_amp != 0) {
        dec = kr55_mul_q30_unsat(env->slow, env->slow_coef);
        env->slow = (dec == 0) ? 0 : env->slow - dec;
        slow_term = env->slow;
    } else {
        slow_term = 0;
    }

    /* The attack ramp climbs toward unity; once the increment rounds away the
     * ramp is done and pins to exact unity so it cannot linger below. Once it
     * reaches unity it never moves again, so the tail skips the recurrence.
     * The increment cannot carry the state past unity, so the add is plain. */
    if (env->attack != Q30_ONE) {
        dec = kr55_mul_q30_unsat(Q30_ONE - env->attack, env->attack_coef);
        env->attack = (dec == 0) ? Q30_ONE : env->attack + dec;
    }

    /* The sum can reach 2.0 in Q30; only the voices whose amplitudes can
     * overflow int32 need the saturating add. The un-ramped level is cached
     * for the end gates. */
    if (env->level_saturates != 0) {
        level = kr55_sat_add_q30(fast_term, slow_term);
    } else {
        level = fast_term + slow_term;
    }
    env->level = level;

    /* A finished attack is exactly unity, so multiplying the level by it is
     * the identity (and a full 64-bit multiply). Return the level directly. */
    if (env->attack == Q30_ONE) {
        return level;
    }
    return kr55_mul_q30_unsat(level, env->attack);
}

/* Pre-attack envelope level (fast + slow), the input end gates and idle logic
 * see, so a voice is not judged "silent" during its own attack. It was computed
 * by the last kr55_env2_process() call. */
int32_t kr55_env2_level(const struct kr55_env2 *env)
{
    return env->level;
}

uint8_t kr55_env2_idle(const struct kr55_env2 *env)
{
    return (uint8_t)((env->fast == 0) && (env->slow == 0));
}

/* Phase increment for the current pitch-sweep state, interpolated between the
 * start and end increments. */
static uint32_t body_inc(const struct kr55_body *body)
{
    int64_t span;

    if (body->pitch == 0) {
        return body->inc_end +
               (uint32_t)(((int64_t)body->inc_overshoot *
                           (int64_t)body->overshoot) >> 30);
    }
    span = (int64_t)body->inc_start - (int64_t)body->inc_end;

    return (uint32_t)((int64_t)body->inc_end + ((span * body->pitch) >> 30) +
                      (((int64_t)body->inc_overshoot *
                        (int64_t)body->overshoot) >> 30));
}

void kr55_body_init(struct kr55_body *body,
                    uint32_t f_start_hz, uint32_t f_end_hz,
                    uint32_t pitch_us,
                    uint32_t fast_us, uint32_t slow_us,
                    int32_t fast_amp_q30, int32_t slow_amp_q30,
                    uint32_t attack_us, uint32_t sample_rate)
{
    body->osc.phase = 0;
    body->start_phase = 0;
    body->inc_end = hz_to_inc(f_end_hz, sample_rate);

    if (pitch_us == 0u) {
        /* No sweep: pin the start increment to the settled one. */
        body->inc_start = body->inc_end;
        body->pitch = 0;
        body->pitch_coef = 0;
    } else {
        body->inc_start = hz_to_inc(f_start_hz, sample_rate);
        body->pitch = 0;
        body->pitch_coef = kr55_one_pole_coef_us(pitch_us, sample_rate);
    }
    kr55_env2_set_times(&body->env, fast_us, slow_us,
                        fast_amp_q30, slow_amp_q30, sample_rate);
    kr55_env2_set_attack(&body->env, attack_us, sample_rate);
    body->sub_osc.phase = 0;
    body->sub_gain_q16 = 0;
    body->sub_ratio_q16 = 0;
    body->bend_len = 0;
    body->bend_pos = 0;
    body->bend_value = 0;
    body->bend_step = 0;
    body->bend_accel = 0;
    body->bend_step0 = 0;
    body->inc_overshoot = 0;
    body->overshoot = 0;
    body->overshoot_coef = 0;
}

void kr55_body_set_start_phase(struct kr55_body *body, uint32_t phase)
{
    body->start_phase = phase & KR55_PHASE_MASK;
}

void kr55_body_set_sub(struct kr55_body *body, int32_t gain_q16,
                       int32_t ratio_q16)
{
    body->sub_gain_q16 = gain_q16;
    body->sub_ratio_q16 = ratio_q16;
}

void kr55_body_set_bend(struct kr55_body *body, uint32_t bend_us,
                        uint32_t sample_rate)
{
    body->bend_len = (uint32_t)(((uint64_t)bend_us * (uint64_t)sample_rate) /
                                1000000u);
    body->bend_pos = 0;
    if (body->bend_len == 0u) {
        body->bend_len = 0u;
        body->bend_value = 0;
        body->bend_step = 0;
        body->bend_accel = 0;
        body->bend_step0 = 0;
    } else {
        /* The quadratic glide is
         *   inc = inc_end + span * (len^2 - pos^2) / len^2.
         * Keep that numerator in Q32 and step it with the constant second
         * difference 2*span/len^2, so the per-sample divide disappears. */
        int64_t span = (int64_t)body->inc_start - (int64_t)body->inc_end;
        int64_t den = (int64_t)body->bend_len * (int64_t)body->bend_len;
        int64_t one = (int64_t)1 << 32;

        body->bend_value = span * one;
        body->bend_step = (span * one) / den;
        body->bend_accel = ((span * 2) * one) / den;
        body->bend_step0 = body->bend_step;
    }
}

void kr55_body_set_overshoot(struct kr55_body *body, uint32_t hz,
                             uint32_t tau_us, uint32_t sample_rate)
{
    if ((hz == 0u) || (tau_us == 0u)) {
        body->inc_overshoot = 0;
        body->overshoot_coef = 0;
        return;
    }
    body->inc_overshoot = hz_to_inc(hz, sample_rate);
    body->overshoot_coef = kr55_one_pole_coef_us(tau_us, sample_rate);
}

void kr55_body_trigger(struct kr55_body *body)
{
    body->osc.phase = body->start_phase;
    body->sub_osc.phase = 0;
    body->bend_pos = 0;
    if (body->bend_len != 0u) {
        int64_t span = (int64_t)body->inc_start - (int64_t)body->inc_end;

        body->bend_value = span * ((int64_t)1 << 32);
        body->bend_step = body->bend_step0;
    }
    body->pitch = Q30_ONE;
    body->overshoot = Q30_ONE;
    kr55_env2_trigger(&body->env);
}

/* Quadratic bend: inc = end + (start-end)*(1 - (pos/len)^2), i.e. the
 * frequency holds near the start and then drops faster. The numerator is
 * advanced with the constant second difference computed at set_bend time. */
static uint32_t body_bend_inc(struct kr55_body *body)
{
    int64_t value;

    if ((body->bend_len == 0u) || (body->bend_pos >= body->bend_len)) {
        return body->inc_end;
    }
    value = body->bend_value;
    body->bend_value -= body->bend_step;
    body->bend_step += body->bend_accel;
    return (uint32_t)((int64_t)body->inc_end + (value >> 32));
}

int32_t kr55_body_process(struct kr55_body *body)
{
    uint32_t inc;
    int32_t sine = kr55_q15_to_q31(kr55_sine_interp(body->osc.phase));
    int32_t env = kr55_env2_process(&body->env);
    int32_t dec;

    if (body->bend_len != 0u) {
        inc = body_bend_inc(body);
        if (body->bend_pos < body->bend_len) {
            body->bend_pos++;
        }
    } else {
        inc = body_inc(body);
    }

    /* Optional sub-octave at half the swept pitch, mixed before the envelope
     * so it follows the same decay. The gain is zero for every body voice
     * except the tom-tom, so this block is skipped elsewhere. */
    if (body->sub_gain_q16 != 0) {
        int32_t sub = kr55_q15_to_q31(kr55_sine_interp(body->sub_osc.phase));
        uint32_t sub_inc = (uint32_t)(((int64_t)inc *
                                       (int64_t)body->sub_ratio_q16) >> 16);

        sub = kr55_sat_i64_to_i32(kr55_mul_q31_gain(sub,
                                                    body->sub_gain_q16));
        sine = kr55_sat_i64_to_i32((int64_t)sine + (int64_t)sub);
        body->sub_osc.phase = (body->sub_osc.phase + sub_inc)
                            & KR55_PHASE_MASK;
    }

    body->osc.phase = (body->osc.phase + inc) & KR55_PHASE_MASK;

    /* Advance the pitch one-pole toward the settled frequency. The product is
     * widened inside the non-saturating multiply, and a tail that rounds to zero snaps shut
     * so the sweep finishes exactly. A zero rate or a settled sweep means no
     * more work. */
    if ((body->bend_len == 0u) && (body->pitch != 0) &&
        (body->pitch_coef != 0)) {
        dec = kr55_mul_q30_unsat(body->pitch, body->pitch_coef);
        body->pitch = (dec == 0) ? 0 : body->pitch - dec;
    }

    /* The optional strike overshoot decays on its own short time constant. */
    if ((body->overshoot != 0) && (body->overshoot_coef != 0)) {
        dec = kr55_mul_q30_unsat(body->overshoot, body->overshoot_coef);
        body->overshoot = (dec == 0) ? 0 : body->overshoot - dec;
    }

    return kr55_mul_q30_q31(env, sine);
}

uint8_t kr55_body_idle(const struct kr55_body *body)
{
    return kr55_env2_idle(&body->env);
}

/* End gate: open to unity while the input level is above the threshold, then
 * close through the release one-pole and idle the voice. Once the level is
 * below the audibility floor the gate snaps closed: the remaining envelope
 * tail is too quiet to hear, so the voice should stop rendering it. */
#define KR55_END_GATE_FLOOR_Q30 (Q30_ONE / 1000)   /* -60 dB */

void kr55_end_gate_init(struct kr55_end_gate *gate, int32_t threshold_q30,
                        uint32_t release_us, uint32_t sample_rate)
{
    gate->threshold_q30 = threshold_q30;
    gate->release_coef = kr55_env_coef_us(release_us, sample_rate);
    gate->value = 0;
    gate->idle = 1;
    gate->opened = 0;
}

void kr55_end_gate_reset(struct kr55_end_gate *gate)
{
    gate->value = 0;
    gate->idle = 1;
    gate->opened = 0;
}

int32_t kr55_end_gate_process(struct kr55_end_gate *gate, int32_t level_q30)
{
    int32_t dec;
    int32_t level = kr55_abs_i32(level_q30);

    if ((level >= gate->threshold_q30) &&
        (level >= KR55_END_GATE_FLOOR_Q30)) {
        gate->value = Q30_ONE;
        gate->idle = 0;
        gate->opened = 1;
        return gate->value;
    }

    if (gate->opened && (level < KR55_END_GATE_FLOOR_Q30)) {
        gate->value = 0;
        gate->idle = 1;
        return 0;
    }

    if (gate->idle) {
        return 0;
    }

    /* The one-pole tail stops progressing once the product rounds to zero;
     * snap to closed so the voice actually idles. */
    dec = kr55_mul_q30_unsat(gate->value, gate->release_coef);
    gate->value = (dec == 0) ? 0 : gate->value - dec;
    if (gate->value == 0) {
        gate->idle = 1;
    }
    return gate->value;
}

/* Turn a frequency into a table phase for the coefficient calculators. */
static uint32_t filter_phase(uint32_t freq_hz, uint32_t sample_rate)
{
    return hz_to_inc(freq_hz, sample_rate) & KR55_PHASE_MASK;
}

/* The RBJ designs share all of their trigonometry and their two normalising
 * divisions; only the numerator shape changes between low-pass, high-pass and
 * band-pass. Compute the common terms once here. */
static void biquad_common(uint32_t freq_hz, uint32_t res_q88,
                          uint32_t sample_rate,
                          int32_t *cos30_out, int32_t *alpha_out,
                          int32_t *k_out, int32_t *c_out)
{
    uint32_t phase = filter_phase(freq_hz, sample_rate);
    int32_t sin30 = (int32_t)kr55_sine_interp(phase) * 32768;
    int32_t cos30 = (int32_t)kr55_sine_interp(
        (phase + 0x04000000u) & KR55_PHASE_MASK) * 32768;
    int64_t alpha = ((int64_t)sin30 * 128) / (int64_t)res_q88;
    int64_t k = ((int64_t)Q30_ONE * Q30_ONE) / ((int64_t)Q30_ONE + alpha);

    *cos30_out = cos30;
    *alpha_out = (int32_t)alpha;
    *k_out = (int32_t)k;
    *c_out = kr55_mul_q30(cos30, (int32_t)k);
}

void kr55_biquad_clear(struct kr55_biquad *filter)
{
    filter->x1 = 0;
    filter->x2 = 0;
    filter->y1 = 0;
    filter->y2 = 0;
}

/* High-pass and low-pass share the RBJ denominator and differ only in the
 * sign of the numerator's cos term, so one helper builds both. */
static void biquad_set_lp_hp_coeffs(struct kr55_biquad *filter,
                                    uint32_t freq_hz,
                                    uint32_t sample_rate,
                                    int highpass)
{
    const uint32_t q88 = 181u; /* 1/sqrt(2), rounded to Q8.8 */
    int32_t cos30;
    int32_t alpha;
    int32_t k;
    int32_t c;
    int32_t half_sum;
    int32_t b0;

    biquad_common(freq_hz, q88, sample_rate, &cos30, &alpha, &k, &c);
    half_sum = (int32_t)(((int64_t)Q30_ONE
                          + (highpass ? (int64_t)cos30 : -(int64_t)cos30))
                         / 2);
    b0 = kr55_mul_q30(half_sum, k);

    filter->b0 = b0;
    filter->b1 = (int32_t)((highpass ? -2LL : 2LL) * b0);
    filter->b2 = b0;
    filter->a1 = (int32_t)(-2LL * c);
    filter->a2 = kr55_mul_q30(Q30_ONE - alpha, k);
}

/* Compute high-pass coefficients without touching the filter state, so a
 * run-time frequency change does not reset the filter memory. */
void kr55_biquad_set_highpass_coeffs(struct kr55_biquad *filter,
                                     uint32_t freq_hz,
                                     uint32_t sample_rate)
{
    biquad_set_lp_hp_coeffs(filter, freq_hz, sample_rate, 1);
}

void kr55_biquad_set_highpass(struct kr55_biquad *filter,
                              uint32_t freq_hz,
                              uint32_t sample_rate)
{
    kr55_biquad_set_highpass_coeffs(filter, freq_hz, sample_rate);
    kr55_biquad_clear(filter);
}

/* Compute band-pass coefficients without touching the filter state. */
void kr55_biquad_set_bandpass_coeffs(struct kr55_biquad *filter,
                                     uint32_t freq_hz,
                                     uint32_t res_q88,
                                     uint32_t sample_rate)
{
    int32_t cos30;
    int32_t alpha;
    int32_t k;
    int32_t c;
    int32_t qa;
    int32_t b0;

    /* A zero resonance would divide by zero below. */
    if (res_q88 == 0u) {
        res_q88 = 1u;
    }

    biquad_common(freq_hz, res_q88, sample_rate, &cos30, &alpha, &k, &c);
    qa = (int32_t)(((int64_t)res_q88 * alpha) / 256);
    b0 = kr55_mul_q30(qa, k);

    filter->b0 = b0;
    filter->b1 = 0;
    filter->b2 = -b0;
    filter->a1 = (int32_t)(-2LL * c);
    filter->a2 = kr55_mul_q30(Q30_ONE - alpha, k);
}

void kr55_biquad_set_bandpass(struct kr55_biquad *filter,
                              uint32_t freq_hz,
                              uint32_t res_q88,
                              uint32_t sample_rate)
{
    kr55_biquad_set_bandpass_coeffs(filter, freq_hz, res_q88, sample_rate);
    kr55_biquad_clear(filter);
}

/* Low-pass design, new in this project. The RBJ low-pass numerator is
 * (1 - cos)/2 for b0 and b2 and (1 - cos) for b1. */
void kr55_biquad_set_lowpass_coeffs(struct kr55_biquad *filter,
                                    uint32_t freq_hz,
                                    uint32_t sample_rate)
{
    biquad_set_lp_hp_coeffs(filter, freq_hz, sample_rate, 0);
}

void kr55_biquad_set_lowpass(struct kr55_biquad *filter,
                             uint32_t freq_hz,
                             uint32_t sample_rate)
{
    kr55_biquad_set_lowpass_coeffs(filter, freq_hz, sample_rate);
    kr55_biquad_clear(filter);
}

int32_t kr55_biquad_process(struct kr55_biquad *filter, int32_t sample_q31)
{
    int64_t acc = 0;

    acc += ((int64_t)filter->b0 * sample_q31) >> 30;
    if (filter->b1 != 0) {
        acc += ((int64_t)filter->b1 * filter->x1) >> 30;
    }
    acc += ((int64_t)filter->b2 * filter->x2) >> 30;
    acc -= ((int64_t)filter->a1 * filter->y1) >> 30;
    acc -= ((int64_t)filter->a2 * filter->y2) >> 30;

    filter->x2 = filter->x1;
    filter->x1 = sample_q31;
    filter->y2 = filter->y1;
    filter->y1 = kr55_sat_i64_to_i32(acc);

    return filter->y1;
}

void kr55_biquad_scale(struct kr55_biquad *filter, int32_t gain_q16)
{
    filter->b0 = (int32_t)(((int64_t)filter->b0 * gain_q16) >> 16);
    filter->b1 = (int32_t)(((int64_t)filter->b1 * gain_q16) >> 16);
    filter->b2 = (int32_t)(((int64_t)filter->b2 * gain_q16) >> 16);
}

/* Read one entry of the soft-clip curve. Only the non-negative half is stored;
 * entry 127 is the exact negation of entry 128, and indices below that are
 * never reached by the magnitude-only lookup. */
static int32_t softclip_at(uint32_t index)
{
    if (index < KR55_SOFTCLIP_HALF_SIZE) {
        return -kr55_softclip_half[0];
    }
    return kr55_softclip_half[index - KR55_SOFTCLIP_HALF_SIZE];
}

/* Soft clip over [-3, 3], with the table's /10 scaling undone.
 *
 * The curve is evaluated on |x| and the sign applied to the result, so the
 * transfer is exactly odd: the stored table mirrors by negation, but
 * interpolating the signed input directly drifts fractions of a table step
 * on the negative side. The result is Q31 and may exceed 1.0 (up to +/-10),
 * so it is returned as int64_t. */
int64_t kr55_softclip_q31(int64_t sample_q31)
{
    const int64_t limit = 3 * Q31_ONE;
    int64_t magnitude;
    int64_t pos_q;
    int64_t value;
    uint32_t u;
    int32_t pos;
    uint32_t frac;
    int32_t v0;
    int32_t v1;
    int negative;

    if (sample_q31 >= limit) {
        return (int64_t)INT32_MAX * 10;
    }
    if (sample_q31 <= -limit) {
        return -(int64_t)INT32_MAX * 10;
    }

    /* u = |x|/3 in unsigned Q31, rounded half away from zero. It is a
     * magnitude, so it needs uint32_t: just below the limit it reaches 2^31
     * (and 2^31+1 after rounding), which int32_t cannot hold. */
    magnitude = (sample_q31 < 0) ? -sample_q31 : sample_q31;
    negative = (sample_q31 < 0);
    u = (uint32_t)((magnitude * 715827883LL + (1LL << 30)) >> 31);

    pos_q = (u + Q31_ONE) * (KR55_SOFTCLIP_TABLE_SIZE - 1);
    pos = (int32_t)(pos_q >> 32);
    frac = (uint32_t)(pos_q & 0xFFFFFFFFu);

    if (pos >= KR55_SOFTCLIP_TABLE_SIZE - 1) {
        value = (int64_t)softclip_at(KR55_SOFTCLIP_TABLE_SIZE - 1) * 10;
        return negative ? -value : value;
    }

    v0 = softclip_at((uint32_t)pos);
    v1 = softclip_at((uint32_t)pos + 1u);
    value = (int64_t)v0 + (((int64_t)(v1 - v0) * (int64_t)frac) >> 32);
    value *= 10;

    return negative ? -value : value;
}

/* Asymmetric kick saturator: y = x + (a * x^2) >> 31 in Q31 units.
 *
 * a is about 0.195 in Q30. The squared term is even, so the second harmonic
 * of a sine input sits at a/2, about 9.8 % at full envelope, which with the
 * body gain lands on the measured kick. The squared term also adds a DC
 * offset, which the kick voice removes with its DC blocker. */
#define KR55_KICK_SAT_Q30 ((int32_t)(((int64_t)200 * Q30_ONE) / 1024))

int32_t kr55_kick_saturate(int32_t sample_q31)
{
    int64_t square = ((int64_t)sample_q31 * (int64_t)sample_q31) >> 31;
    int64_t even = (square * (int64_t)KR55_KICK_SAT_Q30) >> 30;
    int64_t out = (int64_t)sample_q31 + even;

    return kr55_sat_i64_to_i32(out);
}

/* DC blocker: the input minus a one-pole low-pass that tracks its low end.
 *
 * The kick saturator biases its output upward (the even x^2 term), so the
 * kick voice removes that offset with one of these at a ~20 Hz corner. The
 * rate is omega = 2*pi*cutoff/sample_rate in Q30, the same first-order rate
 * kr55_one_pole_coef_us() produces for tau = 1/(2*pi*cutoff), so setting the
 * corner needs no exp() call and no float. The tracker's multiply is widened
 * and the output saturates once, like the rest of the shapers. */

/* 2*pi scaled by 1e6, rounded down. */
#define KR55_TWO_PI_SCALED ((int64_t)6283185LL)

void kr55_dc_block_init(struct kr55_dc_block *dc, uint32_t cutoff_hz,
                        uint32_t sample_rate)
{
    int64_t omega;

    /* A DC-blocker corner only makes sense well below the Nyquist rate;
     * clamp before the fixed-point conversion. */
    if (cutoff_hz > sample_rate / 8u) {
        cutoff_hz = sample_rate / 8u;
    }
    if (cutoff_hz == 0u) {
        cutoff_hz = 1u;
    }

    /* omega = 2*pi*cutoff/sample_rate in Q30, keeping 20 fractional bits
     * through the 1e6 scaling so a low corner like 20 Hz survives. */
    omega = (KR55_TWO_PI_SCALED * (int64_t)cutoff_hz) << 20;
    omega /= 1000000LL;
    omega <<= 10;
    omega /= (int64_t)sample_rate;

    if (omega > (int64_t)KR55_Q30_ONE) {
        omega = KR55_Q30_ONE;
    }
    dc->rate = (int32_t)omega;
    dc->state = 0;
}

void kr55_dc_block_reset(struct kr55_dc_block *dc)
{
    dc->state = 0;
}

int32_t kr55_dc_block_process(struct kr55_dc_block *dc, int32_t sample_q31)
{
    int64_t diff = (int64_t)sample_q31 - (int64_t)dc->state;
    int64_t step = (diff * (int64_t)dc->rate) >> 30;

    if (step == 0) {
        /* Whatever is left of the offset rounds away: engage the input
         * directly so the output lands exactly at zero (the same snap the
         * envelopes use to end their tails). */
        dc->state = sample_q31;
        return 0;
    }

    dc->state = kr55_sat_i64_to_i32((int64_t)dc->state + step);
    return kr55_sat_i64_to_i32(diff - step);
}

/* One-pole low-pass coefficient in Q30 for a corner at cutoff_hz:
 * a = 1 - exp(-x), x = 2*pi*cutoff/sample_rate, computed by repeated
 * squaring. The corner is clamped to a quarter of the sample rate so
 * x/256 is under 0.0062 and the short series for exp(-x/256) is accurate to
 * better than a part per million; eight squarings then bring it back to
 * exp(-x) without the intermediate powers overflowing. Setup only: no exp()
 * and no libm in the library. */
static int32_t one_pole_lp_coef_q30(uint32_t cutoff_hz, uint32_t sample_rate)
{
    const int64_t two_pi_q30 = 6746518852LL; /* round(2*pi * 2^30) */
    uint32_t limit = sample_rate / 4u;
    int64_t x;
    int64_t r;
    int64_t r2;
    int64_t r3;
    int64_t e;
    unsigned int i;

    if (cutoff_hz > limit) {
        cutoff_hz = limit;
    }
    x = (two_pi_q30 * (int64_t)cutoff_hz) / (int64_t)sample_rate;

    /* exp(-x/256) for a small argument: 1 - r + r^2/2 - r^3/6 + r^4/24. */
    r = x >> 8;
    r2 = (r * r) >> 30;
    r3 = (r2 * r) >> 30;
    e = (int64_t)Q30_ONE - r + r2 / 2 - r3 / 6 + (((r3 * r) >> 30) / 24);

    for (i = 0; i < 8u; i++) {
        e = (e * e) >> 30;
    }

    return (int32_t)((int64_t)Q30_ONE - e);
}

void kr55_one_pole_init(struct kr55_one_pole *lp, uint32_t cutoff_hz,
                        uint32_t sample_rate)
{
    lp->coef = one_pole_lp_coef_q30(cutoff_hz, sample_rate);
    lp->state = 0;
}

void kr55_one_pole_reset(struct kr55_one_pole *lp)
{
    lp->state = 0;
}

int32_t kr55_one_pole_process(struct kr55_one_pole *lp, int32_t sample_q31)
{
    int64_t diff = (int64_t)sample_q31 - (int64_t)lp->state;
    int64_t step = (diff * (int64_t)lp->coef) >> 30;

    if (step == 0) {
        /* The remaining difference rounds away: take the input so the state
         * cannot stick just below it. */
        lp->state = sample_q31;
        return lp->state;
    }

    lp->state = kr55_sat_i64_to_i32((int64_t)lp->state + step);
    return lp->state;
}
