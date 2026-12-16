#pragma once
// VoxStack factory presets (values in real parameter units; choices = index, bools = 0/1)

#include <vector>
#include <utility>

namespace voxpresets
{
struct Preset
{
    const char* name;
    std::vector<std::pair<const char*, float>> values;
};

inline const std::vector<Preset>& all()
{
    static const std::vector<Preset> presets
    {
        { "Default", {} },

        { "Tight Doubles", {
            { "stack_voices", 2 }, { "stack_detune", 7 }, { "stack_delay", 11 }, { "stack_spread", 100 },
            { "stack_vary", 30 }, { "stack_level", -3 }, { "stack_tone", 12000 },
            { "glue_thr", -21 }, { "glue_ratio", 4 }, { "glue_gain", 3 }, { "width", 130 } } },

        { "Wide Stack", {
            { "stack_voices", 4 }, { "stack_detune", 12 }, { "stack_delay", 20 }, { "stack_spread", 100 },
            { "stack_vary", 55 }, { "stack_level", -2 }, { "lev_amount", 50 }, { "lev_gain", 3 },
            { "eq_pocket_gain", -4 }, { "eq_air_gain", 3 }, { "width", 150 } } },

        { "Gang Vocals", {
            { "stack_voices", 4 }, { "stack_detune", 18 }, { "stack_delay", 28 }, { "stack_spread", 90 },
            { "stack_vary", 80 }, { "stack_level", 0 }, { "sat_drive", 9 },
            { "glue_thr", -24 }, { "glue_ratio", 4.5f }, { "glue_gain", 4 }, { "width", 140 } } },

        { "Oohs & Aahs Pad", {
            { "hpf_freq", 180 }, { "gate_range", 10 }, { "lev_amount", 60 }, { "lev_gain", 4 },
            { "stack_voices", 4 }, { "stack_detune", 14 }, { "stack_delay", 32 }, { "stack_spread", 100 },
            { "stack_vary", 65 }, { "stack_tone", 6000 }, { "eq_pocket_gain", -5 }, { "eq_air_gain", 1 },
            { "width", 165 } } },

        { "Behind the Lead (SC)", {
            { "duck_on", 1 }, { "duck_thr", -38 }, { "duck_depth", 3 }, { "duck_pocket", 6 }, { "duck_freq", 2500 },
            { "eq_pocket_gain", -3 }, { "stack_voices", 2 }, { "stack_detune", 8 }, { "width", 140 } } },

        { "Airy Harmonies", {
            { "hpf_freq", 150 }, { "eq_low_gain", -3 }, { "eq_air_freq", 12000 }, { "eq_air_gain", 5 },
            { "ds_thr", -33 }, { "ds_range", 10 }, { "sat_mode", 1 }, { "sat_drive", 6 },
            { "stack_voices", 2 }, { "stack_detune", 6 }, { "stack_delay", 10 }, { "width", 130 } } },

        { "Lo-Fi Backs", {
            { "hpf_freq", 300 }, { "lpf_on", 1 }, { "lpf_freq", 6000 }, { "sat_drive", 16 },
            { "glue_thr", -26 }, { "glue_ratio", 6 }, { "glue_gain", 5 }, { "eq_air_gain", 0 },
            { "stack_voices", 1 }, { "stack_detune", 4 }, { "stack_delay", 25 }, { "stack_spread", 60 },
            { "width", 90 } } },

        { "Clean Single BV (no stack)", {
            { "stack_on", 0 }, { "width", 100 }, { "sat_drive", 2 }, { "lev_amount", 35 } } },
    };
    return presets;
}
} // namespace voxpresets
