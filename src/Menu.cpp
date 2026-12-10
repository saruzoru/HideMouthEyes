// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Saruzoru

#include "Menu.h"
#include "Hider.h"
#include "Settings.h"

#include <Windows.h>

// SKSE Menu Framework page (F1). The framework's cimgui exports are resolved at run time, so the plugin still loads
// (INI only) without it. Drawing happens on the render thread; settings are atomics read by the game thread.

namespace HME::Menu
{
    namespace
    {
        struct ImVec2
        {
            float x, y;
        };

        struct ImGuiApi
        {
            bool (*checkbox)(const char*, bool*) = nullptr;
            bool (*sliderFloat)(const char*, float*, float, float, const char*, int) = nullptr;
            bool (*button)(const char*, ImVec2) = nullptr;
            void (*text)(const char*, const char*) = nullptr;
            void (*separatorText)(const char*) = nullptr;
        } g_ui;

        void Text(const char* s) { g_ui.text(s, nullptr); }

        void Separator(const char* s)
        {
            if (g_ui.separatorText) {
                g_ui.separatorText(s);
            } else {
                Text(s);
            }
        }

        void __stdcall DrawPanel()
        {
            auto& cfg = GetSettings();
            auto& st = Hider::GetStatus();
            char  buf[256];

            Separator("Hide the head when the camera is inside it");
            bool enabled = cfg.enabled.load();
            if (g_ui.checkbox("Enabled", &enabled)) {
                cfg.enabled = enabled;
            }
            bool npcs = cfg.npcs.load();
            if (g_ui.checkbox("NPCs too (followers, anyone the camera passes through)", &npcs)) {
                cfg.npcs = npcs;
            }
            float radius = cfg.headRadius.load();
            if (g_ui.sliderFloat("Head size", &radius, 0.0f, 40.0f, "%.1f", 0)) {
                cfg.headRadius = radius;
            }
            float nearOv = cfg.nearOverride.load();
            if (g_ui.sliderFloat("Near clip (0 = Skyrim.ini)", &nearOv, 0.0f, 60.0f, "%.1f", 0)) {
                cfg.nearOverride = nearOv;
            }
            Text("The head is hidden when the camera comes closer than  head size + near clip  to it.");
            Text("Bigger head size = hides earlier (no insides at all); smaller = the head stays visible longer.");
            if (g_ui.button("Save to HideMouthEyes.ini", ImVec2{ 0.0f, 0.0f })) {
                if (auto* t = SKSE::GetTaskInterface()) {
                    t->AddTask([]() { SaveSettings(); });
                }
            }

            Separator("Status");
            if (!st.hooked) {
                Text("Not active: the update hook is not installed (see HideMouthEyes.log).");
                return;
            }
            const float pd = st.playerDistance.load();
            const float limit = cfg.headRadius.load() + st.nearDistance.load();
            if (pd < 0.0f) {
                sprintf_s(buf, "Player: first person (not handled). Hide distance %.1f.", limit);
            } else {
                sprintf_s(buf, "Player: camera %.1f from your head, hide below %.1f - %s.", pd, limit,
                    st.playerHidden.load() ? "HIDDEN" : "visible");
            }
            Text(buf);
            sprintf_s(buf, "NPC heads hidden right now: %d", st.npcsHidden.load());
            Text(buf);
            sprintf_s(buf, "Head-gear slots hidden with the head: %s", SlotListString().c_str());
            Text(buf);
        }

        template <class T>
        bool Resolve(HMODULE m, const char* name, T& out)
        {
            out = reinterpret_cast<T>(GetProcAddress(m, name));
            return out != nullptr;
        }
    }

    void Install()
    {
        const HMODULE m = GetModuleHandleW(L"SKSEMenuFramework.dll");
        if (!m) {
            SKSE::log::warn("SKSE Menu Framework not found: settings only in HideMouthEyes.ini");
            return;
        }
        using FnAddSectionItem = void (*)(const char*, void(__stdcall*)());
        FnAddSectionItem addSection = nullptr;
        const bool ok = Resolve(m, "AddSectionItem", addSection) && Resolve(m, "igCheckbox", g_ui.checkbox) &&
                        Resolve(m, "igSliderFloat", g_ui.sliderFloat) && Resolve(m, "igButton", g_ui.button) &&
                        Resolve(m, "igTextUnformatted", g_ui.text);
        Resolve(m, "igSeparatorText", g_ui.separatorText);
        if (!ok) {
            SKSE::log::warn("SKSE Menu Framework exports incomplete: settings only in HideMouthEyes.ini");
            return;
        }
        addSection("Hide mouth + eyes/Settings", &DrawPanel);
        SKSE::log::info("Settings page registered with SKSE Menu Framework");
    }
}
