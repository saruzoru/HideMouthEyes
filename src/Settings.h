// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Saruzoru

#pragma once

namespace HME
{
    // Read on the game thread every frame, written by the F1 page (render thread): atomics only.
    struct Settings
    {
        std::atomic<bool>          enabled{ true };
        std::atomic<bool>          npcs{ true };
        std::atomic<float>         headRadius{ 12.0f };    // head size around the head bone, game units (scaled by actor scale)
        std::atomic<float>         nearOverride{ 0.0f };   // 0 = use Skyrim.ini fNearDistance
        std::atomic<std::uint64_t> slotMask{ 0 };          // bit (slot - 30) set = biped slot treated as head gear
        std::atomic<bool>          debug{ false };
    };

    Settings& GetSettings();
    void      LoadSettings();
    void      SaveSettings();
    std::string SlotListString();
}
