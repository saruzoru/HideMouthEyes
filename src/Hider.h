// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Saruzoru

#pragma once

namespace HME::Hider
{
    struct Status
    {
        std::atomic<bool>     hooked{ false };
        std::atomic<bool>     playerHidden{ false };
        std::atomic<int>      npcsHidden{ 0 };
        std::atomic<float>    nearDistance{ 15.0f };   // value in use (Skyrim.ini or override)
        std::atomic<float>    playerDistance{ -1.0f }; // camera -> player head, last frame
    };

    Status& GetStatus();

    void Install();         // SKSEPlugin_Load: PlayerCharacter::Update vtable hook
    void OnDataLoaded();    // reads fNearDistance:Display
    void RestoreAll();      // shows everything we hid (game load, mod disabled)
}
