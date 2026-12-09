#include "blacklang_drums.h"

/* The pitches are pad addresses, repeated in each octave. */
enum { BL_DRUM_PADS = 12, BL_DRUM_RATE = 16000 };
_Static_assert(sizeof bl_drum_offsets / sizeof bl_drum_offsets[0] ==
               (BL_SOURCES - BL_STUDIO_KIT) * BL_DRUM_PADS + 1, "factory kit layout");

static const char *const bl_drum_pads[BL_SOURCES - BL_STUDIO_KIT][BL_DRUM_PADS] = {
    {"Kick", "Snare 3", "Snare", "Splash", "Alt snare", "Low tom", "Closed hat", "Mid tom", "Splash 2", "High tom", "Open hat", "Ride"},
    {"Kick", "Rim", "Snare", "Hi bongo", "Accent", "Low conga", "Closed hat", "Lo bongo", "Guiro", "Hi bongo", "Metal hat", "Bell"},
    {"Sub kick", "Tick", "Snare", "Clap", "Alt snare", "Low tom", "Closed hat", "Mid tom", "Shaker", "High tom", "Open hat", "Ride"},
    {"Kick", "Stick", "Snare", "Clap", "Alt snare", "Low tom", "Closed hat", "Mid tom", "Cabasa", "High tom", "Open hat", "Bell"},
    {"Kick", "Block", "Snare", "Clave", "Alt snare", "Tom", "Closed hat", "Bongo", "Short cym", "Tom", "Open hat", "Long cym"},
    {"Kick", "Rim", "Snare", "Clap", "Timbale", "Low tom", "Closed hat", "Mid tom", "Conga", "High tom", "Open hat", "Ride"},
};

static int bl_drum_tuning(unsigned source, unsigned note)
{
    static const int8_t offsets[BL_SOURCES - BL_STUDIO_KIT][BL_DRUM_PADS] = {
        [BL_ANALOG_KIT - BL_STUDIO_KIT] = {[9] = 4},
        [BL_METAL_KIT - BL_STUDIO_KIT] = {[4] = -3, [9] = 5},
    };
    return clamp((int)(note / BL_DRUM_PADS) * 12 + offsets[source - BL_STUDIO_KIT][note % BL_DRUM_PADS], 0, 127);
}

static const uint8_t *bl_drum_sample(unsigned source, unsigned note, uint32_t *frames)
{
    unsigned pad = (source - BL_STUDIO_KIT) * BL_DRUM_PADS + note % BL_DRUM_PADS;
    *frames = bl_drum_offsets[pad + 1] - bl_drum_offsets[pad];
    return bl_drum_pcm + bl_drum_offsets[pad];
}
