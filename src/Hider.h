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
        std::atomic<float>    nearDistance{ 15.0f };
        std::atomic<float>    playerDistance{ -1.0f };
    };

    Status& GetStatus();

    void Install();
    void OnDataLoaded();
    void RestoreAll();
}
