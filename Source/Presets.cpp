#include "Presets.h"
#include <cstring>

namespace dl
{
namespace
{
    struct Row { int model; float tune, decay, tone, snap, a, b, drive, level, pan, sendD, sendR; };
    struct MasterRow { float swing, duck, drive, low, comp; int dlyTime; float dlyFb, dlyTone, dlyRet, revSize, revRet; };
    struct Kit { const char* name; std::array<Row, kNumVoices> v; MasterRow m; };

    // Order: Kick, Snare, Clap, Rim, CH, OH, Shaker, LowTom, MidTom, HighTom, Bell, Perc
    const std::array<Kit, 9>& kits()
    {
        static const std::array<Kit, 9> k {{
            { "Drumalog Init", {{
                { 1,  0.0f, 0.5f,  0.8f,  0.5f,  0.6f,  0.4f,  0.2f,    0.0f,  0.0f,  0.0f, 0.0f },
                { 3,  0.0f, 0.45f, 0.55f, 0.6f,  0.55f, 0.35f, 0.1f,  -3.0f,  0.0f,  0.0f, 0.1f },
                { 3,  0.0f, 0.4f,  0.45f, 0.6f,  0.5f,  0.55f, 0.05f, -3.0f,  0.05f, 0.0f, 0.15f },
                { 0,  0.0f, 0.35f, 0.35f, 0.4f,  0.55f, 0.35f, 0.0f,  -6.0f, -0.15f, 0.0f, 0.0f },
                { 0,  0.0f, 0.45f, 0.6f,  0.4f,  0.7f,  0.25f, 0.0f,  -6.0f,  0.1f,  0.0f, 0.0f },
                { 0,  0.0f, 0.5f,  0.6f,  0.3f,  0.7f,  0.25f, 0.0f,  -8.0f,  0.1f,  0.0f, 0.05f },
                { 0,  0.0f, 0.3f,  0.55f, 0.55f, 0.35f, 0.25f, 0.0f,  -9.0f, -0.25f, 0.0f, 0.0f },
                { 0,  0.0f, 0.5f,  0.55f, 0.3f,  0.3f,  0.25f, 0.05f, -4.0f, -0.3f,  0.0f, 0.1f },
                { 0,  0.0f, 0.45f, 0.55f, 0.3f,  0.3f,  0.25f, 0.05f, -4.0f,  0.0f,  0.0f, 0.1f },
                { 0,  0.0f, 0.4f,  0.55f, 0.3f,  0.3f,  0.25f, 0.05f, -4.0f,  0.3f,  0.0f, 0.1f },
                { 0,  0.0f, 0.3f,  0.45f, 0.3f,  0.5f,  0.4f,  0.0f,  -9.0f,  0.2f,  0.0f, 0.0f },
                { 1,  0.0f, 0.35f, 0.45f, 0.4f,  0.5f,  0.3f,  0.1f,  -8.0f, -0.2f,  0.0f, 0.0f } }},
              { 50.0f, 0.0f, 0.25f, 0.3f, 0.3f, 5, 0.5f, 0.45f, 0.6f, 0.55f, 0.5f } },

            { "Dub Techno", {{
                { 3, -2.0f, 0.64f, 0.42f, 0.15f, 0.42f, 0.45f, 0.15f,  0.0f,  0.0f,  0.0f, 0.0f },
                { 3, -1.0f, 0.5f,  0.35f, 0.45f, 0.6f,  0.2f,  0.05f, -6.0f,  0.0f,  0.25f, 0.3f },
                { 3,  0.0f, 0.55f, 0.3f,  0.5f,  0.6f,  0.75f, 0.0f,  -6.0f,  0.1f,  0.35f, 0.45f },
                { 0, -3.0f, 0.4f,  0.3f,  0.3f,  0.45f, 0.3f,  0.1f,  -5.0f, -0.2f,  0.7f, 0.35f },
                { 1,  0.0f, 0.3f,  0.45f, 0.25f, 0.4f,  0.2f,  0.0f,  -9.0f,  0.15f, 0.1f, 0.1f },
                { 1, -1.0f, 0.45f, 0.4f,  0.2f,  0.4f,  0.2f,  0.0f, -11.0f,  0.15f, 0.2f, 0.25f },
                { 0, -2.0f, 0.35f, 0.4f,  0.45f, 0.5f,  0.2f,  0.0f, -12.0f, -0.35f, 0.15f, 0.2f },
                { 0, -2.0f, 0.65f, 0.4f,  0.15f, 0.25f, 0.15f, 0.05f, -5.0f, -0.3f,  0.4f, 0.3f },
                { 0, -2.0f, 0.6f,  0.4f,  0.15f, 0.25f, 0.15f, 0.05f, -5.0f,  0.0f,  0.4f, 0.3f },
                { 0, -2.0f, 0.55f, 0.4f,  0.15f, 0.25f, 0.15f, 0.05f, -5.0f,  0.3f,  0.4f, 0.3f },
                { 1, -5.0f, 0.45f, 0.35f, 0.15f, 0.5f,  0.6f,  0.0f, -10.0f,  0.25f, 0.6f, 0.4f },
                { 1, -7.0f, 0.4f,  0.3f,  0.25f, 0.2f,  0.4f,  0.05f,-10.0f, -0.25f, 0.6f, 0.4f } }},
              { 54.0f, 0.25f, 0.35f, 0.45f, 0.35f, 5, 0.72f, 0.3f, 0.7f, 0.8f, 0.6f } },

            { "Acid Techno", {{
                { 1,  0.0f, 0.45f, 0.85f, 0.6f,  0.65f, 0.35f, 0.4f,   0.0f,  0.0f,  0.0f, 0.0f },
                { 3,  1.0f, 0.4f,  0.65f, 0.7f,  0.5f,  0.4f,  0.25f, -3.0f,  0.0f,  0.0f, 0.1f },
                { 3,  0.0f, 0.4f,  0.55f, 0.7f,  0.45f, 0.5f,  0.2f,  -3.0f,  0.05f, 0.1f, 0.15f },
                { 0,  0.0f, 0.3f,  0.45f, 0.5f,  0.5f,  0.6f,  0.1f,  -7.0f, -0.15f, 0.2f, 0.0f },
                { 2,  0.0f, 0.3f,  0.7f,  0.5f,  0.8f,  0.35f, 0.15f, -6.0f,  0.1f,  0.0f, 0.0f },
                { 2,  0.0f, 0.38f, 0.7f,  0.4f,  0.8f,  0.35f, 0.15f, -8.0f,  0.1f,  0.0f, 0.05f },
                { 2,  0.0f, 0.25f, 0.65f, 0.6f,  0.3f,  0.3f,  0.0f, -10.0f, -0.25f, 0.0f, 0.0f },
                { 1,  0.0f, 0.45f, 0.6f,  0.4f,  0.35f, 0.3f,  0.2f,  -5.0f, -0.3f,  0.1f, 0.1f },
                { 1,  0.0f, 0.4f,  0.6f,  0.4f,  0.35f, 0.3f,  0.2f,  -5.0f,  0.0f,  0.1f, 0.1f },
                { 1,  0.0f, 0.35f, 0.6f,  0.4f,  0.35f, 0.3f,  0.2f,  -5.0f,  0.3f,  0.1f, 0.1f },
                { 0,  0.0f, 0.25f, 0.5f,  0.4f,  0.5f,  0.3f,  0.2f, -10.0f,  0.2f,  0.2f, 0.0f },
                { 2,  0.0f, 0.3f,  0.35f, 0.75f, 0.15f, 0.3f,  0.3f,  -7.0f, -0.2f,  0.3f, 0.05f } }},
              { 52.0f, 0.15f, 0.45f, 0.35f, 0.5f, 4, 0.45f, 0.55f, 0.45f, 0.4f, 0.35f } },

            { "Psytrance", {{
                { 2,  3.0f, 0.45f, 0.85f, 0.6f,  0.7f,  0.3f,  0.35f,  0.0f,  0.0f,  0.0f, 0.0f },
                { 3,  2.0f, 0.35f, 0.7f,  0.65f, 0.4f,  0.3f,  0.15f, -4.0f,  0.0f,  0.0f, 0.15f },
                { 3,  1.0f, 0.35f, 0.6f,  0.7f,  0.4f,  0.4f,  0.1f,  -4.0f,  0.05f, 0.0f, 0.2f },
                { 1,  0.0f, 0.3f,  0.5f,  0.4f,  0.5f,  0.3f,  0.0f,  -8.0f, -0.2f,  0.25f, 0.1f },
                { 0,  2.0f, 0.22f, 0.75f, 0.5f,  0.75f, 0.3f,  0.05f, -6.0f,  0.15f, 0.0f, 0.0f },
                { 0,  2.0f, 0.3f,  0.75f, 0.4f,  0.75f, 0.3f,  0.05f, -7.0f,  0.1f,  0.0f, 0.1f },
                { 2,  1.0f, 0.22f, 0.7f,  0.65f, 0.25f, 0.3f,  0.0f, -11.0f, -0.3f,  0.0f, 0.0f },
                { 2,  0.0f, 0.45f, 0.6f,  0.4f,  0.6f,  0.4f,  0.1f,  -6.0f, -0.35f, 0.3f, 0.2f },
                { 2,  0.0f, 0.4f,  0.6f,  0.4f,  0.6f,  0.4f,  0.1f,  -6.0f,  0.0f,  0.3f, 0.2f },
                { 2,  0.0f, 0.35f, 0.6f,  0.4f,  0.6f,  0.4f,  0.1f,  -6.0f,  0.35f, 0.3f, 0.2f },
                { 2,  3.0f, 0.3f,  0.6f,  0.3f,  0.6f,  0.5f,  0.0f, -11.0f,  0.25f, 0.4f, 0.2f },
                { 0,  5.0f, 0.3f,  0.5f,  0.4f,  0.8f,  0.25f, 0.1f,  -9.0f, -0.2f,  0.5f, 0.25f } }},
              { 50.0f, 0.45f, 0.3f, 0.35f, 0.4f, 1, 0.45f, 0.5f, 0.5f, 0.5f, 0.4f } },

            { "Goa", {{
                { 4,  2.0f, 0.5f,  0.8f,  0.5f,  0.65f, 0.4f,  0.3f,   0.0f,  0.0f,  0.0f, 0.0f },
                { 3,  1.0f, 0.45f, 0.6f,  0.6f,  0.55f, 0.4f,  0.1f,  -4.0f,  0.0f,  0.1f, 0.25f },
                { 3,  0.0f, 0.5f,  0.5f,  0.6f,  0.6f,  0.6f,  0.05f, -4.0f,  0.05f, 0.1f, 0.35f },
                { 1,  2.0f, 0.3f,  0.45f, 0.4f,  0.5f,  0.2f,  0.0f,  -8.0f, -0.2f,  0.4f, 0.2f },
                { 2,  0.0f, 0.25f, 0.65f, 0.45f, 0.7f,  0.35f, 0.0f,  -7.0f,  0.15f, 0.0f, 0.05f },
                { 2,  0.0f, 0.38f, 0.65f, 0.35f, 0.7f,  0.35f, 0.0f,  -8.0f,  0.15f, 0.1f, 0.1f },
                { 1,  0.0f, 0.3f,  0.6f,  0.5f,  0.3f,  0.3f,  0.0f, -10.0f, -0.3f,  0.0f, 0.1f },
                { 2,  0.0f, 0.5f,  0.55f, 0.35f, 0.5f,  0.35f, 0.05f, -5.0f, -0.35f, 0.3f, 0.3f },
                { 2,  0.0f, 0.45f, 0.55f, 0.35f, 0.5f,  0.35f, 0.05f, -5.0f,  0.0f,  0.3f, 0.3f },
                { 2,  0.0f, 0.4f,  0.55f, 0.35f, 0.5f,  0.35f, 0.05f, -5.0f,  0.35f, 0.3f, 0.3f },
                { 2,  0.0f, 0.4f,  0.55f, 0.3f,  0.4f,  0.6f,  0.0f, -10.0f,  0.3f,  0.45f, 0.35f },
                { 1,  0.0f, 0.35f, 0.55f, 0.6f,  0.4f,  0.3f,  0.1f,  -8.0f, -0.25f, 0.45f, 0.3f } }},
              { 50.0f, 0.35f, 0.3f, 0.3f, 0.35f, 5, 0.55f, 0.55f, 0.55f, 0.65f, 0.5f } },

            { "808 Classic", {{
                { 0,  0.0f, 0.55f, 0.55f, 0.25f, 0.42f, 0.4f,  0.1f,   0.0f,  0.0f,  0.0f, 0.0f },
                { 0,  0.0f, 0.45f, 0.5f,  0.55f, 0.6f,  0.15f, 0.0f,  -3.0f,  0.0f,  0.0f, 0.1f },
                { 0,  0.0f, 0.4f,  0.4f,  0.6f,  0.5f,  0.5f,  0.0f,  -3.0f,  0.05f, 0.0f, 0.1f },
                { 0,  0.0f, 0.3f,  0.35f, 0.35f, 0.55f, 0.45f, 0.0f,  -6.0f, -0.15f, 0.0f, 0.0f },
                { 0,  0.0f, 0.3f,  0.55f, 0.3f,  0.85f, 0.2f,  0.0f,  -6.0f,  0.1f,  0.0f, 0.0f },
                { 0,  0.0f, 0.45f, 0.55f, 0.25f, 0.85f, 0.2f,  0.0f,  -8.0f,  0.1f,  0.0f, 0.0f },
                { 0,  0.0f, 0.3f,  0.5f,  0.5f,  0.3f,  0.25f, 0.0f,  -9.0f, -0.25f, 0.0f, 0.0f },
                { 0,  0.0f, 0.6f,  0.5f,  0.2f,  0.15f, 0.15f, 0.0f,  -4.0f, -0.3f,  0.0f, 0.1f },
                { 0,  0.0f, 0.55f, 0.5f,  0.2f,  0.15f, 0.15f, 0.0f,  -4.0f,  0.0f,  0.0f, 0.1f },
                { 0,  0.0f, 0.5f,  0.5f,  0.2f,  0.15f, 0.15f, 0.0f,  -4.0f,  0.3f,  0.0f, 0.1f },
                { 0,  0.0f, 0.35f, 0.45f, 0.2f,  0.5f,  0.45f, 0.0f,  -8.0f,  0.2f,  0.0f, 0.0f },
                { 0, -5.0f, 0.4f,  0.4f,  0.2f,  0.3f,  0.4f,  0.0f, -10.0f, -0.2f,  0.0f, 0.0f } }},
              { 54.0f, 0.0f, 0.2f, 0.35f, 0.25f, 5, 0.4f, 0.4f, 0.4f, 0.5f, 0.3f } },

            { "909 Punch", {{
                { 1,  0.0f, 0.5f,  0.85f, 0.6f,  0.6f,  0.42f, 0.3f,    0.0f,  0.0f,  0.0f, 0.0f },
                { 1,  0.0f, 0.45f, 0.65f, 0.7f,  0.5f,  0.35f, 0.15f, -3.0f,  0.0f,  0.0f, 0.1f },
                { 1,  0.0f, 0.45f, 0.5f,  0.65f, 0.5f,  0.55f, 0.05f, -3.0f,  0.05f, 0.0f, 0.15f },
                { 0,  2.0f, 0.3f,  0.45f, 0.5f,  0.5f,  0.55f, 0.0f,  -6.0f, -0.15f, 0.0f, 0.0f },
                { 1,  0.0f, 0.3f,  0.7f,  0.45f, 0.5f,  0.3f,  0.0f,  -6.0f,  0.1f,  0.0f, 0.0f },
                { 1,  0.0f, 0.4f,  0.7f,  0.35f, 0.5f,  0.3f,  0.0f,  -8.0f,  0.1f,  0.0f, 0.05f },
                { 0,  0.0f, 0.28f, 0.6f,  0.55f, 0.35f, 0.25f, 0.0f,  -9.0f, -0.25f, 0.0f, 0.0f },
                { 1,  0.0f, 0.5f,  0.6f,  0.4f,  0.4f,  0.35f, 0.1f,  -4.0f, -0.3f,  0.0f, 0.1f },
                { 1,  0.0f, 0.45f, 0.6f,  0.4f,  0.4f,  0.35f, 0.1f,  -4.0f,  0.0f,  0.0f, 0.1f },
                { 1,  0.0f, 0.4f,  0.6f,  0.4f,  0.4f,  0.35f, 0.1f,  -4.0f,  0.3f,  0.0f, 0.1f },
                { 0,  0.0f, 0.3f,  0.5f,  0.3f,  0.5f,  0.4f,  0.0f,  -9.0f,  0.2f,  0.0f, 0.0f },
                { 1,  0.0f, 0.3f,  0.5f,  0.45f, 0.4f,  0.3f,  0.1f,  -9.0f, -0.2f,  0.0f, 0.0f } }},
              { 52.0f, 0.0f, 0.3f, 0.3f, 0.4f, 5, 0.45f, 0.5f, 0.45f, 0.5f, 0.35f } },

            { "Hard & Driven", {{
                { 1,  0.0f, 0.45f, 0.9f,  0.65f, 0.65f, 0.38f, 0.6f,    0.0f,  0.0f,  0.0f, 0.0f },
                { 3,  0.0f, 0.4f,  0.7f,  0.75f, 0.45f, 0.4f,  0.5f,  -4.0f,  0.0f,  0.0f, 0.15f },
                { 3,  0.0f, 0.45f, 0.6f,  0.75f, 0.5f,  0.6f,  0.45f, -4.0f,  0.05f, 0.0f, 0.2f },
                { 2,  0.0f, 0.35f, 0.5f,  0.6f,  0.6f,  0.7f,  0.3f,  -7.0f, -0.15f, 0.1f, 0.0f },
                { 2,  0.0f, 0.3f,  0.75f, 0.6f,  0.7f,  0.4f,  0.35f, -6.0f,  0.1f,  0.0f, 0.0f },
                { 2,  0.0f, 0.38f, 0.75f, 0.5f,  0.7f,  0.4f,  0.35f, -8.0f,  0.1f,  0.0f, 0.05f },
                { 2,  0.0f, 0.25f, 0.7f,  0.65f, 0.4f,  0.35f, 0.2f, -10.0f, -0.25f, 0.0f, 0.0f },
                { 2,  0.0f, 0.5f,  0.65f, 0.5f,  0.5f,  0.5f,  0.4f,  -5.0f, -0.3f,  0.0f, 0.15f },
                { 2,  0.0f, 0.45f, 0.65f, 0.5f,  0.5f,  0.5f,  0.4f,  -5.0f,  0.0f,  0.0f, 0.15f },
                { 2,  0.0f, 0.4f,  0.65f, 0.5f,  0.5f,  0.5f,  0.4f,  -5.0f,  0.3f,  0.0f, 0.15f },
                { 2,  0.0f, 0.3f,  0.6f,  0.4f,  0.5f,  0.4f,  0.3f, -10.0f,  0.2f,  0.1f, 0.0f },
                { 2,  0.0f, 0.3f,  0.4f,  0.8f,  0.2f,  0.3f,  0.5f,  -8.0f, -0.2f,  0.2f, 0.0f } }},
              { 50.0f, 0.3f, 0.6f, 0.4f, 0.6f, 4, 0.35f, 0.5f, 0.35f, 0.45f, 0.3f } },

            { "Modern Techno", {{
                { 1,  0.0f, 0.5f,  0.75f, 0.55f, 0.62f, 0.4f,  0.25f,   0.0f,  0.0f,  0.0f, 0.0f },
                { 3,  0.0f, 0.42f, 0.6f,  0.6f,  0.5f,  0.35f, 0.15f, -4.0f,  0.0f,  0.0f, 0.12f },
                { 3,  0.0f, 0.45f, 0.5f,  0.6f,  0.5f,  0.55f, 0.1f,  -3.0f,  0.05f, 0.0f, 0.18f },
                { 1,  1.0f, 0.3f,  0.45f, 0.5f,  0.5f,  0.4f,  0.05f, -7.0f, -0.15f, 0.15f, 0.05f },
                { 0,  0.0f, 0.28f, 0.65f, 0.45f, 0.5f,  0.3f,  0.05f, -6.0f,  0.1f,  0.0f, 0.0f },
                { 0,  0.0f, 0.4f,  0.65f, 0.35f, 0.5f,  0.3f,  0.05f, -8.0f,  0.1f,  0.0f, 0.08f },
                { 0,  0.0f, 0.28f, 0.6f,  0.5f,  0.35f, 0.25f, 0.0f, -10.0f, -0.25f, 0.0f, 0.05f },
                { 1,  0.0f, 0.5f,  0.55f, 0.4f,  0.4f,  0.35f, 0.15f, -5.0f, -0.3f,  0.0f, 0.12f },
                { 1,  0.0f, 0.45f, 0.55f, 0.4f,  0.4f,  0.35f, 0.15f, -5.0f,  0.0f,  0.0f, 0.12f },
                { 1,  0.0f, 0.4f,  0.55f, 0.4f,  0.4f,  0.35f, 0.15f, -5.0f,  0.3f,  0.0f, 0.12f },
                { 0,  0.0f, 0.3f,  0.5f,  0.3f,  0.5f,  0.4f,  0.0f, -10.0f,  0.2f,  0.1f, 0.05f },
                { 2,  0.0f, 0.3f,  0.45f, 0.5f,  0.3f,  0.3f,  0.1f, -10.0f, -0.2f,  0.2f, 0.05f } }},
              { 53.0f, 0.1f, 0.4f, 0.4f, 0.45f, 5, 0.4f, 0.45f, 0.35f, 0.5f, 0.3f } },
        }};
        return k;
    }

    // ---- pattern notation -------------------------------------------------
    //  .  off            x  normal (100)     X  accent (127)
    //  o  soft (70)      g  ghost (40)       h  50 % probability
    //  2/3/4 ratchet     f  FILL only        F  FILL only, accent
    //  a  1:2 condition  b  2:2 condition    q  4:4 condition
    void put (PatternBank& bank, int p, int v, const char* s, int length = 0)
    {
        const int n = (int) std::strlen (s);
        bank.setLength (p, v, length > 0 ? length : n);
        for (int i = 0; i < std::min (n, kMaxSteps); ++i)
        {
            uint32_t st = step::empty;
            switch (s[i])
            {
                case 'x': st = step::make (100); break;
                case 'X': st = step::make (127); break;
                case 'o': st = step::make (70); break;
                case 'g': st = step::make (40); break;
                case 'h': st = step::make (100, 50); break;
                case '2': st = step::make (95, 100, 2); break;
                case '3': st = step::make (95, 100, 3); break;
                case '4': st = step::make (95, 100, 4); break;
                case 'f': st = step::make (100, 100, 1, step::FillOnly); break;
                case 'F': st = step::make (127, 100, 2, step::FillOnly); break;
                case 'a': st = step::make (100, 100, 1, step::OneOfTwo); break;
                case 'b': st = step::make (100, 100, 1, step::TwoOfTwo); break;
                case 'q': st = step::make (110, 100, 1, step::FourOfFour); break;
                default: break;
            }
            bank.set (p, v, i, st);
        }
    }
}

juce::StringArray factoryKitNames()
{
    juce::StringArray names;
    for (auto& k : kits()) names.add (k.name);
    return names;
}

void applyFactoryKit (int index, juce::AudioProcessorValueTreeState& state)
{
    const auto& kit = kits()[(size_t) juce::jlimit (0, (int) kits().size() - 1, index)];
    auto setP = [&] (const juce::String& id, float value)
    {
        if (auto* p = state.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
    };
    for (int v = 0; v < kNumVoices; ++v)
    {
        const auto& r = kit.v[(size_t) v];
        setP (vpid (v, ids::model), (float) r.model);
        setP (vpid (v, ids::tune),  r.tune);
        setP (vpid (v, ids::decay), r.decay);
        setP (vpid (v, ids::tone),  r.tone);
        setP (vpid (v, ids::snap),  r.snap);
        setP (vpid (v, ids::a),     r.a);
        setP (vpid (v, ids::b),     r.b);
        setP (vpid (v, ids::drive), r.drive);
        setP (vpid (v, ids::level), r.level);
        setP (vpid (v, ids::pan),   r.pan);
        setP (vpid (v, ids::sendD), r.sendD);
        setP (vpid (v, ids::sendR), r.sendR);
    }
    setP (ids::swing, kit.m.swing);
    setP (ids::duck, kit.m.duck);
    setP (ids::mdrive, kit.m.drive);
    setP (ids::low, kit.m.low);
    setP (ids::comp, kit.m.comp);
    setP (ids::dlyTime, (float) kit.m.dlyTime);
    setP (ids::dlyFb, kit.m.dlyFb);
    setP (ids::dlyTone, kit.m.dlyTone);
    setP (ids::dlyReturn, kit.m.dlyRet);
    setP (ids::revSize, kit.m.revSize);
    setP (ids::revReturn, kit.m.revRet);
}

juce::StringArray factoryPatternNames()
{
    return { "Techno Drive", "Dub Techno", "Acid Techno", "Psytrance", "Goa Trance", "Broken Beat", "Polymeter", "Fill Demo" };
}

void loadFactoryPatterns (PatternBank& bank)
{
    for (int p = 0; p < kNumPatterns; ++p) bank[p].clear();

    // 1 Techno Drive
    put (bank, 0, Kick,      "X...x...X...x...");
    put (bank, 0, Clap,      "....x.......x...");
    put (bank, 0, ClosedHat, "xo.oxo.oxo.oxo.o");
    put (bank, 0, OpenHat,   "..x...x...x...x.");
    put (bank, 0, Rim,       "......g.......o.");
    put (bank, 0, Shaker,    "gogggogggogggogg");

    // 2 Dub Techno
    put (bank, 1, Kick,      "x...x...x...x...");
    put (bank, 1, Rim,       "...x..o....x..g.");
    put (bank, 1, ClosedHat, "..x...x...x...x.");
    put (bank, 1, Shaker,    "gogggogggogggogg");
    put (bank, 1, Clap,      "....h.......x...");
    put (bank, 1, Bell,      "..........a.....");
    put (bank, 1, Perc,      "......b.........");

    // 3 Acid Techno
    put (bank, 2, Kick,      "X...x...X...x...");
    put (bank, 2, Clap,      "....x.......x...");
    put (bank, 2, ClosedHat, "xx.xxX.xxx.xxX.x");
    put (bank, 2, OpenHat,   "..x...x...x...x.");
    put (bank, 2, Perc,      "x..xX.x..2.xX..x");
    put (bank, 2, Snare,     "...........f.FfF");
    put (bank, 2, Rim,       ".g....g.....g...");

    // 4 Psytrance
    put (bank, 3, Kick,      "X...x...x...x...");
    put (bank, 3, ClosedHat, "xo.oxo.oxo.oxo.o");
    put (bank, 3, OpenHat,   "..x...x...x...x.");
    put (bank, 3, Clap,      "....x.......x...");
    put (bank, 3, Perc,      "...........x..2.");
    put (bank, 3, Shaker,    "gogogogogogogogo");
    put (bank, 3, Snare,     "............FfFF");

    // 5 Goa Trance
    put (bank, 4, Kick,      "X...x...x...x...");
    put (bank, 4, Snare,     "....x..g....x.g.");
    put (bank, 4, ClosedHat, "xo.oxo.oxo.oxo.o");
    put (bank, 4, OpenHat,   "..x...x...x...x.");
    put (bank, 4, Shaker,    "oooooooooooooooo");
    put (bank, 4, Perc,      "..x.....x.x...q.");
    put (bank, 4, Bell,      "x..x..x.....x...", 16);
    put (bank, 4, TomHi,     ".............f..");
    put (bank, 4, TomMid,    "..............f.");
    put (bank, 4, TomLo,     "...............f");

    // 6 Broken Beat
    put (bank, 5, Kick,      "X.....x...x..o..");
    put (bank, 5, Snare,     "....X..g.g..X...");
    put (bank, 5, ClosedHat, "x.x.x.x.x.x.x.x.");
    put (bank, 5, OpenHat,   "..............x.");
    put (bank, 5, Rim,       "..g.....g.....g.");
    put (bank, 5, Shaker,    "gxgxgxgxgxgxgxgx");

    // 7 Polymeter
    put (bank, 6, Kick,      "x...x...x...x...");
    put (bank, 6, ClosedHat, "x.ox.ox.oxo.");          // 12 steps
    put (bank, 6, Rim,       "x..x.");                 // 5
    put (bank, 6, Perc,      "x..x.x.");               // 7
    put (bank, 6, Shaker,    "xoo");                   // 3
    put (bank, 6, Bell,      "x....x..x..");           // 11
    put (bank, 6, Clap,      "....x.......x...");

    // 8 Fill Demo — hold FILL to hear the roll
    put (bank, 7, Kick,      "X...x...x...x...");
    put (bank, 7, Clap,      "....x.......x...");
    put (bank, 7, ClosedHat, "xo.oxo.oxo.oxo.o");
    put (bank, 7, OpenHat,   "..x...x...x...x.");
    put (bank, 7, Snare,     "........ffffFFFF");
    put (bank, 7, TomHi,     "........f..f..f.");
    put (bank, 7, TomMid,    ".........f..f..f");
    put (bank, 7, TomLo,     "..........f..f.f");
}

// ---------------------------------------------------------------------------
void euclid (PatternBank& bank, int p, int v, int hits, int steps, int rotate)
{
    steps = juce::jlimit (1, kMaxSteps, steps);
    hits = juce::jlimit (0, steps, hits);
    bank.setLength (p, v, steps);
    for (int i = 0; i < kMaxSteps; ++i) bank.set (p, v, i, step::empty);
    for (int i = 0; i < steps; ++i)
    {
        // Bresenham form of the Bjorklund algorithm
        const bool on = hits > 0 && ((i * hits) % steps) < hits;
        if (on)
        {
            const int idx = ((i + rotate) % steps + steps) % steps;
            bank.set (p, v, idx, step::make (i == 0 ? step::accentVelocity : step::defaultVelocity));
        }
    }
}

void randomiseTrack (PatternBank& bank, int p, int v, float density, juce::Random& rng)
{
    const int len = bank.length (p, v);
    for (int i = 0; i < len; ++i)
    {
        const bool strong = (i % 4) == 0;
        const float chance = density * (strong ? 1.4f : 0.8f);
        if (rng.nextFloat() < chance)
        {
            const int vel = rng.nextFloat() < 0.2f ? 127 : (rng.nextFloat() < 0.3f ? 60 : 100);
            const int rat = rng.nextFloat() < 0.08f ? 2 : 1;
            bank.set (p, v, i, step::make (vel, 100, rat));
        }
        else bank.set (p, v, i, step::empty);
    }
}

void shiftTrack (PatternBank& bank, int p, int v, int amount)
{
    const int len = bank.length (p, v);
    uint32_t tmp[kMaxSteps];
    for (int i = 0; i < len; ++i) tmp[i] = bank.get (p, v, i);
    for (int i = 0; i < len; ++i) bank.set (p, v, ((i + amount) % len + len) % len, tmp[i]);
}
} // namespace dl
