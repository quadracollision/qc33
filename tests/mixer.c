#include <assert.h>
#include <math.h>

#include "mixer.h"

static bl_mix_t mixer;
static bl_mix_detail_t details[BL_MIX_SLOTS];

static void insert(unsigned effect)
{
    mixer = (bl_mix_t){.volume = 127, .pan = 64};
    for (unsigned i = 0; i < BL_MIX_SLOTS; i++)
        details[i] = (bl_mix_detail_t){0};
    mixer.fx[0] = bl_mix_insert(effect);
    details[0] = bl_mix_default(effect);
    bl_mix_reset_track(0);
}

static void run(float *left, float *right)
{
    bl_mix_plan_t plan;
    if (bl_mix_prepare(0, &mixer, details, &plan))
        bl_mix_run(0, &plan, left, right);
    assert(isfinite(*left) && isfinite(*right));
}

static float filter_rms(unsigned mode, unsigned frequency)
{
    insert(BL_MIX_FILTER);
    details[0].value[0] = mode;
    float energy = 0.0f;
    for (unsigned i = 0; i < 8192; i++) {
        float l = sinf(i * (6.2831853f * frequency / BL_RATE)) * 0.25f, r = 0.0f;
        run(&l, &r);
        assert(r == 0.0f);
        if (i >= 4096)
            energy += l * l;
    }
    return sqrtf(energy / 4096.0f);
}

int main(void)
{
    insert(BL_MIX_CRUSH);
    mixer.fx[0].amount = 2;
    for (unsigned i = 0; i < 8; i++) {
        float l = i < 2 ? 0.42f : 0.12f, r = i < 2 ? -0.42f : -0.12f;
        run(&l, &r);
        assert(l == (i < 4 ? 0.50f : 0.0f));
        assert(r == -l);
    }
    details[0].value[0] = 0;
    float l = 0.42f, r = -0.42f;
    run(&l, &r);
    assert(l == 0.42f && r == -0.42f);

    assert(filter_rms(0, 100) > 10 * filter_rms(0, 7000));
    assert(filter_rms(1, 7000) > 10 * filter_rms(1, 100));
    float pass = filter_rms(2, 1000);
    assert(pass > 5 * filter_rms(2, 100) && pass > 5 * filter_rms(2, 7000));

    insert(BL_TREMOLO);
    mixer.fx[0].amount = 127;
    l = 0.5f; r = 0.25f;
    run(&l, &r);
    assert(l == 0.5f && r == 0.25f);
    for (unsigned i = 1; i <= BL_RATE / 4; i++) {
        l = 0.5f; r = 0.25f;
        run(&l, &r);
    }
    assert(l < 0.001f && r < 0.001f);

    insert(BL_AUTO_PAN);
    mixer.fx[0].amount = 127;
    l = r = 0.5f;
    run(&l, &r);
    assert(l == 0.5f && r == 0.0f);
    for (unsigned i = 1; i <= BL_RATE / 4; i++) {
        l = r = 0.5f;
        run(&l, &r);
    }
    assert(l < 0.001f && r == 0.5f);

    insert(BL_STEREO_WIDTH);
    mixer.fx[0].amount = 64;
    l = 0.75f; r = 0.25f;
    run(&l, &r);
    assert(l == 0.75f && r == 0.25f);
    mixer.fx[0].amount = 0;
    run(&l, &r);
    assert(l == 0.5f && r == 0.5f);
}
