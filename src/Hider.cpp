// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Saruzoru

#include "Hider.h"
#include "Settings.h"

// Hides an actor's head (FaceGen head parts: skin, eyes, mouth, teeth, brows, hair, beard + head-slot armor:
// helmet, hood, circlet, ...) while the camera is inside it or so close that the near clip plane cuts into it.
// From inside, the skin's back faces are culled but the eyes and the mouth bag face the camera, which is the
// "floating eyes and teeth" look.
//
// Timing: PlayerCharacter::Update (vtable slot 0xAD). The player camera, SmoothCam's included, is worked out inside
// that update (PlayerCamera::Update is called from it), and the frame is drawn later in Main::Update, so the flags
// set here apply to the frame about to be drawn.
//
// Address Library use, all from CommonLibSSE-NG (group 2, SE + AE pairs verified there):
//   RE::VTABLE_PlayerCharacter, PlayerCamera / ProcessLists / UI / INISettingCollection singletons,
//   BSFixedString construction. No RELOCATION_ID of our own.

namespace HME::Hider
{
    namespace
    {
        Status g_status;

        constexpr float kHysteresis = 4.0f;    // show again only once the camera is this much further out
        constexpr float kHeadUp = 9.0f;        // head capsule: head bone -> this far up (game units, actor-scaled)
        constexpr float kNpcPrefilter = 250.0f; // NPCs whose root is further than this (sideways) from the camera are skipped
        constexpr std::uint32_t kPlayerKey = 0x14;

        struct State
        {
            RE::NiPointer<RE::NiAVObject>              root;   // held so a new 3D at the same address is not mistaken
            std::vector<RE::NiPointer<RE::NiAVObject>> hidden; // what WE culled (never things already culled)
            bool                                       hiding = false;
            std::uint32_t                              seen = 0;
        };

        std::unordered_map<std::uint32_t, State> g_states;  // game thread only
        std::uint32_t                            g_frame = 0;
        float                                    g_iniNear = 15.0f;

        const RE::BSFixedString* g_headName = nullptr;  // never freed: the string pool may be gone at process exit
        const RE::BSFixedString* g_faceName = nullptr;

        struct UpdateHook
        {
            static void thunk(RE::PlayerCharacter* a_this, float a_delta);
            static inline REL::Relocation<decltype(thunk)> func;
        };

        float DistToSegment(const RE::NiPoint3& p, const RE::NiPoint3& a, const RE::NiPoint3& b)
        {
            const RE::NiPoint3 ab = b - a;
            const float        len2 = ab.Dot(ab);
            float              t = len2 > 1e-6f ? (p - a).Dot(ab) / len2 : 0.0f;
            t = std::clamp(t, 0.0f, 1.0f);
            const RE::NiPoint3 c = a + ab * t;
            return p.GetDistance(c);
        }

        void Restore(State& s)
        {
            for (auto& o : s.hidden) {
                if (o && o->GetAppCulled()) {
                    o->SetAppCulled(false);
                }
            }
            s.hidden.clear();
        }

        void CollectTargets(RE::Actor* a_actor, RE::NiAVObject* a_root, std::vector<RE::NiAVObject*>& a_out)
        {
            a_out.clear();
            if (auto* face = a_root->GetObjectByName(*g_faceName)) {
                a_out.push_back(face);
            }
            const auto mask = GetSettings().slotMask.load(std::memory_order_relaxed);
            if (!mask) {
                return;
            }
            const auto& biped = a_actor->GetBiped(false);
            if (!biped) {
                return;
            }
            const auto* objs = biped->objects;
            for (std::uint32_t i = 0; i < 32 && i < RE::BIPED_OBJECTS::kTotal; ++i) {
                if (!(mask & (1ull << i))) {
                    continue;
                }
                auto* obj = objs[i].partClone.get();
                if (!obj || obj == a_root || std::find(a_out.begin(), a_out.end(), obj) != a_out.end()) {
                    continue;
                }
                // One addon covering a head slot AND a body slot (beast skins, full-body outfits with a hood):
                // hiding it would hide the body too, so leave it.
                bool shared = false;
                for (std::uint32_t j = 0; j < RE::BIPED_OBJECTS::kTotal; ++j) {
                    const bool headSlot = j < 32 && (mask & (1ull << j));
                    if (!headSlot && objs[j].partClone.get() == obj) {
                        shared = true;
                        break;
                    }
                }
                if (!shared) {
                    a_out.push_back(obj);
                }
            }
        }

        // Returns true if this actor's head is hidden after the call.
        bool Evaluate(RE::Actor* a_actor, std::uint32_t a_key, const RE::NiPoint3& a_cam, float a_near, float a_radius)
        {
            auto* root = a_actor->Get3D(false);
            if (!root) {
                return false;
            }
            auto* head = root->GetObjectByName(*g_headName);
            if (!head) {
                return false;  // not a humanoid skeleton
            }
            const float        scale = head->world.scale > 0.01f ? head->world.scale : 1.0f;
            const RE::NiPoint3 a = head->world.translate;
            const RE::NiPoint3 b = a + RE::NiPoint3(0.0f, 0.0f, kHeadUp * scale);
            const float        dist = DistToSegment(a_cam, a, b);
            const float        hideAt = a_radius * scale + a_near;

            if (a_key == kPlayerKey) {
                g_status.playerDistance.store(dist, std::memory_order_relaxed);
            }

            auto& s = g_states[a_key];
            s.seen = g_frame;
            if (s.root.get() != root) {
                Restore(s);
                s.root.reset(root);
                s.hiding = false;
            }

            const bool wasHiding = s.hiding;
            s.hiding = s.hiding ? dist < hideAt + kHysteresis : dist < hideAt;
            if (s.hiding != wasHiding && GetSettings().debug.load(std::memory_order_relaxed)) {
                SKSE::log::info("{} {:08X}: camera {:.1f} from head (limit {:.1f})", s.hiding ? "hide" : "show", a_key, dist, hideAt);
            }
            if (!s.hiding) {
                Restore(s);
                return false;
            }

            static std::vector<RE::NiAVObject*> targets;
            CollectTargets(a_actor, root, targets);
            for (auto* t : targets) {
                const bool ours = std::any_of(s.hidden.begin(), s.hidden.end(), [t](const auto& p) { return p.get() == t; });
                if (ours) {
                    if (!t->GetAppCulled()) {
                        t->SetAppCulled(true);
                    }
                } else if (!t->GetAppCulled()) {
                    t->SetAppCulled(true);
                    s.hidden.emplace_back(t);
                }
            }
            return true;
        }

        void Tick(RE::PlayerCharacter* a_player)
        {
            ++g_frame;
            auto&      cfg = GetSettings();
            auto*      cam = RE::PlayerCamera::GetSingleton();
            auto*      ui = RE::UI::GetSingleton();
            const bool raceMenu = ui && ui->IsMenuOpen(RE::RaceSexMenu::MENU_NAME);
            if (!cfg.enabled.load(std::memory_order_relaxed) || !cam || !cam->cameraRoot || raceMenu) {
                RestoreAll();
                return;
            }
            if (!g_headName) {
                g_headName = new RE::BSFixedString("NPC Head [Head]");
                g_faceName = new RE::BSFixedString("BSFaceGenNiNodeSkinned");
            }

            const RE::NiPoint3 camPos = cam->cameraRoot->world.translate;
            const float        override = cfg.nearOverride.load(std::memory_order_relaxed);
            const float        nearDist = override > 0.0f ? override : g_iniNear;
            const float        radius = cfg.headRadius.load(std::memory_order_relaxed);
            g_status.nearDistance.store(nearDist, std::memory_order_relaxed);

            bool playerHidden = false;
            if (a_player && !cam->IsInFirstPerson()) {
                playerHidden = Evaluate(a_player, kPlayerKey, camPos, nearDist, radius);
            } else {
                g_status.playerDistance.store(-1.0f, std::memory_order_relaxed);
            }

            int npcs = 0;
            if (cfg.npcs.load(std::memory_order_relaxed)) {
                if (auto* lists = RE::ProcessLists::GetSingleton()) {
                    for (auto& handle : lists->highActorHandles) {
                        auto  ptr = handle.get();
                        auto* actor = ptr.get();
                        if (!actor || actor == a_player) {
                            continue;
                        }
                        // Horizontal only: a giant's head is far above its root but not far to the side.
                        const RE::NiPoint3 pos = actor->GetPosition();
                        const float        dx = pos.x - camPos.x;
                        const float        dy = pos.y - camPos.y;
                        if (dx * dx + dy * dy > kNpcPrefilter * kNpcPrefilter) {
                            continue;
                        }
                        if (Evaluate(actor, actor->GetFormID(), camPos, nearDist, radius)) {
                            ++npcs;
                        }
                    }
                }
            }

            for (auto it = g_states.begin(); it != g_states.end();) {
                if (it->second.seen != g_frame) {
                    Restore(it->second);
                    it = g_states.erase(it);
                } else {
                    ++it;
                }
            }
            g_status.playerHidden.store(playerHidden, std::memory_order_relaxed);
            g_status.npcsHidden.store(npcs, std::memory_order_relaxed);
        }

        void UpdateHook::thunk(RE::PlayerCharacter* a_this, float a_delta)
        {
            func(a_this, a_delta);
            Tick(a_this);
        }
    }

    Status& GetStatus() { return g_status; }

    void Install()
    {
        REL::Relocation<std::uintptr_t> vtbl{ RE::VTABLE_PlayerCharacter[0] };
        UpdateHook::func = vtbl.write_vfunc(0xAD, UpdateHook::thunk);
        g_status.hooked = true;
        SKSE::log::info("PlayerCharacter::Update hook installed");
    }

    void OnDataLoaded()
    {
        if (auto* ini = RE::INISettingCollection::GetSingleton()) {
            if (auto* s = ini->GetSetting("fNearDistance:Display")) {
                const float v = s->GetFloat();
                if (v > 0.0f && v < 200.0f) {
                    g_iniNear = v;
                }
            }
        }
        SKSE::log::info("Near clip distance (fNearDistance:Display): {:.1f}", g_iniNear);
    }

    void RestoreAll()
    {
        for (auto& [key, s] : g_states) {
            Restore(s);
        }
        g_states.clear();
        g_status.playerHidden.store(false, std::memory_order_relaxed);
        g_status.npcsHidden.store(0, std::memory_order_relaxed);
    }
}
