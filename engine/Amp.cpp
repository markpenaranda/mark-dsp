#include "Amp.h"

namespace mdsp
{
// Set from measurements (harmonic level, band balance, matched loudness), not yet by ear.
// makeupDb levels the models at their default knobs; the "levels" test guards it.
static const ToneStackParts scooped { 250e3, 250e3, 10e3, 100e3, 250e-12, 100e-9, 47e-9 };
static const ToneStackParts forward { 250e3, 500e3, 25e3, 56e3, 330e-12, 47e-9, 22e-9 };
static const ToneStackParts modern  { 250e3, 1e6, 25e3, 39e3, 330e-12, 33e-9, 22e-9 };

static const ToneStackParts deep    { 250e3, 1e6, 25e3, 82e3, 220e-12, 100e-9, 100e-9 };

static const AmpVoice voices[3][3] = {
    {
        { 2, { { { 6, 12, 14000, 1.5f, 0.25f }, { 16, 25, 12000, 1.4f, 0.30f } } },
          34, 1800, 6, 1, scooped, 13, -2, 0.25f, 3200, 85, -4.4f },
        { 3, { { { 11, 20, 12000, 1.6f, 0.45f }, { 23, 45, 9500, 1.45f, 0.55f }, { 5, 40, 9000, 1.3f, 0.4f } } },
          36, 1500, 4, 1, forward, 10, 4, 0.55f, 2800, 95, -15.5f },
        { 3, { { { 13, 60, 13000, 1.5f, 0.4f }, { 24, 110, 11000, 1.35f, 0.5f }, { 9, 60, 10000, 1.25f, 0.4f } } },
          36, 2200, 7, 3, forward, 8, 5, 0.6f, 3600, 105, -15.7f },
    },
    {
        { 2, { { { 6, 30, 14000, 1.3f, 0.1f }, { 14, 45, 13000, 1.2f, 0.15f } } },
          34, 2500, 3, 1, scooped, 13, -2, 0.1f, 3500, 75, -7.4f },
        { 3, { { { 14, 90, 11000, 1.4f, 0.2f }, { 27, 160, 9000, 1.3f, 0.25f }, { 13, 60, 6500, 1.2f, 0.2f } } },
          38, 1800, 4, 3, modern, 8, 0, 0.25f, 3300, 95, -12.9f },
        { 4, { { { 15, 130, 10500, 1.35f, 0.12f }, { 28, 190, 7500, 1.3f, 0.15f }, { 18, 90, 6500, 1.2f, 0.15f }, { 9, 45, 6000, 1.15f, 0.1f } } },
          40, 1600, 3, 4, modern, 8, -2, 0.12f, 3000, 95, -11.4f },
    },
    {
        { 2, { { { 4, 8, 15000, 1.4f, 0.08f }, { 12, 10, 14000, 1.3f, 0.10f } } },
          30, 2400, 5, 1, deep, 12, -4, 0.12f, 2600, 62, 0, 24 },
        { 3, { { { 7, 8, 9000, 1.6f, 0.2f }, { 17, 12, 6500, 1.5f, 0.25f }, { 3, 10, 6000, 1.35f, 0.2f } } },
          32, 1400, 2, 1, deep, 10, 1, 0.4f, 2000, 70, -9.0f, 26 },
        { 3, { { { 14, 70, 9000, 1.5f, 0.2f }, { 24, 120, 6500, 1.35f, 0.25f }, { 9, 60, 5000, 1.25f, 0.2f } } },
          36, 1500, 3, 3, forward, 7, -1, 0.25f, 2200, 66, -11.4f, 24, 190, 17 },
    },
};

const AmpVoice& ampVoice (int rig, int model) { return voices[std::clamp (rig, 0, 2)][(size_t) std::clamp (model, 0, 2)]; }
} // namespace mdsp
