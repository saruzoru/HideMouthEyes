// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Saruzoru

#pragma once

namespace HME
{
    struct Settings
    {
        std::atomic<bool>          enabled{ true };
        std::atomic<bool>          npcs{ true };
        std::atomic<float>         headRadius{ 12.0f };
        std::atomic<float>         nearOverride{ 0.0f };
        std::atomic<std::uint64_t> slotMask{ 0 };
        std::atomic<bool>          debug{ false };
    };

    Settings& GetSettings();
    void      LoadSettings();
    void      SaveSettings();
    std::string SlotListString();
}
