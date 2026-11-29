/* Short, textured flyby for the game's low-rate audio mixer.
 * Filtered noise supplies the body; a quiet, descending tone gives it
 * direction without turning it into a sustained electronic whistle. */
#include <math.h>
#include "impact_synth.h"
#include "synth_kit.h"

/* One-pole coefficient, with a conservative sample-rate-relative limit. */
static float flyby_coeff(float hz, int rate)
{
    hz = fminf(hz, 0.38f * rate);
    return 1.0f - expf(-2.0f * SYNTH_PI * hz / rate);
}

static float flyby_lp(float *state, float sample, float coeff)
{
    *state += coeff * (sample - *state);
    return *state;
}

void Flyby_Render(unsigned seed, int rate, float *out, int frames)
{
    if (!out || rate <= 0 || frames <= 0) return;

    rng_t r = rng_seed(seed);
    const float pass = rng_range(&r, 0.012f, 0.019f);
    const float rise = rng_range(&r, 0.006f, 0.009f);
    const float fall = rng_range(&r, 0.025f, 0.037f);
    const float sweep = rng_range(&r, 0.009f, 0.014f);
    const float pitch_hi = rng_range(&r, 1250.0f, 1650.0f);
    const float pitch_lo = pitch_hi * rng_range(&r, 0.61f, 0.76f);
    float phase = rng_range(&r, 0, 2 * SYNTH_PI);
    const float tone_gain = rng_range(&r, 0.025f, 0.045f);

    const float body_hp = flyby_coeff(280.0f, rate);
    const float body_open = flyby_coeff(rng_range(&r, 2200.0f, 2700.0f), rate);
    const float body_closed = flyby_coeff(rng_range(&r, 1000.0f, 1450.0f), rate);
    const float edge_hp = flyby_coeff(1200.0f, rate);
    const float edge_lp = flyby_coeff(3100.0f, rate);
    float body_dc = 0, body_a = 0, body_b = 0;
    float edge_dc = 0, edge_a = 0, edge_b = 0;
    const float duration = (frames - 1) / (float)rate;
    const float fade = fminf(0.006f, duration * 0.25f);

    for (int n = 0; n < frames; ++n)
    {
        const float t = n / (float)rate;
        const float d = t - pass;
        const float shift = 0.5f * (1.0f - tanhf(d / sweep));
        const float width = d < 0 ? rise : fall;
        const float u = d / width;
        float env = expf(-u * u) * (1.0f - expf(-t / 0.0018f));

        /* End at zero even when the caller supplies a short buffer. */
        if (fade > 0 && duration - t < fade)
        {
            const float x = fmaxf(0.0f, (duration - t) / fade);
            env *= x * x * (3.0f - 2.0f * x);
        }
        if (n == frames - 1) env = 0;

        /* Broad, darkening noise instead of several beating oscillators. */
        const float a = body_closed + (body_open - body_closed) * shift;
        const float noise = rng_noise(&r);
        const float body_in = noise - flyby_lp(&body_dc, noise, body_hp);
        const float body_mid = flyby_lp(&body_a, body_in, a);
        const float body = flyby_lp(&body_b, body_mid, a);

        /* A brief, softer upper-mid edge, not a continuous layer of hiss. */
        const float edge_in = noise - flyby_lp(&edge_dc, noise, edge_hp);
        const float edge_mid = flyby_lp(&edge_a, edge_in, edge_lp);
        const float edge = flyby_lp(&edge_b, edge_mid, edge_lp);
        const float v = d / 0.010f;
        const float edge_env = expf(-v * v);

        const float freq = fminf(pitch_lo + (pitch_hi - pitch_lo) * shift,
                                 0.35f * rate);
        phase += 2.0f * SYNTH_PI * freq / rate;
        if (phase >= 2.0f * SYNTH_PI) phase -= 2.0f * SYNTH_PI;
        const float tone = tone_gain * sinf(phase) * edge_env;

        const float sample = 1.30f * body + 0.25f * edge * edge_env + tone;
        /* Keep this contribution below the documented 0.6 mixer knee.
         * Other sounds already in out[] remain untouched. */
        out[n] += env * (0.55f * tanhf(sample / 0.55f));
    }
}
