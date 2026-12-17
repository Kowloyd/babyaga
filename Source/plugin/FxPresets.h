// BABYAGA — FxPresets.h
// Five factory presets per master effect. Each preset is a list of (parameter id, plain value)
// pairs, applied on the message thread through the host-visible parameters (undoable, automatable).
#pragma once
#include <initializer_list>
#include <utility>

namespace bby::fxpresets
{
struct Preset { const char* name; std::initializer_list<std::pair<const char*, float>> values; };

// mode: 0 STEREO · 1 PING-PONG · 2 DUAL · 3 MONO ;  division index: see kSyncDivisions (1 = 1/2, 2 = 1/4, 3 = 1/8., 4 = 1/8)
inline const Preset delay[5] {
    { "CLEAN QUARTER",  { { "dly_mode", 0 }, { "dly_sync", 1 }, { "dly_div", 2 }, { "dly_fb", 0.35f }, { "dly_mix", 0.30f }, { "dly_width", 1.0f }, { "dly_lowcut", 80 },  { "dly_highcut", 12000 }, { "dly_moddepth", 0.05f }, { "dly_modrate", 0.3f } } },
    { "PING-PONG DOT8", { { "dly_mode", 1 }, { "dly_sync", 1 }, { "dly_div", 3 }, { "dly_fb", 0.45f }, { "dly_mix", 0.35f }, { "dly_width", 1.0f }, { "dly_lowcut", 150 }, { "dly_highcut", 7000 },  { "dly_moddepth", 0.10f }, { "dly_modrate", 0.35f } } },
    { "TAPE ECHO",      { { "dly_mode", 0 }, { "dly_sync", 0 }, { "dly_time", 320 }, { "dly_fb", 0.55f }, { "dly_mix", 0.35f }, { "dly_width", 0.6f }, { "dly_lowcut", 200 }, { "dly_highcut", 3500 }, { "dly_moddepth", 0.45f }, { "dly_modrate", 0.6f } } },
    { "DUAL SPACE",     { { "dly_mode", 2 }, { "dly_sync", 1 }, { "dly_div", 2 }, { "dly_fb", 0.50f }, { "dly_mix", 0.30f }, { "dly_width", 1.0f }, { "dly_lowcut", 120 }, { "dly_highcut", 9000 },  { "dly_moddepth", 0.20f }, { "dly_modrate", 0.25f } } },
    { "DUB FEEDBACK",   { { "dly_mode", 1 }, { "dly_sync", 1 }, { "dly_div", 1 }, { "dly_fb", 0.80f }, { "dly_mix", 0.40f }, { "dly_width", 0.9f }, { "dly_lowcut", 300 }, { "dly_highcut", 2500 },  { "dly_moddepth", 0.30f }, { "dly_modrate", 0.2f } } },
};

inline const Preset reverb[5] {
    { "STUDIO ROOM",     { { "rev_decay", 0.8f }, { "rev_predelay", 8 },  { "rev_size", 0.25f }, { "rev_damp", 0.50f }, { "rev_diff", 0.60f }, { "rev_width", 0.8f }, { "rev_er", 0.50f }, { "rev_lowcut", 100 }, { "rev_highcut", 10000 }, { "rev_mix", 0.25f } } },
    { "CONCRETE HALL",   { { "rev_decay", 3.2f }, { "rev_predelay", 25 }, { "rev_size", 0.70f }, { "rev_damp", 0.35f }, { "rev_diff", 0.75f }, { "rev_width", 1.0f }, { "rev_er", 0.35f }, { "rev_lowcut", 80 },  { "rev_highcut", 12000 }, { "rev_mix", 0.30f } } },
    { "BUNKER PLATE",    { { "rev_decay", 1.8f }, { "rev_predelay", 0 },  { "rev_size", 0.45f }, { "rev_damp", 0.15f }, { "rev_diff", 0.90f }, { "rev_width", 1.0f }, { "rev_er", 0.10f }, { "rev_lowcut", 150 }, { "rev_highcut", 16000 }, { "rev_mix", 0.30f } } },
    { "DURMITOR CANYON", { { "rev_decay", 8.5f }, { "rev_predelay", 60 }, { "rev_size", 1.00f }, { "rev_damp", 0.45f }, { "rev_diff", 0.80f }, { "rev_width", 1.0f }, { "rev_er", 0.25f }, { "rev_lowcut", 60 },  { "rev_highcut", 9000 },  { "rev_mix", 0.35f } } },
    { "INFINITE FIELD",  { { "rev_decay", 20.0f }, { "rev_predelay", 40 }, { "rev_size", 0.90f }, { "rev_damp", 0.60f }, { "rev_diff", 1.00f }, { "rev_width", 1.0f }, { "rev_er", 0.00f }, { "rev_lowcut", 120 }, { "rev_highcut", 6000 }, { "rev_mix", 0.40f } } },
};

// mode: 0 SOFT · 1 HARD · 2 FOLD · 3 TUBE · 4 FUZZ · 5 RECTIFY
inline const Preset distortion[5] {
    { "WARM OVERDRIVE", { { "dist_mode", 0 }, { "dist_drive", 12 }, { "dist_tone", -0.2f }, { "dist_char", 0.3f }, { "dist_sym", 0.1f }, { "dist_mix", 1.0f }, { "dist_out", -6 } } },
    { "HARD EDGE",      { { "dist_mode", 1 }, { "dist_drive", 24 }, { "dist_tone", 0.2f },  { "dist_char", 0.8f }, { "dist_sym", 0.0f }, { "dist_mix", 1.0f }, { "dist_out", -12 } } },
    { "TUBE GROWL",     { { "dist_mode", 3 }, { "dist_drive", 18 }, { "dist_tone", 0.0f },  { "dist_char", 0.6f }, { "dist_sym", 0.4f }, { "dist_mix", 0.8f }, { "dist_out", -9 } } },
    { "FOLDED METAL",   { { "dist_mode", 2 }, { "dist_drive", 20 }, { "dist_tone", 0.3f },  { "dist_char", 0.6f }, { "dist_sym", 0.0f }, { "dist_mix", 0.7f }, { "dist_out", -10 } } },
    { "BROKEN FUZZ",    { { "dist_mode", 4 }, { "dist_drive", 36 }, { "dist_tone", -0.3f }, { "dist_char", 0.3f }, { "dist_sym", 0.6f }, { "dist_mix", 1.0f }, { "dist_out", -14 } } },
};

inline const Preset saturation[5] {
    { "TAPE GLUE",        { { "sat_drive", 4 },  { "sat_warmth", 0.5f }, { "sat_harm", 0.2f }, { "sat_bias", 0.05f }, { "sat_tone", -0.1f }, { "sat_mix", 1.0f }, { "sat_out", -2 } } },
    { "TUBE WARMTH",      { { "sat_drive", 8 },  { "sat_warmth", 0.6f }, { "sat_harm", 0.5f }, { "sat_bias", 0.30f }, { "sat_tone", -0.2f }, { "sat_mix", 1.0f }, { "sat_out", -4 } } },
    { "CONSOLE DRIVE",    { { "sat_drive", 10 }, { "sat_warmth", 0.3f }, { "sat_harm", 0.35f }, { "sat_bias", 0.10f }, { "sat_tone", 0.1f }, { "sat_mix", 1.0f }, { "sat_out", -5 } } },
    { "TRANSFORMER IRON", { { "sat_drive", 14 }, { "sat_warmth", 0.8f }, { "sat_harm", 0.7f }, { "sat_bias", 0.45f }, { "sat_tone", -0.3f }, { "sat_mix", 0.9f }, { "sat_out", -7 } } },
    { "HOT CIRCUIT",      { { "sat_drive", 20 }, { "sat_warmth", 0.2f }, { "sat_harm", 0.9f }, { "sat_bias", 0.20f }, { "sat_tone", 0.3f }, { "sat_mix", 0.8f }, { "sat_out", -9 } } },
};
} // namespace bby::fxpresets
