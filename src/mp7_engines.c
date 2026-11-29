/*
 * mp7_engines.c - the five sound generators of the Mini Pops library.
 *
 * Each engine is a small state machine that consumes its fixed parameter
 * constants from mp7_voice.c, so nothing in the audio path is configurable
 * at run time.
 *
 * All samples are Q31. Envelope values and filter coefficients are Q30,
 * because both need values slightly outside [-1, 1) (the attack target is
 * 10/9 and biquad b1/a1 reach about -2.0 at low frequencies). Products that
 * cross formats go through 64-bit intermediates.
 */

#include "mp7_internal.h"

#define Q30_ONE POPS_Q30_ONE
#define Q31_ONE ((int64_t)1 << 31)
#define PHASE_MASK 0x0FFFFFFFu

/* Attack reaches 1.0 by overshooting to 10/9; decay overshoots to -1/9. */
#define ENV_ATTACK_TARGET ((int32_t)(((int64_t)10 * Q30_ONE) / 9))
#define ENV_DECAY_TARGET (-(Q30_ONE / 9))
#define ENV_HOLD_TARGET Q30_ONE

/* 0.15 in Q30, the small pre-click's level of the Quijada's short envelope.
 *
 * The reference rattle's paired clicks differ about 8:1 - the small one
 * leads the strike at 8-25% of its level - so the short envelope, which the
 * comparator fires first through the lower threshold, scales down by this
 * much and the pair reads as a pre-click and the strike. */
#define Q30_SMALL_CLICK ((int32_t)(((int64_t)3 * Q30_ONE) / 20))

/* Quijada knock level, Q16, and its one-pole's shift.
 *
 * The reference rattle's click is a struck contact, not a pure tone: around
 * the 2961 Hz body it carries a broadband knock that reaches the fifth
 * harmonic's band and a little beyond. The knock is white noise low-passed
 * with a one-pole and then differentiated, which makes the arithmetic
 * equivalent of a band-pass around 2-6 kHz with the tilt the reference
 * knock shows. */
#define QUIJADA_KNOCK_Q16        49152  /* 0.75, the knock level */
#define QUIJADA_KNOCK_LP_SHIFT       2  /* one-pole at about 1.9 kHz */

/* The comparator's next threshold pair.
 *
 * The reference rattle's pair reads as a small pre-click ~2 ms after the
 * clock's trough (clock -0.95) and the strike ~13 ms after it (clock
 * +0.42), so the lower threshold draws around -0.95 and the upper around
 * +0.42, each with a small jitter; the jitter keeps the exact crossing
 * sample, and with it the pair's spacing, from locking dead flat. The
 * short envelope, fired first, carries the pre-click at its small level. */
void mp7_quijada_next_thresholds(int32_t *low, int32_t *high, uint32_t *prng)
{
    uint32_t r1 = pops_prng_next(prng);
    uint32_t r2 = pops_prng_next(prng);

    *low = -9532 * (POPS_Q30_ONE / 10000) + (pops_abs_i32((int32_t)r1) / 64);
    *high = 42 * (POPS_Q30_ONE / 100) + (pops_abs_i32((int32_t)r2) / 32);
}

/* Guiro body mix: each tooth excites the resonator with a fixed one-sample
 * tick the way the reference scrape does, plus a whisper of the low-passed
 * noise bed for scrape texture.
 *
 * The reference's strokes are machine-regular: its per-tooth peak spread is
 * 0.3% and the floor between strokes sits 75 dB below the peaks. Two things
 * made the render uneven and were removed: a loud noise bed (its random
 * amplitude rode every burst) and a free-running 4544 Hz tone, whose phase
 * rotated 3/4 cycle per tooth against the ring - the tone now restarts with
 * the tooth, so every stroke re-excites coherently. The strike enters the
 * high-pass and band-pass as the tick's first difference, so the resonator
 * shapes the click instead of a raw spike landing next to its first lobe
 * (a two-sample spike added after the filters read as a glitch ahead of
 * the ring); the 50 us tooth envelope keeps that first lobe the largest,
 * the way the reference sample's decay starts at full amplitude. The
 * noise bed rings only during the tooth, gated by the same envelope: a
 * continuous bed filled the gaps between strokes with uncorrelated noise
 * while the sample's frame energy is stroke-locked at every band
 * (acf at the tooth rate 0.8 from 400 Hz through 16 kHz), which read as
 * a patchy low-frequency cutoff in the spectrogram. The levels were
 * fitted to the SR-95 guiro recording over 0.7-16 kHz. */
#define GUIRO_TICK_Q31        1073741824   /* 0.5, the per-tooth excitation */
#define GUIRO_NOISE_IN_Q16       1966  /* 0.03, the whisper bed */
#define GUIRO_TONE_IN_Q16      19660  /* 0.30, the tone's chain input level */
#define GUIRO_TICK_IN_Q16       65536  /* 1.00, the strike's chain input level */
#define GUIRO_SCRAPE_LP_SHIFT 1

/* Phase increment for a frequency in Hz. */
void pops_osc_set_freq(struct pops_osc *osc, uint32_t freq_hz, uint32_t sample_rate)
{
    uint64_t numerator = ((uint64_t)freq_hz << 28) + (sample_rate / 2u);

    osc->inc = (uint32_t)(numerator / sample_rate);
}

int32_t pops_sine_sample(const struct pops_osc *osc)
{
    return pops_q15_to_q31(pops_sine_interp(osc->phase));
}

/* Envelope coefficient for a segment time in microseconds.
 *
 * coef = 1 / ((t + 100us) * 0.4 * sample_rate), in Q30. */
int32_t pops_env_coef_us(uint32_t time_us, uint32_t sample_rate)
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

void pops_env_trigger(struct pops_env *env)
{
    env->value = 0;
    env->target = ENV_ATTACK_TARGET;
    env->coef = env->attack_coef;
    env->stage = POPS_ENV_ATTACK;
    env->attack_to_hold = 0;
}

void pops_env_trigger_hold(struct pops_env *env)
{
    env->value = 0;
    env->target = ENV_ATTACK_TARGET;
    env->coef = env->attack_coef;
    env->stage = POPS_ENV_ATTACK;
    env->attack_to_hold = 1;
}

void pops_env_release(struct pops_env *env, int32_t release_coef)
{
    env->target = ENV_DECAY_TARGET;
    env->coef = release_coef;
    env->stage = POPS_ENV_RELEASE;
    env->attack_to_hold = 0;
}

int32_t pops_env_process(struct pops_env *env)
{
    int32_t diff;

    if (env->stage == POPS_ENV_IDLE) {
        return 0;
    }

    diff = env->target - env->value;
    env->value = pops_sat_add_q30(env->value, pops_mul_q30(diff, env->coef));

    if (env->stage == POPS_ENV_ATTACK) {
        if (env->value >= Q30_ONE) {
            env->value = Q30_ONE;
            if (env->attack_to_hold) {
                env->target = ENV_HOLD_TARGET;
                env->coef = 0;
                env->stage = POPS_ENV_HOLD;
            } else {
                env->target = ENV_DECAY_TARGET;
                env->coef = env->decay_coef;
                env->stage = POPS_ENV_DECAY;
            }
        }
    } else if ((env->stage == POPS_ENV_DECAY) ||
               (env->stage == POPS_ENV_RELEASE)) {
        if (env->value <= 0) {
            env->value = 0;
            env->stage = POPS_ENV_IDLE;
            return 0;
        }
    }

    return pops_clamp_i32(env->value, 0, Q30_ONE);
}

/* Turn a frequency into a table phase for the coefficient calculators. */
static uint32_t filter_phase(uint32_t freq_hz, uint32_t sample_rate)
{
    uint64_t numerator = ((uint64_t)freq_hz << 28) + (sample_rate / 2u);

    return (uint32_t)(numerator / sample_rate) & 0x0FFFFFFFu;
}

static void biquad_clear(struct pops_biquad *filter)
{
    filter->x1 = 0;
    filter->x2 = 0;
    filter->y1 = 0;
    filter->y2 = 0;
}

/* Compute high-pass coefficients without touching the filter state, so a
 * run-time frequency change does not reset the filter memory. */
void pops_biquad_set_highpass_coeffs(struct pops_biquad *filter,
                                    uint32_t freq_hz,
                                    uint32_t sample_rate)
{
    const int32_t q88 = 181; /* 1/sqrt(2), rounded to Q8.8 */
    uint32_t phase = filter_phase(freq_hz, sample_rate);
    int32_t sin30 = (int32_t)pops_sine_interp(phase) * 32768;
    int32_t cos30 = (int32_t)pops_sine_interp(
        (phase + 0x04000000u) & PHASE_MASK) * 32768;
    int64_t alpha = ((int64_t)sin30 * 128) / q88;
    int64_t k;
    int32_t half_sum;
    int32_t b0;
    int32_t c;

    k = ((int64_t)Q30_ONE * Q30_ONE) / ((int64_t)Q30_ONE + alpha);
    half_sum = (int32_t)(((int64_t)Q30_ONE + cos30) / 2);
    b0 = pops_mul_q30(half_sum, (int32_t)k);
    c = pops_mul_q30(cos30, (int32_t)k);

    filter->b0 = b0;
    filter->b1 = (int32_t)(-2LL * b0);
    filter->b2 = b0;
    filter->a1 = (int32_t)(-2LL * c);
    filter->a2 = pops_mul_q30(Q30_ONE - (int32_t)alpha, (int32_t)k);
}

void pops_biquad_set_highpass(struct pops_biquad *filter,
                               uint32_t freq_hz,
                               uint32_t sample_rate)
{
    pops_biquad_set_highpass_coeffs(filter, freq_hz, sample_rate);
    biquad_clear(filter);
}

/* Compute band-pass coefficients without touching the filter state. */
void pops_biquad_set_bandpass_coeffs(struct pops_biquad *filter,
                                      uint32_t freq_hz,
                                      uint32_t res_q88,
                                      uint32_t sample_rate)
{
    uint32_t phase = filter_phase(freq_hz, sample_rate);
    int32_t sin30 = (int32_t)pops_sine_interp(phase) * 32768;
    int32_t cos30 = (int32_t)pops_sine_interp(
        (phase + 0x04000000u) & PHASE_MASK) * 32768;
    int64_t alpha;
    int64_t k;
    int32_t qa;
    int32_t b0;
    int32_t c;

    /* A zero resonance would divide by zero below. Clamp it to the smallest
     * representable Q (1/256), which is far below the 0.2 minimum of the
     * panel range anyway. */
    if (res_q88 == 0u) {
        res_q88 = 1u;
    }

    alpha = ((int64_t)sin30 * 128) / (int64_t)res_q88;
    k = ((int64_t)Q30_ONE * Q30_ONE) / ((int64_t)Q30_ONE + alpha);
    qa = (int32_t)(((int64_t)res_q88 * alpha) / 256);
    b0 = pops_mul_q30(qa, (int32_t)k);
    c = pops_mul_q30(cos30, (int32_t)k);

    filter->b0 = b0;
    filter->b1 = 0;
    filter->b2 = -b0;
    filter->a1 = (int32_t)(-2LL * c);
    filter->a2 = pops_mul_q30(Q30_ONE - (int32_t)alpha, (int32_t)k);
}

void pops_biquad_set_bandpass(struct pops_biquad *filter,
                               uint32_t freq_hz,
                               uint32_t res_q88,
                               uint32_t sample_rate)
{
    pops_biquad_set_bandpass_coeffs(filter, freq_hz, res_q88, sample_rate);
    biquad_clear(filter);
}

int32_t pops_biquad_process(struct pops_biquad *filter, int32_t sample_q31)
{
    int64_t acc = 0;

    acc += ((int64_t)filter->b0 * sample_q31) >> 30;
    /* The band-pass has no middle term: its b1 is zero, so the product is
     * zero and the term is skipped rather than computed. The test is on the
     * coefficient itself, so it holds for any filter that has one. */
    if (filter->b1 != 0) {
        acc += ((int64_t)filter->b1 * filter->x1) >> 30;
    }
    acc += ((int64_t)filter->b2 * filter->x2) >> 30;
    acc -= ((int64_t)filter->a1 * filter->y1) >> 30;
    acc -= ((int64_t)filter->a2 * filter->y2) >> 30;

    filter->x2 = filter->x1;
    filter->x1 = sample_q31;
    filter->y2 = filter->y1;
    filter->y1 = pops_sat_i64_to_i32(acc);

    return filter->y1;
}

/* Soft clip over [-3, 3], with the table's /10 scaling undone.
 *
 * The result is Q31 and may exceed 1.0 (up to +/-10), so it is returned as
 * int64_t. */
int64_t pops_softclip_q31(int64_t sample_q31)
{
    const int64_t limit = 3 * Q31_ONE;
    int64_t u;
    int64_t pos_q;
    int32_t pos;
    uint32_t frac;
    int32_t v0;
    int32_t v1;
    int64_t value;

    if (sample_q31 >= limit) {
        return (int64_t)INT32_MAX * 10;
    }
    if (sample_q31 <= -limit) {
        return -(int64_t)INT32_MAX * 10;
    }

    u = (sample_q31 * 715827883LL) >> 31;
    if (u >= Q31_ONE) {
        return (int64_t)INT32_MAX * 10;
    }
    if (u <= -Q31_ONE) {
        return -(int64_t)INT32_MAX * 10;
    }

    pos_q = (u + Q31_ONE) * (POPS_SOFTCLIP_TABLE_SIZE - 1);
    pos = (int32_t)(pos_q >> 32);
    frac = (uint32_t)(pos_q & 0xFFFFFFFFu);

    if (pos >= POPS_SOFTCLIP_TABLE_SIZE - 1) {
        return (int64_t)pops_softclip[POPS_SOFTCLIP_TABLE_SIZE - 1] * 10;
    }

    v0 = pops_softclip[pos];
    v1 = pops_softclip[pos + 1];
    value = (int64_t)v0 + (((int64_t)(v1 - v0) * (int64_t)frac) >> 32);

    return value * 10;
}

static int32_t next_sine(struct pops_osc *osc)
{
    int32_t sample = pops_sine_sample(osc);

    osc->phase = (osc->phase + osc->inc) & PHASE_MASK;
    return sample;
}

static int64_t engine_sine_ad(struct mp7_voice *voice)
{
    int32_t env = pops_env_process(&voice->amp_env);
    int32_t sine = next_sine(&voice->body_osc);
    int64_t out;

    if (voice->amp_env.stage == POPS_ENV_IDLE) {
        voice->active = 0;
    }

    out = pops_mul_q30_q31(env, sine);

    /* The two Bongos carry the half-level trim. The trim is a shift:
     * halving is a multiply by 32768 and a shift by 16, which is an
     * arithmetic shift by one. */
    if ((voice->instr == POPS_INSTR_SMALL_BONGO) ||
        (voice->instr == POPS_INSTR_LARGE_BONGO)) {
        out >>= 1;
    }

    return out;
}

static int64_t engine_dual_tone(struct mp7_voice *voice)
{
    int32_t env1 = pops_env_process(&voice->amp_env);
    int32_t env2 = pops_env_process(&voice->aux_env);
    int32_t tone1 = next_sine(&voice->body_osc);
    int32_t tone2 = next_sine(&voice->aux_osc);
    int64_t out = pops_mul_q30_q31(env1, tone1);

    /* Level2 scales the second tone only (algorithm page, dual-tone
     * engine). It is a Q16 gain, so unity is the identity. */
    out += pops_mul_q31_gain(pops_mul_q30_q31(env2, tone2), voice->level2_q16);

    if ((voice->amp_env.stage == POPS_ENV_IDLE) &&
        (voice->aux_env.stage == POPS_ENV_IDLE)) {
        voice->active = 0;
    }

    /* The Cowbell carries the half-level trim, as a shift. */
    if (voice->instr == POPS_INSTR_COWBELL) {
        out >>= 1;
    }

    return out;
}

static int64_t engine_noise(struct mp7_voice *voice)
{
    int32_t amp = pops_env_process(&voice->amp_env);
    int32_t tone_env = pops_env_process(&voice->aux_env);
    int32_t noise = (int32_t)pops_prng_next(&voice->prng);
    int32_t noise_scaled = pops_mul_q31_q30(noise, Q30_ONE / 100);
    int32_t input = noise_scaled;
    int32_t filtered;
    int32_t pre;
    int64_t clipped;
    int32_t tone;

    /* The slow tail of the voice: the reference recordings fade like
     * two envelopes in sum, a body that follows the main decay and a
     * much longer tail, so the tail is mixed in at its fixed level
     * ahead of the filter and the clip. A voice with a zero tail gain
     * keeps the single-envelope shape exactly. */
    if (voice->tail_gain_q16 != 0) {
        int32_t tail = pops_env_process(&voice->tail_env);

        amp = pops_sat_add_q30(amp, pops_sat_i64_to_i32(
                   ((int64_t)tail * voice->tail_gain_q16) >> 16));
    }

    if ((voice->tick_q30 > 0) && (tone_env > 0)) {
        /* The tone envelope and the tick depth are both Q30, so their
         * product needs a shift of 29 to land in Q31, where it is summed
         * with the filter input. */
        tone = pops_sat_i64_to_i32(((int64_t)tone_env * (int64_t)voice->tick_q30) >> 29);
        input = pops_sat_i64_to_i32((int64_t)input + (int64_t)tone);
    }

    filtered = pops_biquad_process(&voice->highpass, input);
    filtered = pops_biquad_process(&voice->bandpass, filtered);

    pre = pops_mul_q30_q31(amp, filtered);

    /* filtered is scaled by 1/100, so the 0.1 ahead of the soft clip
     * becomes a *10 here. */
    clipped = pops_softclip_q31((int64_t)pre * 10);

    if ((voice->amp_env.stage == POPS_ENV_IDLE) &&
        (voice->aux_env.stage == POPS_ENV_IDLE) &&
        (voice->tail_env.stage == POPS_ENV_IDLE)) {
        voice->active = 0;
    }
    return clipped;
}

static int64_t engine_guiro(struct mp7_voice *voice)
{
    int32_t amp;
    int32_t rate;
    int32_t body_env;
    int32_t body;
    int32_t body_sine;

    if (!voice->active) {
        return 0;
    }

    amp = pops_env_process(&voice->amp_env);
    rate = next_sine(&voice->aux_osc);

    if ((rate > 0) && (voice->last_rate <= 0)) {
        pops_env_trigger(&voice->body_env);
        voice->guiro_tick = GUIRO_TICK_Q31;
        /* The tone's phase restarts with every tooth: the reference's
         * strokes are machine-regular (its per-tooth peak spread is 0.3%),
         * which only a re-excited, phase-locked tooth reads as; a
         * free-running 4544 Hz tone rotated 3/4 cycle per tooth against
         * the ring and made every burst's level different. */
        voice->body_osc.phase = 0;
    }
    voice->last_rate = rate;

    body_env = pops_env_process(&voice->body_env);
    body_sine = next_sine(&voice->body_osc);
    {
        int32_t n = (int32_t)pops_prng_next(&voice->prng);
        int32_t strike_tick = voice->guiro_tick;
        voice->guiro_tick = 0;
        /* The strike is the tick's first difference with the antipode
         * trailing: the tooth opens with the resonator's first excursion at
         * full amplitude - one spike, the way the reference stroke opens -
         * and the antipode follows one sample later for the broadband skirt.
         * With the antipode leading instead, the resonator's first excursion
         * split into two half-lobes and the attack read as an M. */
        int32_t strike = voice->guiro_d1 - strike_tick;
        voice->guiro_d1 = strike_tick;
        /* The tone rides the scrape's chain: the tooth's 4544 Hz burst and
         * the strike into the same high-pass and band-pass, so the burst's
         * skirt is swept up above 2 kHz like the reference scrape is. */
        int32_t input = pops_sat_add_q31(
            pops_sat_i64_to_i32(((int64_t)strike * GUIRO_TICK_IN_Q16) >> 16),
            pops_sat_add_q31(
                pops_sat_i64_to_i32(
                    ((int64_t)voice->guiro_lp * GUIRO_NOISE_IN_Q16 *
                     body_env) >> 46),
                pops_sat_i64_to_i32(
                    ((int64_t)pops_mul_q30_q31(
                        body_env, body_sine) * GUIRO_TONE_IN_Q16) >> 16)));
        voice->guiro_lp += (int32_t)(((int64_t)n - (int64_t)voice->guiro_lp) >>
                                     GUIRO_SCRAPE_LP_SHIFT);
        int32_t high = pops_biquad_process(&voice->highpass, input);
        body = pops_biquad_process(&voice->bandpass, high);
    }

    if (voice->amp_env.stage == POPS_ENV_IDLE) {
        voice->active = 0;
        return 0;
    }
    /* Output trim. The scratch is built from one-sample impulse-like teeth,
     * so the resonators pass only a small fraction of the excitation and
     * the raw voice peaks around a fifth of full scale, well below the sine
     * voices. The trim lifts it to the same range as the other voices so
     * the panel's 0.5 Additional Volume fader no longer buries it in a mix.
     *
     * The trim is a factor of four, and it is applied as a multiply: an
     * arithmetic left shift is not used because the body may be negative
     * and shifting a negative signed value is undefined. The multiply is
     * on the int64_t result, because the trimmed voice leaves the Q31
     * range and the mixer works on the wider value. */
    return (int64_t)pops_mul_q30_q31(amp, body) * 4;
}

static int64_t engine_quijada(struct mp7_voice *voice)
{
    int32_t amp = pops_env_process(&voice->amp_env);
    int32_t clock = next_sine(&voice->aux_osc);
    int32_t clock_q30 = clock >> 1;
    int32_t long_env;
    int32_t short_env;
    int32_t secondary;
    int32_t body;
    int32_t body_sine;

    /* The slow tail: the rattle of the reference keeps clicking long
     * after the body envelope has ended, so the tail envelope is mixed
     * into the click gate at its fixed level and the comparator keeps
     * firing into it. A zero tail gain keeps the single-envelope shape. */
    if (voice->tail_gain_q16 != 0) {
        int32_t tail = pops_env_process(&voice->tail_env);

        amp = pops_sat_add_q30(amp, pops_sat_i64_to_i32(
                   ((int64_t)tail * voice->tail_gain_q16) >> 16));
    }

    if ((voice->prev_clock <= voice->threshold_lo) &&
        (clock_q30 > voice->threshold_lo)) {
        /* Crossing up through the low threshold fires the small pre-click,
         * then the pair is re-drawn for the next cycle. If the drawn strike
         * threshold is already behind the clock here, the strike for this
         * cycle has been passed and is spent. */
        pops_env_trigger(&voice->short_env);
        mp7_quijada_next_thresholds(&voice->threshold_lo, &voice->threshold_hi,
                                    &voice->prng);
        if (voice->threshold_hi <= clock_q30) {
            voice->threshold_hi = INT32_MAX;
        }
    }
    if ((voice->prev_clock <= voice->threshold_hi) &&
        (clock_q30 > voice->threshold_hi)) {
        /* Crossing up through the high threshold fires the strike. */
        pops_env_trigger(&voice->long_env);
    }
    voice->prev_clock = clock_q30;

    long_env = pops_env_process(&voice->long_env);
    short_env = pops_env_process(&voice->short_env);
    /* The reference rattle shows two trains: every clock cycle one full
     * click, preceded by a small one at 8-25% of its level. The short
     * envelope fires first (through the lower threshold) and carries the
     * small one, so the pair reads as a pre-click and the strike instead of
     * two similar bumps. */
    secondary = pops_sat_add_q30(long_env, pops_mul_q30(short_env, Q30_SMALL_CLICK));

    body_sine = next_sine(&voice->body_osc);
    /* The knock: low-passed white noise, differentiated once, at its fixed
     * level, so every click carries the struck-contact body the reference
     * rattle has around the body tone. */
    {
        int32_t n = (int32_t)pops_prng_next(&voice->prng);
        voice->knock_lp += (int32_t)(((int64_t)n - (int64_t)voice->knock_lp) >>
                                     QUIJADA_KNOCK_LP_SHIFT);
        int32_t knock = pops_sat_i64_to_i32(
            (((int64_t)voice->knock_lp - (int64_t)voice->knock_prev) *
             QUIJADA_KNOCK_Q16) >> 16);
        voice->knock_prev = voice->knock_lp;
        body = pops_mul_q30_q31(amp, pops_sat_add_q31(body_sine, knock));
    }

    /* The body oscillator is parked while both secondary envelopes are
     * idle. */
    if ((voice->long_env.stage == POPS_ENV_IDLE) &&
        (voice->short_env.stage == POPS_ENV_IDLE)) {
        voice->body_osc.phase = 0;
    }

    if ((voice->amp_env.stage == POPS_ENV_IDLE) &&
        (voice->tail_env.stage == POPS_ENV_IDLE)) {
        voice->active = 0;
    }
    return ((int64_t)body * (int64_t)secondary) >> 30;
}

int64_t mp7_engine_process(struct mp7_voice *voice)
{
    switch (voice->engine) {
    case MP7_ENGINE_SINE_AD:
        return engine_sine_ad(voice);
    case MP7_ENGINE_DUAL_TONE:
        return engine_dual_tone(voice);
    case MP7_ENGINE_NOISE:
        return engine_noise(voice);
    case MP7_ENGINE_GUIRO:
        return engine_guiro(voice);
    case MP7_ENGINE_QUIJADA:
        return engine_quijada(voice);
    default:
        return 0;
    }
}
