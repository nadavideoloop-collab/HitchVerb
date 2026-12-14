#pragma once
// Auto-generated from panel analysis (coordinates in panel pixels, 3061 x 1312)
namespace hv::geo
{
    constexpr float panelW = 3061.0f, panelH = 1312.0f;

    struct KnobGeo { const char* id; float cx, cy, hitR; const char* sprite; float spriteCx, spriteCy; float ang0; bool body; float capR; };

    constexpr KnobGeo early { "early", 1384.60f, 268.60f, 80.00f, "ind_early_png", 85.60f, 85.60f, 32.00f, false, 37.90f };
    constexpr KnobGeo late { "late", 1674.50f, 268.60f, 80.00f, "ind_late_png", 87.50f, 86.60f, -28.00f, false, 37.80f };
    constexpr KnobGeo diffusion { "diffusion", 1384.70f, 578.80f, 80.00f, "ind_diffusion_png", 86.70f, 86.80f, -151.50f, false, 38.10f };
    constexpr KnobGeo damping { "damping", 1675.00f, 578.80f, 80.00f, "ind_damping_png", 87.00f, 86.80f, -155.50f, false, 37.80f };
    constexpr KnobGeo drive { "drive", 2051.20f, 197.40f, 68.00f, "ind_doubling_png", 73.70f, 73.50f, -153.00f, false, 34.20f };
    constexpr KnobGeo doubling { "doubling", 2548.70f, 197.50f, 68.00f, "ind_doubling_png", 73.70f, 73.50f, -153.00f, false, 34.20f };
    constexpr KnobGeo predelay { "predelay", 954.30f, 1024.50f, 80.00f, "ind_predelay_png", 87.30f, 87.50f, -152.00f, false, 38.20f };
    constexpr KnobGeo lowcut { "lowcut", 1545.00f, 865.30f, 68.00f, "ind_lowcut_png", 75.00f, 75.30f, 55.50f, false, 34.30f };
    constexpr KnobGeo highcut { "highcut", 1789.40f, 865.60f, 68.00f, "ind_highcut_png", 75.40f, 74.60f, -127.00f, false, 34.60f };
    constexpr KnobGeo mix { "mix", 1667.30f, 1133.10f, 68.00f, "ind_mix_png", 75.30f, 75.10f, -152.50f, false, 34.10f };
    constexpr KnobGeo decay { "decay", 2295.60f, 667.00f, 250.00f, "ind_decay_png", 255.60f, 256.00f, -139.00f, false, 116.00f };
    constexpr KnobGeo trim { "trim", 2081.90f, 1004.00f, 64.00f, "ind_trim_png", 69.90f, 70.00f, 28.50f, false, 0.00f };
    constexpr KnobGeo function { "function", 664.80f, 1024.50f, 86.00f, "body_function_png", 107.80f, 108.50f, 37.50f, true, 38.20f };
    constexpr KnobGeo size { "size", 1264.50f, 1024.50f, 86.00f, "body_size_png", 108.50f, 108.50f, -46.00f, true, 37.90f };

    constexpr float meterPivotX = 813.00f, meterPivotY = 631.00f, meterLen = 282.0f;
    constexpr float meterAngleMin = -44.8f, meterAngleMax = 44.8f, meterWindowTop = 557.0f;
    constexpr float meterX0 = 562.0f, meterY0 = 300.0f, meterX1 = 1068.0f, meterY1 = 720.0f;

    // sprite = pre-rendered "lever up" state (mirrored, feathered), drawn at (spriteX, spriteY)
    struct ToggleGeo { float cx, cy, hw, hh; const char* sprite; float spriteX, spriteY; };
    constexpr ToggleGeo powerToggle { 373.5f, 503.5f, 52.0f, 49.0f, "toggle_up_power_png", 312.0f, 442.0f };
    constexpr ToggleGeo inputToggle { 373.5f, 799.0f, 52.0f, 49.0f, "toggle_up_input_png", 312.0f, 737.0f };
    constexpr float lampX = 375.0f, lampY = 304.0f, lampR = 25.0f;
}
