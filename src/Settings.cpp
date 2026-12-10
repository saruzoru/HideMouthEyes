// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Saruzoru

#include "Settings.h"

#include <Windows.h>

namespace HME
{
    namespace
    {
        Settings g_settings;

        constexpr std::uint64_t kDefaultSlots = (1ull << (30 - 30)) | (1ull << (31 - 30)) | (1ull << (41 - 30)) |
                                                (1ull << (42 - 30)) | (1ull << (43 - 30)) | (1ull << (44 - 30)) |
                                                (1ull << (55 - 30));

        std::wstring IniPath()
        {
            std::error_code ec;
            auto p = std::filesystem::current_path(ec) / L"Data" / L"SKSE" / L"Plugins" / L"HideMouthEyes.ini";
            return p.wstring();
        }

        std::wstring ReadStr(const wchar_t* key, const wchar_t* def)
        {
            wchar_t buf[512]{};
            GetPrivateProfileStringW(L"Settings", key, def, buf, static_cast<DWORD>(std::size(buf)), IniPath().c_str());
            return buf;
        }

        bool ReadBool(const wchar_t* key, bool def)
        {
            const auto s = ReadStr(key, def ? L"1" : L"0");
            return !s.empty() && (s[0] == L'1' || s[0] == L't' || s[0] == L'T');
        }

        float ReadFloat(const wchar_t* key, float def)
        {
            const auto s = ReadStr(key, std::to_wstring(def).c_str());
            try {
                return std::stof(s);
            } catch (...) {
                return def;
            }
        }

        std::uint64_t ParseSlots(const std::wstring& s)
        {
            std::uint64_t mask = 0;
            int           cur = -1;
            auto          flush = [&]() {
                if (cur >= 30 && cur <= 61) {
                    mask |= 1ull << (cur - 30);
                }
                cur = -1;
            };
            for (const wchar_t c : s) {
                if (c >= L'0' && c <= L'9') {
                    cur = (cur < 0 ? 0 : cur * 10) + (c - L'0');
                    if (cur > 1000) {
                        cur = 1000;
                    }
                } else {
                    flush();
                }
            }
            flush();
            return mask;
        }

        void WriteStr(const wchar_t* key, const std::wstring& v)
        {
            WritePrivateProfileStringW(L"Settings", key, v.c_str(), IniPath().c_str());
        }
    }

    Settings& GetSettings() { return g_settings; }

    std::string SlotListString()
    {
        std::string   out;
        const auto    mask = g_settings.slotMask.load();
        for (int i = 0; i < 32; ++i) {
            if (mask & (1ull << i)) {
                if (!out.empty()) {
                    out += ",";
                }
                out += std::to_string(30 + i);
            }
        }
        return out;
    }

    void LoadSettings()
    {
        g_settings.enabled = ReadBool(L"bEnabled", true);
        g_settings.npcs = ReadBool(L"bNPCs", true);
        g_settings.headRadius = std::clamp(ReadFloat(L"fHeadRadius", 12.0f), 0.0f, 60.0f);
        g_settings.nearOverride = std::clamp(ReadFloat(L"fNearDistanceOverride", 0.0f), 0.0f, 100.0f);
        const auto slots = ReadStr(L"sHeadSlots", L"30,31,41,42,43,44,55");
        const auto mask = ParseSlots(slots);
        g_settings.slotMask = slots.empty() ? 0 : (mask ? mask : kDefaultSlots);
        g_settings.debug = ReadBool(L"bDebugLog", false);
        SKSE::log::info("Settings: enabled={} npcs={} headRadius={:.1f} nearOverride={:.1f} slots={} debug={}",
            g_settings.enabled.load(), g_settings.npcs.load(), g_settings.headRadius.load(), g_settings.nearOverride.load(),
            SlotListString(), g_settings.debug.load());
    }

    void SaveSettings()
    {
        WriteStr(L"bEnabled", g_settings.enabled ? L"1" : L"0");
        WriteStr(L"bNPCs", g_settings.npcs ? L"1" : L"0");
        wchar_t buf[32];
        swprintf_s(buf, L"%.1f", g_settings.headRadius.load());
        WriteStr(L"fHeadRadius", buf);
        swprintf_s(buf, L"%.1f", g_settings.nearOverride.load());
        WriteStr(L"fNearDistanceOverride", buf);
        SKSE::log::info("Settings saved to HideMouthEyes.ini");
    }
}
