/*
Copyright (c) FufuLauncher Dev Team. All rights reserved.
Licensed under the AGPL-3.0 License.
*/
#include "SkillCooldown.h"
#include "../Config.h"
#include "../Support.h"
#include "../Native.h"
#include <MinHook.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <mutex>
#include <unordered_map>
#include <vector>

namespace SkillCooldown
{
    namespace
    {
        const Patterns::SkillCooldownProfile* g_Native = nullptr;
        struct Vec2 { float x, y; };
        struct Vec3 { float x, y, z; };
        struct Matrix
        {
            float m[16]; // Unity Matrix4x4 stores contiguous columns.
            Vec3 Point(Vec3 p) const
            {
                return {m[0] * p.x + m[4] * p.y + m[8] * p.z + m[12],
                        m[1] * p.x + m[5] * p.y + m[9] * p.z + m[13],
                        m[2] * p.x + m[6] * p.y + m[10] * p.z + m[14]};
            }
        };
        struct alignas(16) Vec4 { float x, y, z, w; };
        struct Rect { float x, y, width, height; };
        struct alignas(16) Color { float r, g, b, a; };
        struct Rgba { float r, g, b, a; };
        struct alignas(16) Encoded { std::array<uint64_t, 2> words; };
        static_assert(sizeof(Vec2) == 8 && sizeof(Vec3) == 12 && sizeof(Encoded) == 16);

        using Unary = void(__fastcall*)(void*, void*);
        using Setup = void(__fastcall*)(void*, uint64_t, void*);
        using Bind = void(__fastcall*)(void*, void*, int, uint64_t, bool, bool, void*);
        using Resolve = void*(__fastcall*)(void*, int, void*);
        // Explicit hidden return buffers: Win64 IL2CPP passes 16-byte values
        // through memory, not XMM0 or two integer return registers.
        using GetEncoded = Encoded*(__fastcall*)(Encoded*, void*, void*);
        using GetCount = int(__fastcall*)(void*, void*);
        using GetFloat = float(__fastcall*)(void*, void*);
        using FloatDecode = float(__fastcall*)(const Encoded*, void*);
        using IntDecode = int(__fastcall*)(const Encoded*, void*);
        using GetObject = void*(__fastcall*)(void*, void*);
        using GetBool = bool(__fastcall*)(void*, void*);
        using SetBool = void(__fastcall*)(void*, bool, void*);
        using Clone = void*(__fastcall*)(void*, void*, bool, void*);
        using GetRect = Rect*(__fastcall*)(Rect*, void*, void*);
        using GetDrawingDimensions = Vec4*(__fastcall*)(Vec4*, void*, bool, void*);
        using TransformPoint = Vec3*(__fastcall*)(Vec3*, void*, const Vec3*, void*);
        using SetVec3 = void(__fastcall*)(void*, const Vec3*, void*);
        using SetVec2 = void(__fastcall*)(void*, Vec2, void*);
        using SetObject = void(__fastcall*)(void*, void*, void*);
        using SetAlignment = void(__fastcall*)(void*, int, void*);
        using SetupCharges = void(__fastcall*)(void*, int, void*);
        using FindTransform = void*(__fastcall*)(void*, void*, void*);
        using ComponentByType = void*(__fastcall*)(void*, void*);
        using ComponentByName = void*(__fastcall*)(void*, void*, void*);
        using ChildComponents = void*(__fastcall*)(void*, void*, bool, void*);
        using Concat = void*(__fastcall*)(void*, void*, void*);
        using SetColor = void(__fastcall*)(void*, const Color*, void*);
        using SetFloat = void(__fastcall*)(void*, float, void*);
        using StringNew = void*(__fastcall*)(const char*);
        StringNew g_StringNew = nullptr;

        Bind g_Bind = nullptr;
        Setup g_Setup = nullptr;
        Unary g_Update = nullptr, g_Disable = nullptr, g_Destroy = nullptr;
        Unary g_UpdateTeam = nullptr;
        Resolve g_Resolve = nullptr;
        FloatDecode g_DecodeFloat = nullptr;
        IntDecode g_DecodeInt = nullptr;
        Clone g_Clone = nullptr;
        Unary g_DestroyObject = nullptr;
        GetObject g_Transform = nullptr, g_GameObject = nullptr, g_ObjectTransform = nullptr;
        GetBool g_GetEnabled = nullptr, g_GetActiveInHierarchy = nullptr;
        SetBool g_SetEnabled = nullptr, g_SetActive = nullptr, g_SetRaycast = nullptr, g_SetMaskReverse = nullptr;
        GetRect g_GetRect = nullptr;
        GetDrawingDimensions g_GetDrawingDimensions = nullptr;
        TransformPoint g_TransformPoint = nullptr, g_InversePoint = nullptr;
        SetVec3 g_SetPosition = nullptr, g_SetAnchoredPosition3D = nullptr, g_SetScale = nullptr;
        SetVec2 g_SetSize = nullptr, g_AnchorMin = nullptr, g_AnchorMax = nullptr, g_Pivot = nullptr;
        SetObject g_SetText = nullptr;
        SetAlignment g_Alignment = nullptr;
        SetupCharges g_SetupCharges = nullptr;
        FindTransform g_FindTransform = nullptr;
        ComponentByType g_ComponentByType = nullptr;
        ComponentByName g_ComponentByName = nullptr;
        ChildComponents g_GetChildComponents = nullptr;
        GetObject g_GetBaseType = nullptr;
        void* g_GraphicClass = nullptr;
        void* g_RectTransformClass = nullptr;
        Concat g_Concat = nullptr;
        SetColor g_SetColor = nullptr;
        SetObject g_SetMaterial = nullptr;
        SetFloat g_SetMaskFill = nullptr;
        GetObject g_GetIconSprite = nullptr;
        SetObject g_SetIconSprite = nullptr;
        GetFloat g_GetBurstEnergy = nullptr;
        GetBool g_IsEnergySkillButtonActive = nullptr;
        GetFloat g_GetCanvasGroupAlpha = nullptr;
        Unary g_SetAsLastSibling = nullptr;
        using GetMatrix = void(__fastcall*)(void*, Matrix*, void*);
        GetMatrix g_LocalToWorld = nullptr, g_WorldToLocal = nullptr;
        SetObject g_SkillSpriteLoaded = nullptr;
        std::array<void*, 33> g_ChargeSources{};
        uintptr_t g_Base = 0, g_End = 0;
        std::atomic<bool> g_UIFault{false};
        bool g_EnergyFault = false;

        struct OverlayPlacement
        {
            void* transform = nullptr;
            Vec2 size{};
            Vec3 anchoredPosition{};
            unsigned revision = 0;
        };
        struct TextView
        {
            void* failedTemplate = nullptr;
            void* text = nullptr;
            char last[64] = {};
            OverlayPlacement placement;
            void* ringMask = nullptr;
            float fraction = -1;
            bool visible = false;
            bool ringAttempted = false;
        };
        struct ChargeView
        {
            void* transform = nullptr;
            void* timerTransform = nullptr;
            std::vector<void*> images;
            Vec2 layoutSize{};
            Color enabled{}, disabled{};
            int maximum = 0;
            int lastAvailable = -1;
            bool visible = false;
        };
        struct CooldownTrack
        {
            void* failedTemplate = nullptr;
            void* label = nullptr;
            void* ring = nullptr;
            void* image = nullptr;
            void* mask = nullptr;
            OverlayPlacement placement;
            float fraction = -1;
            uint64_t tintGuid = 0;
            int tintMode = 0; // 0 = default gray, 1 = ready & cooling, 2 = ready & off cooldown
            bool visible = false;
        };
        struct BurstEnergyView
        {
            uint64_t avatarGuid = 0;
            void* sourceMask = nullptr;
            void* failedSpecialMask = nullptr;
            void* backdrop = nullptr;
            void* mask = nullptr;
            Rgba elementColor{1, 1, 1, 1};
            bool hasElementColor = false;
            bool usingSpecialMask = false;
            Rect artwork{};
            float artworkDepth = 0;
            void* trackRing = nullptr;
            unsigned trackRevision = 0;
            float fraction = -1;
            bool backdropVisible = false;
            bool visible = false;
        };
        struct BurstIconView
        {
            void* failedSprite = nullptr;
            void* image = nullptr;
            void* sprite = nullptr;
            void* ring = nullptr;
            unsigned revision = 0;
            Rgba color{-1, -1, -1, -1};
            bool visible = false;
        };
        struct LabelGeometry
        {
            Vec2 size{};
            Vec3 position{};
            bool valid = false;
        };
        struct RowGeometry
        {
            void* parent = nullptr;
            LabelGeometry e, q;
        };
        struct CooldownSample
        {
            void* state = nullptr;
            float remaining = 0;
            std::array<uint64_t, 2> words{};
            int tenths = -1;
            char text[16]{};
        };
        struct ChargeSample
        {
            void* state = nullptr;
            int available = 0, maximum = 0;
            std::array<uint64_t, 2> words{};
        };
        struct Row
        {
            uint64_t guid = 0;
            void* cachedGameObject = nullptr;
            RowGeometry geometryCache;
            unsigned geometryRefreshCountdown = 0;
            TextView e, q;
            ChargeView charges;
            CooldownTrack eTrack, qTrack;
            BurstEnergyView energy;
            CooldownSample eSample, qSample;
            ChargeSample eChargeSample;
            struct EnergySample
            {
                const void* properties = nullptr;
                int type = 0;
                float ratio = -1;
                Encoded current{}, capacity{};
            } sample;
            void* pendingSpriteButton = nullptr;
            BurstIconView icon;
        };
        struct Skill
        {
            void* state = nullptr;
            float remaining = 0;
            float fraction = 1;
            int available = 0, maximum = 0;
        };
        struct RowDisplay
        {
            Skill e, q;
            char eText[64]{}, qText[64]{};
            float energy = -1.0f;
            bool energyReady = false;
            bool showCharges = false;
            bool alwaysShowBurstIcon = false;
        };
        // UI state is used only from native HUD callbacks. The GUID whitelist
        // is separately protected because logic ticks may use another thread.
        std::unordered_map<void*, Row> g_Rows;
        std::unordered_map<void*, uint64_t> g_Party;
        std::mutex g_PartyMutex;
        std::atomic<void*> g_Controller{nullptr}; // Active list, not the unused-row queue.

        template<typename T> T Read(const void* object, size_t offset)
        {
            return *reinterpret_cast<const T*>(static_cast<const uint8_t*>(object) + offset);
        }

        bool Alive(void* object)
        {
            return object && Read<void*>(object, 0x10); // Unity Object.m_CachedPtr
        }

        template<typename T> T Virtual(void* object, unsigned slot)
        {
            if (!object) return nullptr;
            auto* klass = Read<void*>(object, 0);
            if (!klass) return nullptr;
            // The verified 7.3 binaries use 8-byte code entries in the IL2CPP vtable.
            auto address = Read<uintptr_t>(klass, g_Native->layout.VTable + slot * sizeof(void*));
            if (address < g_Base || address >= g_End) return nullptr;
            return reinterpret_cast<T>(address);
        }

        void RememberParty(void* row, uint64_t guid)
        {
            std::lock_guard<std::mutex> lock(g_PartyMutex);
            if (guid) g_Party[row] = guid;
            else g_Party.erase(row);
            if (g_Party.empty()) g_Controller.store(nullptr);
        }

        void RetryMissingTemplates(Row& row)
        {
            if (!row.energy.mask) row.energy.sourceMask = nullptr;
            row.energy.failedSpecialMask = nullptr;
            row.e.failedTemplate = row.q.failedTemplate = nullptr;
            row.eTrack.failedTemplate = row.qTrack.failedTemplate = nullptr;
            row.icon.failedSprite = nullptr;
            row.pendingSpriteButton = nullptr;
            row.geometryRefreshCountdown = 0;
        }

        void AdoptRow(void* object, Row& row, uint64_t guid)
        {
            if (row.guid == guid) return;
            RememberParty(object, guid);
            row.guid = guid;
            RetryMissingTemplates(row);
        }

        bool PartyAvatar(void* object, void* avatar, uint64_t guid)
        {
            if (!avatar) return false;
            // Only inspect a proven AvatarEntity: the GUID offset does not
            // apply to monsters, gadgets or the base Entity class.
            if (Read<void*>(avatar, 0) != Read<void*>(reinterpret_cast<void*>(g_Base), g_Native->layout.AvatarEntityType))
                return false;
            if (Read<uint64_t>(avatar, g_Native->layout.AvatarGuid) != guid)
                return false;
            void* controller = g_Controller.load();
            if (controller)
            {
                void* list = Read<void*>(controller, g_Native->layout.TeamRows);
                void* array = list ? Read<void*>(list, 0x10) : nullptr;
                const int count = list ? Read<int>(list, 0x18) : 0;
                if (!array || count <= 0 || count > 32 ||
                    static_cast<uintptr_t>(count) > Read<uintptr_t>(array, 0x18))
                    return false;
                // The caller read guid and the skill component from this exact row.
                for (int i = 0; i < count; ++i)
                    if (Read<void*>(array, 0x20 + i * sizeof(void*)) == object) return true;
                return false;
            }
            std::lock_guard<std::mutex> lock(g_PartyMutex);
            for (const auto& entry : g_Party)
                if (entry.second == guid) return true;
            return false;
        }

        void* ResolveSkill(void* component, unsigned slot)
        {
            if (!component || !g_Resolve) return nullptr;
            // Same resolved-slot array and fallback as native MonoBattleBtn.
            // Re-resolve every tick so tap/hold variants and replacements are
            // not cached against a stale skill ID.
            void* array = Read<void*>(component, g_Native->layout.SkillStates);
            if (array && Read<uintptr_t>(array, 0x18) > slot)
            {
                return Read<void*>(array, 0x20 + slot * sizeof(void*));
            }
            return g_Resolve(component, static_cast<int>(slot), nullptr);
        }

        bool ReadCooldown(void* state, CooldownSample& sample, Skill& result)
        {
            result = {};
            result.state = state;
            auto remaining = Virtual<GetEncoded>(result.state, 5);
            if (!remaining) return false;
            Encoded value{};
            remaining(&value, result.state, nullptr);
            if (sample.state != state || sample.words != value.words)
            {
                sample.state = state;
                sample.remaining = g_DecodeFloat(&value, nullptr);
                sample.words = value.words;
            }
            result.remaining = sample.remaining;
            if (std::isfinite(result.remaining) && result.remaining > 0)
            {
                // Skill-state slot 18 is the native remaining/total cooldown
                // ratio, including charge-based skills. Do not infer duration
                // from a configured skill ID or from the first observed tick.
                auto progress = Virtual<GetFloat>(result.state, 18);
                const float ratio = progress ? progress(result.state, nullptr) : 1;
                if (std::isfinite(ratio) && ratio > 0 && ratio <= 1) result.fraction = ratio;
            }
            return std::isfinite(result.remaining);
        }

        bool ReadCharges(ChargeSample& sample, Skill& result)
        {
            auto available = Virtual<GetEncoded>(result.state, 7);
            if (!available) return false;
            Encoded value{};
            available(&value, result.state, nullptr);
            if (sample.state != result.state || sample.words != value.words)
            {
                auto maximum = Virtual<GetCount>(result.state, 16);
                if (!maximum) return false;
                sample.state = result.state;
                sample.words = value.words;
                sample.available = g_DecodeInt(&value, nullptr);
                sample.maximum = maximum(result.state, nullptr);
            }
            result.available = sample.available;
            result.maximum = sample.maximum;
            return result.maximum > 0 &&
                result.available >= 0 && result.available <= result.maximum;
        }

        bool Format(const Skill& skill, CooldownSample& sample, char (&text)[64])
        {
            text[0] = 0;
            if (!std::isfinite(skill.remaining) || skill.remaining <= 0.0f) return false;
            // Round upward to a tenth; a live cooldown never displays 0.0.
            const double scaled = std::ceil(static_cast<double>(skill.remaining) * 10.0 - 1e-5);
            const int tenths = scaled >= 1.0 ? static_cast<int>(scaled) : 1;
            if (sample.tenths != tenths)
            {
                const int written = _snprintf_s(sample.text, sizeof(sample.text), _TRUNCATE, "%d.%d", tenths / 10, tenths % 10);
                if (written < 0) { sample.tenths = -1; return false; }
                sample.tenths = tenths;
            }
            strcpy_s(text, sample.text);
            return true;
        }

        bool MaskFillChanged(float current, float target)
        {
            if (current < 0.0f) return true;
            if (current == target) return false;
            if (target <= 0.0f || target >= 1.0f) return true;
            return std::fabs(current - target) >= 0.004f;
        }

        void RemoveOverlay(void* component)
        {
            if (Alive(component))
            {
                void* object = g_GameObject(component, nullptr);
                if (Alive(object))
                {
                    g_SetActive(object, false, nullptr);
                    g_DestroyObject(object, nullptr);
                }
            }
        }

        void GuardRemoveOverlay(void* component)
        {
            __try { RemoveOverlay(component); }
            __except (EXCEPTION_EXECUTE_HANDLER) {}
        }

        bool PrepareOverlay(void* clone)
        {
            __try
            {
                void* object = g_GameObject(clone, nullptr);
                if (!Alive(object)) return false;
                g_SetActive(object, false, nullptr);
                void* graphics = g_GetChildComponents(object, g_GraphicClass, true, nullptr);
                const auto count = graphics ? Read<uintptr_t>(graphics, 0x18) : 0;
                if (!count) return false;
                for (uintptr_t i = 0; i < count; ++i)
                {
                    void* graphic = Read<void*>(graphics, 0x20 + i * sizeof(void*));
                    if (Alive(graphic)) g_SetRaycast(graphic, false, nullptr);
                }
                return true;
            }
            __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
        }

        void* CloneOverlay(void* source, void* parent, void* timerLabel)
        {
            if (!Alive(source) || !Alive(parent)) return nullptr;
            if (!g_GraphicClass)
            {
                if (!Alive(timerLabel)) return nullptr;
                // MonoTeamBtn._changeAvatarCD is a sealed SimpleText:
                // SimpleText -> MaskableGraphic -> Graphic.
                void* maskable = g_GetBaseType(Read<void*>(timerLabel, 0), nullptr);
                g_GraphicClass = maskable ? g_GetBaseType(maskable, nullptr) : nullptr;
                if (!g_GraphicClass) return nullptr;
            }
            void* clone = g_Clone(source, parent, false, nullptr);
            if (!Alive(clone)) return nullptr;
            // Clear input eligibility once, even for inactive descendants such
            // as CDMask, before any of the overlay update paths show the clone.
            if (PrepareOverlay(clone)) return clone;
            GuardRemoveOverlay(clone);
            return nullptr;
        }

        bool SetOverlayVisible(void* component, bool& current, bool visible)
        {
            if (current != visible)
            {
                void* object = Alive(component) ? g_GameObject(component, nullptr) : nullptr;
                if (!Alive(object))
                {
                    current = false;
                    return false;
                }
                g_SetActive(object, visible, nullptr);
            }
            current = visible;
            return current;
        }

        void RemoveText(TextView& view)
        {
            RemoveOverlay(view.text);
            view = {};
        }

        void RemoveCooldownTrack(CooldownTrack& track)
        {
            GuardRemoveOverlay(track.label);
            track = {};
        }

        void RemoveBurstEnergy(BurstEnergyView& view)
        {
            GuardRemoveOverlay(view.backdrop);
            GuardRemoveOverlay(view.mask);
            view = {};
        }

        void RemoveBurstIcon(BurstIconView& icon)
        {
            GuardRemoveOverlay(icon.image);
            icon = {};
        }

        void HideCharges(ChargeView& view)
        {
            SetOverlayVisible(view.transform, view.visible, false);
        }

        void RemoveCharges(ChargeView& view)
        {
            RemoveOverlay(view.transform);
            view = {};
        }

        void ClearView(Row& row)
        {
            RemoveCharges(row.charges);
            RemoveCooldownTrack(row.eTrack);
            RemoveCooldownTrack(row.qTrack);
            RemoveBurstEnergy(row.energy);
            RemoveBurstIcon(row.icon);
            RemoveText(row.e);
            RemoveText(row.q);
        }

        void CenterOverlay(void* transform)
        {
            const Vec3 scale{1, 1, 1};
            g_SetScale(transform, &scale, nullptr);
            g_AnchorMin(transform, {0.5f, 0.5f}, nullptr);
            g_AnchorMax(transform, {0.5f, 0.5f}, nullptr);
            g_Pivot(transform, {0.5f, 0.5f}, nullptr);
        }

        bool CreateText(TextView& view, void* source, void* parent)
        {
            if (Alive(view.text) && Alive(view.placement.transform)) return true;
            if (!Alive(source) || source == view.failedTemplate) return false;
            RemoveText(view);
            view.text = CloneOverlay(source, parent, source);
            if (!view.text) { view.failedTemplate = source; return false; }
            g_Alignment(view.text, 4, nullptr); // MiddleCenter, inherited native font/material.
            g_SetEnabled(view.text, true, nullptr);
            // The clone has its own visibility, independent of the swap label's tint.
            const Color white{1, 1, 1, 1};
            g_SetColor(view.text, &white, nullptr);
            void* transform = g_Transform(view.text, nullptr);
            if (!Alive(transform)) { RemoveText(view); view.failedTemplate = source; return false; }
            CenterOverlay(transform);
            view.placement.transform = transform;
            return true;
        }

        bool ShowText(TextView& view, const char* text)
        {
            if (!Alive(view.text) || !text || !*text)
                return SetOverlayVisible(view.text, view.visible, false);
            const bool changed = std::strcmp(text, view.last) != 0;
            void* string = changed && g_StringNew ? g_StringNew(text) : nullptr;
            if (changed && !string) return SetOverlayVisible(view.text, view.visible, false);
            // SimpleText builds its material using the Canvas it caches in OnEnable.
            if (!SetOverlayVisible(view.text, view.visible, true)) return false;
            if (string)
            {
                g_SetText(view.text, string, nullptr);
                strcpy_s(view.last, text);
            }
            return true;
        }

        bool TransformBounds(void* anchor, void* parent, const Rect& rect, Rect& bounds, float& depth)
        {
            if (!Alive(anchor) || !Alive(parent)) return false;
            if (!std::isfinite(rect.x) || !std::isfinite(rect.y) ||
                !std::isfinite(rect.width) || !std::isfinite(rect.height) ||
                rect.width <= 0 || rect.height <= 0) return false;
            float right = 0, top = 0;
            Matrix toWorld{}, toParent{};
            g_LocalToWorld(anchor, &toWorld, nullptr);
            g_WorldToLocal(parent, &toParent, nullptr);
            for (unsigned i = 0; i < 4; ++i)
            {
                const Vec3 corner{rect.x + ((i & 1) ? rect.width : 0),
                                  rect.y + ((i & 2) ? rect.height : 0), 0};
                const Vec3 local = toParent.Point(toWorld.Point(corner));
                if (!std::isfinite(local.x) || !std::isfinite(local.y) || !std::isfinite(local.z))
                    return false;
                if (!i) { bounds.x = right = local.x; bounds.y = top = local.y; }
                bounds.x = std::fmin(bounds.x, local.x); right = std::fmax(right, local.x);
                bounds.y = std::fmin(bounds.y, local.y); top = std::fmax(top, local.y);
                depth = local.z;
            }
            bounds.width = right - bounds.x; bounds.height = top - bounds.y;
            return bounds.width > 0 && bounds.height > 0;
        }

        bool BoundsInRow(void* anchor, void* parent, Rect& bounds, float& depth)
        {
            if (!Alive(anchor) || !Alive(parent)) return false;
            Rect rect{};
            g_GetRect(&rect, anchor, nullptr);
            return TransformBounds(anchor, parent, rect, bounds, depth);
        }

        bool ImageBounds(void* image, void* parent, Rect& bounds, float& depth)
        {
            if (!Alive(image)) return false;
            void* transform = g_Transform(image, nullptr);
            const auto type = Read<int>(image, 0xF0); // Image.m_Type
            if (type == 0 || type == 3) // Simple and Filled images use the same uncut vertices.
            {
                Vec4 vertices{};
                g_GetDrawingDimensions(&vertices, image, Read<bool>(image, 0xF4), nullptr); // Image.m_PreserveAspect
                const Rect rect{vertices.x, vertices.y, vertices.z - vertices.x, vertices.w - vertices.y};
                if (TransformBounds(transform, parent, rect, bounds, depth)) return true;
            }
            return BoundsInRow(transform, parent, bounds, depth);
        }

        void* FindCooldownRing(void* label)
        {
            return Alive(label) ? g_FindTransform(label, g_StringNew("CDMask"), nullptr) : nullptr;
        }

        void* NamedRingComponent(void* component, const char* name)
        {
            return g_ComponentByName(g_GameObject(component, nullptr),
                g_StringNew(name), nullptr);
        }

        void* RingImage(void* ring)
        {
            void* type = Read<void*>(reinterpret_cast<void*>(g_Base), g_Native->ChargeImageType);
            if (type)
            {
                void* image = g_ComponentByType(ring, type);
                if (Alive(image)) return image;
            }
            return NamedRingComponent(ring, "UnityEngine.UI.Image");
        }

        void* FindCooldownMask(void* ring, void* label, void* row)
        {
            // Read the class from the team's native SmoothMask, never retain the
            // scene object. The typed component lookup takes a Component receiver.
            static void* maskClass = nullptr;
            if (!maskClass)
            {
                void* button = Read<void*>(row, 0x50);
                void* fill = Alive(button) ? Read<void*>(button, 0x58) : nullptr;
                if (Alive(fill)) maskClass = Read<void*>(fill, 0);
            }
            if (maskClass)
            {
                for (void* component : {ring, label})
                {
                    void* mask = g_ComponentByType(component, maskClass);
                    if (Alive(mask)) return mask;
                }
            }
            for (void* component : {ring, label})
            {
                void* mask = NamedRingComponent(component, "UnityEngine.UI.SmoothMask");
                if (Alive(mask))
                {
                    maskClass = Read<void*>(mask, 0);
                    return mask;
                }
            }
            return nullptr;
        }

        void ShowRing(TextView& view, const Skill& skill, void* row)
        {
            if (!g_ComponentByName || !g_SetMaskFill || !Alive(view.text)) return;
            if (!view.ringAttempted)
            {
                view.ringAttempted = true;
                void* ring = FindCooldownRing(g_Transform(view.text, nullptr));
                if (!Alive(ring)) return;
                void* ringObject = g_GameObject(ring, nullptr);
                g_SetActive(ringObject, true, nullptr);
                void* image = RingImage(ring);
                if (Alive(image))
                {
                    g_SetEnabled(image, true, nullptr);
                    Color color{};
                    std::memcpy(&color, static_cast<const uint8_t*>(image) + 0x24, sizeof(color));
                    constexpr float lift = 0.25f;
                    color.r += (1 - color.r) * lift;
                    color.g += (1 - color.g) * lift;
                    color.b += (1 - color.b) * lift;
                    color.a = std::isfinite(color.a) && color.a > 0 ? color.a + (1 - color.a) * lift : 1;
                    g_SetColor(image, &color, nullptr);
                }
                view.ringMask = FindCooldownMask(ring, view.text, row);
                if (Alive(view.ringMask)) g_SetEnabled(view.ringMask, true, nullptr);
            }
            // Preserve the native ring's RectTransform. Its diameter intentionally
            // extends beyond the text height so it encloses multi-digit timers.
            if (Alive(view.ringMask) && MaskFillChanged(view.fraction, skill.fraction))
            {
                g_SetMaskFill(view.ringMask, skill.fraction, nullptr);
                view.fraction = skill.fraction;
            }
        }

        void GuardShowRing(TextView* view, const Skill* skill, void* row)
        {
            __try { ShowRing(*view, *skill, row); }
            __except (EXCEPTION_EXECUTE_HANDLER)
            {
                // The decorative ring must not stop valid cooldown digits.
                view->ringMask = nullptr;
                view->ringAttempted = true;
            }
        }

        void* ListEntry(void* list, int index)
        {
            if (!list || index < 0) return nullptr;
            const int count = Read<int>(list, 0x18);
            void* array = Read<void*>(list, 0x10);
            if (!array || count < 0 || count > 32 || index >= count ||
                static_cast<uintptr_t>(count) > Read<uintptr_t>(array, 0x18)) return nullptr;
            return Read<void*>(array, 0x20 + index * sizeof(void*));
        }

        bool ChargeCircle(void* source, Rect& bounds)
        {
            if (!Alive(source)) return false;
            void* parent = g_Transform(source, nullptr);
            float depth = 0;
            // Some skill buttons provide their ring through _progressFill
            // instead of the optional cooldown mask.
            for (size_t offset : {size_t{0xB0}, size_t{0x58}})
            {
                void* mask = Read<void*>(source, offset);
                if (Alive(mask) && BoundsInRow(g_Transform(mask, nullptr), parent, bounds, depth)) return true;
            }
            return false;
        }

        void RememberChargeSource(void* source)
        {
            if (!Alive(source)) return;
            void* panel = Read<void*>(source, 0xD8);
            Rect circle{};
            if (!Alive(panel) || !ChargeCircle(source, circle)) return;
            void* list = Read<void*>(panel, 0x18);
            for (int count = 2; count <= 32; ++count)
            {
                // A burst/single-charge button with an empty panel must not
                // replace the source for another button's three-charge group.
                if (Alive(ListEntry(list, count - 2))) g_ChargeSources[count] = source;
            }
        }

        bool DiamondBounds(const ChargeView& view, void* parent, Rect& bounds)
        {
            if (view.images.empty()) return false;
            bool first = true;
            float right = 0, top = 0, depth = 0;
            for (void* image : view.images)
            {
                Rect part{};
                if (!Alive(image) || !BoundsInRow(g_Transform(image, nullptr), parent, part, depth)) return false;
                if (first) { bounds = part; right = part.x + part.width; top = part.y + part.height; first = false; }
                else
                {
                    bounds.x = std::fmin(bounds.x, part.x); bounds.y = std::fmin(bounds.y, part.y);
                    right = std::fmax(right, part.x + part.width); top = std::fmax(top, part.y + part.height);
                }
            }
            bounds.width = right - bounds.x; bounds.height = top - bounds.y;
            return bounds.width > 0 && bounds.height > 0;
        }

        bool CreateCharges(ChargeView& view, void* parent, void* timerLabel, int maximum)
        {
            if (Alive(view.transform) && view.timerTransform == parent && view.maximum == maximum) return true;
            RemoveCharges(view);
            if (maximum < 2 || maximum > 32 || !Alive(parent))
                return false;
            void* button = g_ChargeSources[maximum];
            if (!Alive(button)) return false;
            void* panel = Read<void*>(button, 0xD8); // MonoBaseSkillBtn.DDILMILCOEE
            if (!Alive(panel)) return false;
            // The native charge builder selects skillPointPanels[maximum - 2]. Each
            // entry contains the original diamond sprites and their layout.
            void* group = ListEntry(Read<void*>(panel, 0x18), maximum - 2);
            if (!Alive(group)) return false;
            void* source = g_ObjectTransform(group, nullptr);
            Rect circleBounds{};
            if (!ChargeCircle(button, circleBounds)) return false;
            view.enabled = Read<Color>(panel, 0x20);
            view.disabled = Read<Color>(panel, 0x30);
            view.transform = CloneOverlay(source, parent, timerLabel);
            if (!Alive(view.transform)) { view = {}; return false; }
            const Vec3 scale{1, 1, 1};
            g_SetScale(view.transform, &scale, nullptr);
            // Use the same runtime name prefix and Image type as the native
            // builder, including numeric order rather than sibling order.
            void* prefix = Read<void*>(reinterpret_cast<void*>(g_Base), g_Native->ChargeNamePrefix);
            void* imageType = Read<void*>(reinterpret_cast<void*>(g_Base), g_Native->ChargeImageType);
            if (!prefix || !imageType || !g_StringNew)
            { RemoveCharges(view); return false; }
            for (int i = 0; i < maximum; ++i)
            {
                char number[16]{};
                _snprintf_s(number, sizeof(number), _TRUNCATE, "%d", i + 1);
                void* suffix = g_StringNew(number);
                if (!suffix) { RemoveCharges(view); return false; }
                void* name = g_Concat(prefix, suffix, nullptr);
                void* child = name ? g_FindTransform(view.transform, name, nullptr) : nullptr;
                void* image = Alive(child) ? g_ComponentByType(child, imageType) : nullptr;
                if (!Alive(image)) { RemoveCharges(view); return false; }
                g_SetEnabled(image, true, nullptr);
                view.images.push_back(image);
            }
            // The native wrapper may have a zero-sized rect, or be a plain
            // Transform. Only the actual diamond Image bounds define its size.
            Rect visual{};
            if (!DiamondBounds(view, parent, visual))
            { RemoveCharges(view); return false; }
            view.timerTransform = parent;
            view.maximum = maximum;
            return true;
        }

        bool LayoutCharges(ChargeView& view, void* parent)
        {
            Rect timerRect{};
            g_GetRect(&timerRect, parent, nullptr);
            if (!std::isfinite(timerRect.x) || !std::isfinite(timerRect.y) ||
                !std::isfinite(timerRect.width) || !std::isfinite(timerRect.height) || timerRect.height <= 0)
                return false;
            const Vec3 unit{1, 1, 1};
            g_SetScale(view.transform, &unit, nullptr);
            // Give each native sprite a readable size, independent of the
            // battle button template's tiny, curved charge layout. Three
            // diamonds and their gaps occupy 98% of the cooldown diameter.
            const float side = std::fmin(timerRect.height * 0.28f,
                timerRect.height * 0.98f / (view.maximum + (view.maximum - 1) * 0.25f));
            const float step = side * 1.25f;
            const float centerX = timerRect.x + timerRect.width * 0.5f;
            const float centerY = timerRect.y + timerRect.height * 0.1f;
            for (int i = 0; i < view.maximum; ++i)
            {
                void* image = view.images[i];
                if (!Alive(image)) return false;
                void* transform = g_Transform(image, nullptr);
                if (!Alive(transform)) return false;
                // Reset our previous scale so repeated updates cannot enlarge
                // the icons cumulatively. Preserve the native sprite aspect.
                g_SetScale(transform, &unit, nullptr);
                Rect bounds{};
                float depth = 0;
                if (!BoundsInRow(transform, parent, bounds, depth))
                    return false;
                const float factor = side / std::fmax(bounds.width, bounds.height);
                const Vec3 scale{factor, factor, 1};
                g_SetScale(transform, &scale, nullptr);
                if (!BoundsInRow(transform, parent, bounds, depth))
                    return false;
                const Vec3 zero{};
                Vec3 origin{}, local{}, world{};
                g_TransformPoint(&origin, transform, &zero, nullptr);
                g_InversePoint(&local, parent, &origin, nullptr);
                local.x += centerX + (i - (view.maximum - 1) * 0.5f) * step - (bounds.x + bounds.width * 0.5f);
                local.y += centerY - (bounds.y + bounds.height * 0.5f);
                g_TransformPoint(&world, parent, &local, nullptr);
                if (!std::isfinite(world.x) || !std::isfinite(world.y) || !std::isfinite(world.z))
                    return false;
                g_SetPosition(transform, &world, nullptr);
            }
            return true;
        }

        bool ShowCharges(ChargeView& view, const TextView& timer, const Skill& skill)
        {
            void* parent = timer.placement.transform;
            if (!Alive(parent) || !CreateCharges(view, parent, timer.text, skill.maximum)) return false;
            const Vec2 size = timer.placement.size;
            // The diamonds inherit the timer transform. Moving the row or
            // the timer leaves their positions relative to the label intact.
            if (std::fabs(view.layoutSize.x - size.x) > 0.05f || std::fabs(view.layoutSize.y - size.y) > 0.05f)
            {
                view.layoutSize = {};
                if (!LayoutCharges(view, parent)) return false;
                view.layoutSize = size;
            }
            const int first = view.lastAvailable < 0 ? 0 : std::min(view.lastAvailable, skill.available);
            const int last = view.lastAvailable < 0 ? view.maximum : std::max(view.lastAvailable, skill.available);
            for (int i = first; i < last; ++i)
            {
                void* image = view.images[i];
                if (!Alive(image))
                {
                    RemoveCharges(view);
                    return false;
                }
                const Color& color = i < skill.available ? view.enabled : view.disabled;
                g_SetColor(image, &color, nullptr);
            }
            view.lastAvailable = skill.available;
            return SetOverlayVisible(view.transform, view.visible, true);
        }

        void __fastcall HookSetupCharges(void* object, int maximum, void* method)
        {
            g_SetupCharges(object, maximum, method);
            __try
            {
                if (!g_UIFault.load()) RememberChargeSource(object);
            }
            __except (EXCEPTION_EXECUTE_HANDLER) { /* Ignore an unavailable optional template. */ }
        }

        bool GuardShowCharges(ChargeView* view, const TextView* timer, const Skill* skill)
        {
            // The template can disappear during a native HUD rebuild. Losing
            // this optional view must not stop otherwise valid E/Q timers.
            __try { return ShowCharges(*view, *timer, *skill); }
            __except (EXCEPTION_EXECUTE_HANDLER)
            {
                g_ChargeSources.fill(nullptr);
                view->layoutSize = {};
                view->lastAvailable = -1;
                return false;
            }
        }

        bool LabelBounds(void* anchor, void* parent, Rect& bounds, float& depth, bool naturalSize)
        {
            if (!Alive(anchor) || !Alive(parent)) return false;
            Rect rect{};
            g_GetRect(&rect, anchor, nullptr);
            if (TransformBounds(anchor, parent, rect, bounds, depth)) return true;
            if (!naturalSize) return false;
            // A solo on-field row has no sibling template. Its inactive/zero-scale
            // glyph still provides a native Rect and a stable centre in the row.
            if (!std::isfinite(rect.x) || !std::isfinite(rect.y) ||
                !std::isfinite(rect.width) || !std::isfinite(rect.height) ||
                rect.width <= 0 || rect.height <= 0) return false;
            const Vec3 centre{rect.x + rect.width * 0.5f, rect.y + rect.height * 0.5f, 0};
            Vec3 world{}, local{};
            g_TransformPoint(&world, anchor, &centre, nullptr);
            g_InversePoint(&local, parent, &world, nullptr);
            if (!std::isfinite(local.x) || !std::isfinite(local.y) || !std::isfinite(local.z)) return false;
            bounds = {local.x - rect.width * 0.5f, local.y - rect.height * 0.5f, rect.width, rect.height};
            depth = local.z;
            return true;
        }

        bool MeasureLabelBounds(void* component, void* parent, Rect& bounds, float& depth, bool naturalSize)
        {
            __try
            {
                if (!Alive(component)) return false;
                void* transform = g_Transform(component, nullptr);
                if (!LabelBounds(transform, parent, bounds, depth, naturalSize)) return false;
                if (!g_RectTransformClass) g_RectTransformClass = Read<void*>(transform, 0);
                return true;
            }
            __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
        }

        void MeasureOverlay(void* object, void* parent, LabelGeometry* e, LabelGeometry* q, bool naturalSize = false)
        {
            const bool measureE = e && !e->valid;
            const bool measureQ = q && !q->valid;
            if (!measureE && !measureQ) return;

            void* glyph = Read<void*>(object, 0x1B0);
            Rect bounds{};
            float depth = 0;
            if (!MeasureLabelBounds(glyph, parent, bounds, depth, naturalSize)) return;
            const Vec2 size{bounds.width, bounds.height};
            const Vec3 center{bounds.x + bounds.width * 0.5f, bounds.y + bounds.height * 0.5f, depth};
            if (measureQ) *q = {size, center, true};
            if (measureE)
            {
                void* icon = Read<void*>(object, 0x58);
                Rect portrait{};
                float portraitDepth = 0;
                if (!MeasureLabelBounds(icon, parent, portrait, portraitDepth, naturalSize)) return;
                // Use the glyph's height and centre, but keep E clear of both
                // the portrait and the full width of the Q timer.
                const float left = std::fmin(portrait.x, bounds.x - size.x * 0.25f);
                *e = {size, {left - size.y * 0.1f - size.x * 0.75f, center.y, center.z}, true};
            }
        }

        RowGeometry MeasureRowGeometry(void* object, bool needE, bool needQ)
        {
            RowGeometry geometry;
            if (!needE && !needQ) return geometry;
            void* parent = g_Transform(object, nullptr);
            if (!Alive(parent)) return geometry;
            geometry.parent = parent;
            auto* e = needE ? &geometry.e : nullptr;
            auto* q = needQ ? &geometry.q : nullptr;
            const auto needsGeometry = [&] { return (e && !e->valid) || (q && !q->valid); };
            MeasureOverlay(object, parent, e, q);
            if (needsGeometry())
            {
                void* controller = g_Controller.load();
                void* list = controller ? Read<void*>(controller, g_Native->layout.TeamRows) : nullptr;
                const int count = list ? Read<int>(list, 0x18) : 0;
                // Use the same prefab's local geometry, never a teammate's world
                // position. The current row's own transform still selects its slot.
                for (int i = 0; i < count && count <= 32 && needsGeometry(); ++i)
                {
                    void* peer = ListEntry(list, i);
                    if (peer == object || !Alive(peer)) continue;
                    void* peerObject = g_GameObject(peer, nullptr);
                    if (!Alive(peerObject) || !g_GetActiveInHierarchy(peerObject, nullptr)) continue;
                    MeasureOverlay(peer, g_Transform(peer, nullptr), e, q);
                }
                if (needsGeometry()) MeasureOverlay(object, parent, e, q, true);
            }
            if (!geometry.e.valid && !geometry.q.valid) return geometry;
            // CenterOverlay uses fixed center anchors and pivot. Unity uses
            // a zero anchor origin when the parent is a plain Transform.
            Rect rect{};
            if (g_RectTransformClass && Read<void*>(parent, 0) == g_RectTransformClass)
                g_GetRect(&rect, parent, nullptr);
            for (auto* label : {&geometry.e, &geometry.q})
            {
                if (!label->valid) continue;
                label->size.x *= 1.5f;
                auto& position = label->position;
                position.x -= rect.x + rect.width * 0.5f;
                position.y -= rect.y + rect.height * 0.5f;
                label->valid = std::isfinite(label->size.x) && std::isfinite(label->size.y) &&
                    std::isfinite(position.x) && std::isfinite(position.y) && std::isfinite(position.z);
            }
            return geometry;
        }

        RowGeometry GuardRowGeometry(void* object, Row& row, bool needE, bool needQ)
        {
            if (!needE && !needQ) return {};
            const bool haveE = !needE || row.geometryCache.e.valid;
            const bool haveQ = !needQ || row.geometryCache.q.valid;
            if (row.geometryRefreshCountdown > 0 && haveE && haveQ && Alive(row.geometryCache.parent))
            {
                --row.geometryRefreshCountdown;
                return row.geometryCache;
            }
            // The row or a fallback peer can disappear during a HUD rebuild.
            __try
            {
                const auto measured = MeasureRowGeometry(object,
                    needE || row.geometryCache.e.valid, needQ || row.geometryCache.q.valid);
                if (Alive(measured.parent) && (measured.e.valid || measured.q.valid))
                {
                    row.geometryCache = measured;
                    row.geometryRefreshCountdown = 120;
                }
                return measured;
            }
            __except (EXCEPTION_EXECUTE_HANDLER) { row.geometryRefreshCountdown = 0; return {}; }
        }

        bool PlaceLabel(OverlayPlacement& placement, const Vec2& size, const Vec3& position)
        {
            if (!Alive(placement.transform)) return false;
            const bool firstPlacement = placement.revision == 0;
            const auto& previous = placement.anchoredPosition;
            const auto moved = [](float a, float b) { return std::fabs(a - b) > 0.05f; };
            const bool sizeChanged = firstPlacement || moved(placement.size.x, size.x) || moved(placement.size.y, size.y);
            const bool positionChanged = firstPlacement ||
                moved(previous.x, position.x) || moved(previous.y, position.y) || moved(previous.z, position.z);
            if (sizeChanged) g_SetSize(placement.transform, size, nullptr);
            if (positionChanged) g_SetAnchoredPosition3D(placement.transform, &position, nullptr);
            if (sizeChanged || positionChanged)
            {
                placement.size = size;
                placement.anchoredPosition = position;
                ++placement.revision;
            }
            return true;
        }

        bool FindTrackParts(void* row, void* label, void* transform, void*& ring, void*& image, void*& mask)
        {
            ring = FindCooldownRing(transform);
            if (!Alive(ring)) return false;
            void* ringObject = g_GameObject(ring, nullptr);
            if (!Alive(ringObject)) return false;
            image = RingImage(ring);
            mask = FindCooldownMask(ring, label, row);
            return Alive(image) && Alive(mask);
        }

        // Burst overlay tuning; fill, off-CD icon, and ready ring inherit native burst-ready icon parameters.
        constexpr float kBurstBackdropAlpha = 0.10f;        // Dark circular backdrop alpha behind the burst fill (0.0 disables).
        constexpr float kBurstFullRingCoolingAlpha = 0.50f; // Outer Q ring alpha when energy is ready but Q is cooling.
        constexpr float kBurstIconCoolingAlpha = 0.25f;     // Burst icon alpha multiplier while Q is on cooldown.
        constexpr Color kTrackDefaultColor{0.04f, 0.04f, 0.04f, 0.79f};

        bool PrepareCooldownTrack(CooldownTrack& track, void* object, void* parent,
                                  const LabelGeometry& geometry, bool& ringSetupAvailable)
        {
            if (!geometry.valid) return false;
            if (Alive(track.label) && Alive(track.ring) && Alive(track.image) &&
                Alive(track.mask) && Alive(track.placement.transform))
                return PlaceLabel(track.placement, geometry.size, geometry.position);
            void* source = Read<void*>(object, 0xA0); // MonoTeamBtn._changeAvatarCD
            if (!Alive(source) || track.failedTemplate == source || !ringSetupAvailable) return false;
            ringSetupAvailable = false;
            RemoveCooldownTrack(track);
            track.failedTemplate = source;

            // An incomplete template can be encountered on consecutive HUD
            // updates. Verify its parts before paying for a native clone.
            void* sourceRing = nullptr;
            void* image = nullptr;
            void* mask = nullptr;
            if (!FindTrackParts(object, source, g_Transform(source, nullptr), sourceRing, image, mask)) return false;

            // Keep the native ring and its mask together, including templates
            // that store the mask on the label. The track only draws the arc.
            track.label = CloneOverlay(source, parent, source);
            if (!track.label) return false;
            void* transform = g_Transform(track.label, nullptr);
            if (!FindTrackParts(object, track.label, transform, track.ring, track.image, track.mask))
            {
                RemoveCooldownTrack(track);
                track.failedTemplate = source;
                return false;
            }
            g_SetEnabled(track.label, false, nullptr);
            CenterOverlay(transform);
            track.placement.transform = transform;
            if (!PlaceLabel(track.placement, geometry.size, geometry.position))
            {
                RemoveCooldownTrack(track);
                track.failedTemplate = source;
                return false;
            }
            g_SetEnabled(track.image, true, nullptr);
            g_SetColor(track.image, &kTrackDefaultColor, nullptr);
            g_SetEnabled(track.mask, true, nullptr);
            g_SetMaskReverse(track.mask, !Read<bool>(track.mask, 0x69), nullptr); // SmoothMask.m_ReverseMask
            g_SetActive(g_GameObject(track.ring, nullptr), true, nullptr);
            track.failedTemplate = nullptr;
            return true;
        }

        bool GuardPrepareCooldownTrack(CooldownTrack& track, void* object, void* parent,
                                       const LabelGeometry& geometry, bool& ringSetupAvailable)
        {
            __try { return PrepareCooldownTrack(track, object, parent, geometry, ringSetupAvailable); }
            __except (EXCEPTION_EXECUTE_HANDLER) { RemoveCooldownTrack(track); return false; }
        }

        void ShowCooldownTrack(CooldownTrack& track, float fraction)
        {
            __try
            {
                const bool visible = fraction >= 0;
                if (visible && MaskFillChanged(track.fraction, fraction))
                {
                    g_SetMaskFill(track.mask, fraction, nullptr);
                    track.fraction = fraction;
                }
                SetOverlayVisible(track.label, track.visible, visible);
            }
            __except (EXCEPTION_EXECUTE_HANDLER) { RemoveCooldownTrack(track); }
        }

        void UpdateCooldownTrack(CooldownTrack& track, void* object, void* parent,
                                 const LabelGeometry& geometry, float fraction, bool& ringSetupAvailable)
        {
            const bool prepared = fraction >= 0 && GuardPrepareCooldownTrack(track, object, parent, geometry, ringSetupAvailable);
            ShowCooldownTrack(track, prepared ? fraction : -1.0f);
        }

        Rgba ClampColor(const Color& color)
        {
            return {std::clamp(color.r, 0.0f, 1.0f), std::clamp(color.g, 0.0f, 1.0f),
                    std::clamp(color.b, 0.0f, 1.0f), std::clamp(color.a, 0.0f, 1.0f)};
        }

        bool ReadGraphicColor(void* graphic, Color& out)
        {
            if (!Alive(graphic)) return false;
            Color color{};
            std::memcpy(&color, static_cast<const uint8_t*>(graphic) + 0x24, sizeof(color)); // Graphic.m_Color
            if (!std::isfinite(color.r) || !std::isfinite(color.g) ||
                !std::isfinite(color.b) || !std::isfinite(color.a)) return false;
            out = color;
            return true;
        }

        bool ReadChromaticColor(void* graphic, Color& out, float& chroma)
        {
            Color color{};
            if (!ReadGraphicColor(graphic, color) || color.a <= 0.05f) return false;
            const float hi = std::max({color.r, color.g, color.b});
            const float lo = std::min({color.r, color.g, color.b});
            const float diff = hi - lo;
            if (hi <= 0.05f || diff <= 0.05f) return false;
            out = color;
            chroma = diff;
            return true;
        }

        void ReadNativeElementColor(void* button, void* defaultMask, void* imageType, BurstEnergyView& view)
        {
            // MonoBaseSkillBtn::set_progressFillColor writes ElementReactionStyle.Style.color
            // directly onto both MaxHalo images (0x170, 0x178) and the fill image inside _progressFill.
            for (size_t offset : {size_t{0x170}, size_t{0x178}})
            {
                void* haloImage = Alive(button) ? Read<void*>(button, offset) : nullptr;
                Color color{};
                float chroma = 0;
                if (ReadChromaticColor(haloImage, color, chroma))
                {
                    view.elementColor = ClampColor(color);
                    view.hasElementColor = true;
                    return;
                }
            }
            if (!view.hasElementColor && Alive(defaultMask) && imageType)
            {
                void* defaultObject = g_GameObject(defaultMask, nullptr);
                void* images = Alive(defaultObject) ? g_GetChildComponents(defaultObject, imageType, true, nullptr) : nullptr;
                const auto count = images ? Read<uintptr_t>(images, 0x18) : 0;
                float bestChroma = -1.0f;
                for (uintptr_t i = 0; i < count; ++i)
                {
                    void* image = Read<void*>(images, 0x20 + i * sizeof(void*));
                    Color color{};
                    float chroma = 0;
                    if (ReadChromaticColor(image, color, chroma) && chroma > bestChroma)
                    {
                        bestChroma = chroma;
                        view.elementColor = ClampColor(color);
                        view.hasElementColor = true;
                    }
                }
            }
        }

        void* ResolveBackdropSprite(void* object, void* defaultMask, void* imageType)
        {
            // 1) If _progressFill's SmoothMask uses a Sprite mask (Type::Sprite == 4), its m_Sprite (+0x28) is the circle.
            if (Alive(defaultMask))
            {
                const int maskType = Read<int>(defaultMask, 0x18); // SmoothMask.m_Type
                if (maskType == 4)
                {
                    void* maskSprite = Read<void*>(defaultMask, 0x28); // SmoothMask.m_Sprite
                    if (Alive(maskSprite)) return maskSprite;
                }
                // 2) If SmoothMask performs no shape clipping (Type::Unused == 0), the primary child Image's Sprite is circular.
                if (maskType == 0 && imageType)
                {
                    void* defaultObject = g_GameObject(defaultMask, nullptr);
                    void* images = Alive(defaultObject) ? g_GetChildComponents(defaultObject, imageType, true, nullptr) : nullptr;
                    const auto count = images ? Read<uintptr_t>(images, 0x18) : 0;
                    void* bestSprite = nullptr;
                    float bestChroma = -1.0f;
                    for (uintptr_t i = 0; i < count; ++i)
                    {
                        void* image = Read<void*>(images, 0x20 + i * sizeof(void*));
                        if (!Alive(image) || !g_GetEnabled(image, nullptr)) continue;
                        void* sprite = g_GetIconSprite(image, nullptr);
                        if (!Alive(sprite)) continue;
                        Color tint{};
                        float chroma = 0;
                        if (ReadChromaticColor(image, tint, chroma) && chroma > bestChroma)
                        {
                            bestChroma = chroma;
                            bestSprite = sprite;
                        }
                        else if (!bestSprite)
                        {
                            bestSprite = sprite;
                        }
                    }
                    if (Alive(bestSprite)) return bestSprite;
                }
            }
            // 3) Fallback: MonoTeamBtn._talentCDBgImage (+0xD0 on CN & OS 7.3) is a guaranteed circular disc Image.
            void* talentBg = Alive(object) ? Read<void*>(object, 0xD0) : nullptr;
            void* talentSprite = Alive(talentBg) ? g_GetIconSprite(talentBg, nullptr) : nullptr;
            return Alive(talentSprite) ? talentSprite : nullptr;
        }

        void PrepareBurstBackdrop(Row& row, void* object, void* defaultMask, void* imageType, void* parent)
        {
            if (kBurstBackdropAlpha <= 0.0f) return;
            void* sprite = ResolveBackdropSprite(object, defaultMask, imageType);
            if (!Alive(sprite)) return;
            // Clone a plain leaf UI.Image (never _progressFill's additive SmoothMask material) and clear
            // m_Material to nullptr so Unity renders standard alpha-blended UI/Default black darkening.
            void* templateImage = Read<void*>(object, 0x1B0);
            if (!Alive(templateImage)) return;
            auto& view = row.energy;
            view.backdrop = CloneOverlay(templateImage, parent, row.qTrack.label);
            if (!view.backdrop) return;
            CenterOverlay(g_Transform(view.backdrop, nullptr));
            g_SetIconSprite(view.backdrop, sprite, nullptr);
            g_SetMaterial(view.backdrop, nullptr, nullptr);
            const Color dark{0.0f, 0.0f, 0.0f, std::clamp(kBurstBackdropAlpha, 0.0f, 1.0f)};
            g_SetColor(view.backdrop, &dark, nullptr);
            g_SetEnabled(view.backdrop, true, nullptr);
        }

        bool PrepareBurstEnergy(Row& row, void* object, void* button, void* defaultMask, void* mask, bool specialMask, void* parent)
        {
            auto& view = row.energy;
            if (view.avatarGuid == row.guid)
            {
                // The tint and artwork belong to this avatar. Keep a cached special-energy
                // clone when switching on-field clears the native decorator, while allowing
                // an upgrade from the generic fallback mask once the special mask appears.
                const bool upgradeToSpecial = specialMask && !view.usingSpecialMask;
                if (!upgradeToSpecial && Alive(view.mask) &&
                    (view.sourceMask == mask || Alive(g_Transform(view.mask, nullptr))))
                {
                    if (specialMask == view.usingSpecialMask) view.sourceMask = mask;
                    return true;
                }
                if (!upgradeToSpecial && !view.mask && view.sourceMask == mask) return false;
            }
            RemoveBurstEnergy(view);
            row.qTrack.tintGuid = 0;

            void* sourceTransform = g_Transform(mask, nullptr);
            if (!Alive(sourceTransform)) return false;
            Rect nativeRect{};
            g_GetRect(&nativeRect, sourceTransform, nullptr);
            if (!std::isfinite(nativeRect.width) || !std::isfinite(nativeRect.height) ||
                nativeRect.width <= 0 || nativeRect.height <= 0) return false;
            view.sourceMask = mask;
            view.avatarGuid = row.guid;
            view.usingSpecialMask = specialMask;

            // Instantiate the native charge artwork, separate from the battle button.
            view.mask = CloneOverlay(mask, parent, row.qTrack.label);
            if (!view.mask) return false;
            void* fillObject = g_GameObject(view.mask, nullptr);
            void* transform = g_Transform(view.mask, nullptr);
            CenterOverlay(transform);
            g_SetSize(transform, {nativeRect.width, nativeRect.height}, nullptr);
            void* imageType = Read<void*>(reinterpret_cast<void*>(g_Base), g_Native->ChargeImageType);
            void* images = imageType ? g_GetChildComponents(fillObject, imageType, true, nullptr) : nullptr;
            const auto count = images ? Read<uintptr_t>(images, 0x18) : 0;
            float bestChroma = -1.0f;
            for (uintptr_t i = 0; i < count; ++i)
            {
                void* image = Read<void*>(images, 0x20 + i * sizeof(void*));
                if (!Alive(image)) continue;
                Rect part{};
                float depth = 0;
                if (!g_GetEnabled(image, nullptr) || !ImageBounds(image, transform, part, depth)) continue;
                // Preserve the native burst-ready fill's exact Graphic.color (RGB & alpha), sprite, and material.
                Color tint{};
                float chroma = 0;
                if (ReadChromaticColor(image, tint, chroma) && chroma > bestChroma)
                {
                    bestChroma = chroma;
                    view.elementColor = ClampColor(tint);
                    view.hasElementColor = true;
                }
                auto& artwork = view.artwork;
                if (artwork.width == 0)
                {
                    artwork = part;
                    view.artworkDepth = depth;
                }
                else
                {
                    const float right = std::max(artwork.x + artwork.width, part.x + part.width);
                    const float top = std::max(artwork.y + artwork.height, part.y + part.height);
                    artwork.x = std::min(artwork.x, part.x);
                    artwork.y = std::min(artwork.y, part.y);
                    artwork.width = right - artwork.x;
                    artwork.height = top - artwork.y;
                }
            }
            if (view.artwork.width == 0)
            {
                RemoveOverlay(view.mask);
                view.mask = nullptr;
                view.hasElementColor = false;
                view.usingSpecialMask = false;
                return false;
            }
            ReadNativeElementColor(button, defaultMask, imageType, view);
            PrepareBurstBackdrop(row, object, defaultMask, imageType, parent);
            g_SetEnabled(view.mask, true, nullptr);
            return true;
        }

        void AlignBurstArtwork(void* transform, const Rect& artwork, float artworkDepth,
                               void* parent, const Vec3& ringCentre)
        {
            // The measured ring centre is row-local. SetPosition uses world coordinates
            // and does not add the RectTransform's centre anchor a second time.
            const Vec3 origin{}, artworkCentre{artwork.x + artwork.width * 0.5f,
                artwork.y + artwork.height * 0.5f, artworkDepth};
            Vec3 worldTarget{}, worldOrigin{}, worldArtwork{};
            g_TransformPoint(&worldTarget, parent, &ringCentre, nullptr);
            g_TransformPoint(&worldOrigin, transform, &origin, nullptr);
            g_TransformPoint(&worldArtwork, transform, &artworkCentre, nullptr);
            const Vec3 aligned{worldTarget.x + (worldOrigin.x - worldArtwork.x),
                worldTarget.y + (worldOrigin.y - worldArtwork.y), worldTarget.z + (worldOrigin.z - worldArtwork.z)};
            g_SetPosition(transform, &aligned, nullptr);
        }

        bool PlaceBurstEnergy(BurstEnergyView& view, void* parent, const CooldownTrack& track)
        {
            Rect bounds{};
            float depth = 0;
            if (!ImageBounds(track.image, parent, bounds, depth) && !BoundsInRow(track.ring, parent, bounds, depth))
                return false;
            const Vec3 centre{bounds.x + bounds.width * 0.5f, bounds.y + bounds.height * 0.5f, depth};

            void* transform = g_Transform(view.mask, nullptr);
            const auto& artwork = view.artwork;
            // Fit the inner edge of the 7.3 ring, allowing for both the sprite padding and the stroke.
            constexpr float fillInset = 0.65f;
            const Vec3 scale{bounds.width * fillInset / artwork.width, bounds.height * fillInset / artwork.height, 1};
            g_SetScale(transform, &scale, nullptr);
            AlignBurstArtwork(transform, artwork, view.artworkDepth, parent, centre);
            if (Alive(view.backdrop))
            {
                void* backdropTransform = g_Transform(view.backdrop, nullptr);
                const Vec3 unit{1, 1, 1};
                g_SetScale(backdropTransform, &unit, nullptr);
                const float diameter = std::min(bounds.width, bounds.height) * fillInset;
                g_SetSize(backdropTransform, {diameter, diameter}, nullptr);
                Rect backdropArtwork{};
                float backdropDepth = 0;
                if (ImageBounds(view.backdrop, backdropTransform, backdropArtwork, backdropDepth) &&
                    backdropArtwork.width > 0 && backdropArtwork.height > 0)
                {
                    const Vec3 backdropScale{bounds.width * fillInset / backdropArtwork.width,
                        bounds.height * fillInset / backdropArtwork.height, 1};
                    g_SetScale(backdropTransform, &backdropScale, nullptr);
                    AlignBurstArtwork(backdropTransform, backdropArtwork, backdropDepth, parent, centre);
                }
                else
                {
                    GuardRemoveOverlay(view.backdrop);
                    view.backdrop = nullptr;
                    view.backdropVisible = false;
                }
            }
            view.trackRing = track.ring;
            view.trackRevision = track.placement.revision;
            return true;
        }

        float ReadBurstEnergy(Row::EnergySample& sample, void* component, void* skill, bool& ready)
        {
            ready = false;
            if (!component || !skill || g_EnergyFault) return -1.0f;
            const auto& layout = g_Native->layout;
            void* config = Read<void*>(skill, layout.SkillConfig);
            if (!config) return -1.0f;
            const int type = Read<int>(config, layout.SpecialEnergyType);
            constexpr int mavuika = 1, skirk = 2;
            const bool special = type == mavuika || type == skirk;
            if (!special && (type || Read<int>(config, layout.OtherSpecialEnergyType)))
                return -1.0f;
            const float readyThreshold = special ? 0.4999f : 0.9999f;
            // A redirected ordinary getter can depend on additional state.
            if (!special && Read<uint8_t>(reinterpret_cast<void*>(g_Base), layout.BurstEnergyRedirectFlag) == 1)
            {
                sample.properties = nullptr;
                sample.type = 0;
                const float ratio = g_GetBurstEnergy(component, nullptr);
                const float clamped = std::isfinite(ratio) ? std::clamp(ratio, 0.0f, 1.0f) : -1.0f;
                ready = clamped >= readyThreshold;
                return clamped;
            }
            const auto* props = Read<const uint8_t*>(component, layout.FightProperties);
            if (!props) return special ? -1.0f : 0.0f;
            Encoded current{}, capacity{};
            std::memcpy(&current, props + (special ? layout.CurrentSpecialEnergy : layout.CurrentEnergy), sizeof(current));
            if (!special) std::memcpy(&capacity, props + layout.EnergyCapacity, sizeof(capacity));
            if (props == sample.properties && type == sample.type &&
                !std::memcmp(&current, &sample.current, sizeof(current)) &&
                !std::memcmp(&capacity, &sample.capacity, sizeof(capacity)))
            {
                ready = sample.ratio >= readyThreshold;
                return sample.ratio;
            }
            const float ratio = special ? g_DecodeFloat(&current, nullptr) / (type == mavuika ? 200.0f : 100.0f)
                                        : g_GetBurstEnergy(component, nullptr);
            sample = {props, type, std::isfinite(ratio) ? std::clamp(ratio, 0.0f, 1.0f) : -1.0f, current, capacity};
            ready = sample.ratio >= readyThreshold;
            return sample.ratio;
        }

        void StopBurstEnergy()
        {
            if (!g_EnergyFault) Support::Log("Burst energy display stopped after an invalid native object.");
            g_EnergyFault = true;
        }

        float GuardReadBurstEnergy(Row::EnergySample& sample, void* component, void* skill, bool& ready)
        {
            __try { return ReadBurstEnergy(sample, component, skill, ready); }
            __except (EXCEPTION_EXECUTE_HANDLER)
            {
                StopBurstEnergy();
                ready = false;
                return -1.0f;
            }
        }

        bool UpdateBurstFill(Row& row, void* object, void* parent, float fraction)
        {
            const auto& track = row.qTrack;
            if (!Alive(track.ring) || !Alive(parent)) return false;
            void* button = Read<void*>(object, 0x50); // MonoTeamBtn._energySkillButton
            void* defaultMask = Alive(button) ? Read<void*>(button, 0x58) : nullptr; // MonoBaseSkillBtn._progressFill
            auto& view = row.energy;
            void* mask = defaultMask;
            bool specialMask = false;
            // Mavuika (type == 1) replaces _progressFill with the active decorator mask (CN +0x10, OS +0x38).
            if (row.sample.type == 1 && Alive(button) && Alive(defaultMask))
            {
                void* decorator = Read<void*>(button, 0x128); // MonoBaseSkillBtn.DCMINPDDNEG
                void* candidate = decorator ? Read<void*>(decorator, g_Native->layout.SpecialEnergyMask) : nullptr;
                if (Alive(candidate) && candidate != defaultMask && candidate != view.failedSpecialMask &&
                    g_GameObject(candidate, nullptr) != g_GameObject(button, nullptr) &&
                    Read<int>(candidate, 0x4C) == Read<int>(defaultMask, 0x4C))
                {
                    mask = candidate;
                    specialMask = true;
                }
            }
            if (!Alive(mask) || (view.sourceMask != mask &&
                g_GameObject(mask, nullptr) == g_GameObject(button, nullptr))) return false;
            if (!PrepareBurstEnergy(row, object, button, defaultMask, mask, specialMask, parent))
            {
                if (!specialMask) return false;
                void* failedSpecial = mask;
                if (!Alive(defaultMask) ||
                    g_GameObject(defaultMask, nullptr) == g_GameObject(button, nullptr) ||
                    !PrepareBurstEnergy(row, object, button, defaultMask, defaultMask, false, parent))
                {
                    view.failedSpecialMask = failedSpecial;
                    return false;
                }
                view.failedSpecialMask = failedSpecial;
            }
            if (view.trackRing != track.ring || view.trackRevision != track.placement.revision)
            {
                if (!PlaceBurstEnergy(view, parent, track)) return false;
            }
            if (MaskFillChanged(view.fraction, fraction))
            {
                g_SetMaskFill(view.mask, fraction, nullptr);
                view.fraction = fraction;
            }
            return true;
        }

        bool NativeBurstReadyVisible(void* object, void* parent)
        {
            if (!g_IsEnergySkillButtonActive(object, nullptr)) return false;
            void* glyph = Read<void*>(object, 0x1B0); // Native QTE button's skill icon.
            if (!Alive(glyph) || !g_GetEnabled(glyph, nullptr) || !Alive(g_GetIconSprite(glyph, nullptr))) return false;
            void* glyphObject = g_GameObject(glyph, nullptr);
            if (!Alive(glyphObject) || !g_GetActiveInHierarchy(glyphObject, nullptr)) return false;
            void* group = Read<void*>(object, 0x1C0); // CanvasGroup of _qteButton.
            if (Alive(group) && g_GetEnabled(group, nullptr) && g_GetCanvasGroupAlpha(group, nullptr) <= 0.0f) return false;
            Rect bounds{};
            float depth = 0;
            return MeasureLabelBounds(glyph, parent, bounds, depth, false);
        }

        bool PrepareBurstIcon(Row& row, void* object, void* parent, bool cooling)
        {
            auto& icon = row.icon;
            __try
            {
                void* source = Read<void*>(object, 0x1B0);
                void* sprite = Alive(source) ? g_GetIconSprite(source, nullptr) : nullptr;
                if (!Alive(sprite)) return false;
                if (!Alive(icon.image))
                {
                    if (icon.failedSprite == sprite) return false;
                    icon = {};
                    icon.image = CloneOverlay(source, parent, row.qTrack.label);
                    if (!icon.image) { icon.failedSprite = sprite; return false; }
                    CenterOverlay(g_Transform(icon.image, nullptr));
                    g_SetEnabled(icon.image, true, nullptr);
                }
                if (icon.sprite != sprite)
                {
                    g_SetIconSprite(icon.image, sprite, nullptr);
                    icon.sprite = sprite;
                    icon.ring = nullptr; // The replacement sprite may have different padding.
                }
                if (icon.ring != row.qTrack.ring || icon.revision != row.qTrack.placement.revision)
                {
                    Rect bounds{};
                    float depth = 0;
                    if (!ImageBounds(row.qTrack.image, parent, bounds, depth) &&
                        !BoundsInRow(row.qTrack.ring, parent, bounds, depth)) return false;
                    const float size = std::min(bounds.width, bounds.height) * 0.58f;
                    const Vec3 centre{bounds.x + bounds.width * 0.5f, bounds.y + bounds.height * 0.5f, depth};
                    void* transform = g_Transform(icon.image, nullptr);
                    g_SetSize(transform, {size, size}, nullptr);
                    Rect artwork{};
                    float artworkDepth = 0;
                    if (!ImageBounds(icon.image, transform, artwork, artworkDepth)) return false;
                    AlignBurstArtwork(transform, artwork, artworkDepth, parent, centre);
                    icon.ring = row.qTrack.ring;
                    icon.revision = row.qTrack.placement.revision;
                }
                Color raw{};
                Rgba target{1, 1, 1, 1};
                if (ReadGraphicColor(source, raw) && raw.a > 0.01f)
                    target = ClampColor(raw);
                if (cooling) target.a = std::clamp(target.a * kBurstIconCoolingAlpha, 0.0f, 1.0f);
                if (icon.color.r != target.r || icon.color.g != target.g ||
                    icon.color.b != target.b || icon.color.a != target.a)
                {
                    const Color color{target.r, target.g, target.b, target.a};
                    g_SetColor(icon.image, &color, nullptr);
                    icon.color = target;
                }
                return true;
            }
            __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
        }

        void UpdateBurstOverlay(Row& row, void* object, const RowGeometry& geometry,
                                float cooldown, float energy, bool energyReady, bool alwaysShowIcon, bool& ringSetupAvailable)
        {
            __try
            {
                if (g_EnergyFault && (row.energy.mask || row.energy.backdrop)) RemoveBurstEnergy(row.energy);
                const bool nativeIcon = (energy >= 0 || alwaysShowIcon) &&
                    NativeBurstReadyVisible(object, geometry.parent);
                const bool showEnergy = energy >= 0 && !nativeIcon;
                const bool showIcon = alwaysShowIcon && !nativeIcon;
                void* previousTrack = row.qTrack.label;
                void* previousBackdrop = row.energy.backdrop;
                void* previousFill = row.energy.mask;
                void* previousIcon = row.icon.image;
                const bool prepared = (cooldown >= 0 || showEnergy || showIcon) &&
                    GuardPrepareCooldownTrack(row.qTrack, object, geometry.parent, geometry.q, ringSetupAvailable);
                const bool visible = prepared && showEnergy && UpdateBurstFill(row, object, geometry.parent, energy);
                const bool iconVisible = prepared && showIcon &&
                    PrepareBurstIcon(row, object, geometry.parent, cooldown >= 0);
                // Restore draw order only when a new sibling was instantiated:
                // qTrack < backdrop < energy fill < burst icon < Q timer text.
                const bool trackCreated = previousTrack != row.qTrack.label;
                const bool backdropCreated = previousBackdrop != row.energy.backdrop;
                const bool fillCreated = previousFill != row.energy.mask;
                const bool iconCreated = previousIcon != row.icon.image;
                if (trackCreated && !backdropCreated && Alive(row.energy.backdrop))
                    g_SetAsLastSibling(g_Transform(row.energy.backdrop, nullptr), nullptr);
                if ((trackCreated || backdropCreated) && Alive(row.energy.mask))
                    g_SetAsLastSibling(g_Transform(row.energy.mask, nullptr), nullptr);
                if ((trackCreated || backdropCreated || fillCreated) && Alive(row.icon.image))
                    g_SetAsLastSibling(g_Transform(row.icon.image, nullptr), nullptr);
                if ((trackCreated || backdropCreated || fillCreated || iconCreated) && Alive(row.q.text))
                    g_SetAsLastSibling(g_Transform(row.q.text, nullptr), nullptr);
                // An inverted mask at zero fills the entire track after cooldown.
                const float track = cooldown >= 0 ? cooldown : (visible || iconVisible ? 0.0f : -1.0f);
                ShowCooldownTrack(row.qTrack, prepared ? track : -1.0f);
                if (Alive(row.qTrack.image))
                {
                    const int wantTintMode = (visible && energyReady) ? (cooldown >= 0 ? 1 : 2) : 0;
                    const uint64_t wantGuid = wantTintMode ? row.guid : 0;
                    if (row.qTrack.tintMode != wantTintMode || row.qTrack.tintGuid != wantGuid)
                    {
                        Color ringColor = kTrackDefaultColor;
                        if (wantTintMode)
                        {
                            const Rgba c = row.energy.hasElementColor ? row.energy.elementColor : Rgba{1.0f, 1.0f, 1.0f, 1.0f};
                            const float alpha = wantTintMode == 1 ? std::clamp(kBurstFullRingCoolingAlpha, 0.0f, 1.0f) : c.a;
                            ringColor = {c.r, c.g, c.b, alpha};
                        }
                        g_SetColor(row.qTrack.image, &ringColor, nullptr);
                        row.qTrack.tintMode = wantTintMode;
                        row.qTrack.tintGuid = wantGuid;
                    }
                }
                const bool showFill = visible && row.qTrack.visible;
                SetOverlayVisible(row.energy.backdrop, row.energy.backdropVisible, showFill && Alive(row.energy.backdrop));
                SetOverlayVisible(row.energy.mask, row.energy.visible, showFill);
                SetOverlayVisible(row.icon.image, row.icon.visible, iconVisible && row.qTrack.visible);
            }
            __except (EXCEPTION_EXECUTE_HANDLER)
            {
                StopBurstEnergy();
                RemoveBurstEnergy(row.energy);
                RemoveBurstIcon(row.icon);
                UpdateCooldownTrack(row.qTrack, object, geometry.parent, geometry.q, cooldown, ringSetupAvailable);
            }
        }

        bool UpdateTimer(TextView& view, const Skill& skill, const char* text, void* object, void* parent,
                         const LabelGeometry& geometry, bool& ringSetupAvailable)
        {
            if (!*text || !geometry.valid) return ShowText(view, nullptr);
            void* source = Read<void*>(object, 0xA0);
            if (!Alive(view.text) || !Alive(view.placement.transform) || !view.ringAttempted)
            {
                if (!Alive(source) || source == view.failedTemplate || !ringSetupAvailable)
                    return ShowText(view, nullptr);
                ringSetupAvailable = false;
            }
            if (!CreateText(view, source, parent) ||
                !PlaceLabel(view.placement, geometry.size, geometry.position)) return ShowText(view, nullptr);
            GuardShowRing(&view, &skill, object);
            return ShowText(view, text);
        }

        RowDisplay ReadRowDisplay(Row& row, void* component, const Config::Settings& settings)
        {
            RowDisplay display;
            display.alwaysShowBurstIcon = settings.alwaysShowBurstIcon;
            if (settings.elementalSkill && ReadCooldown(ResolveSkill(component, 1), row.eSample, display.e) &&
                Format(display.e, row.eSample, display.eText))
            {
                display.showCharges = settings.chargeIndicators && ReadCharges(row.eChargeSample, display.e) && display.e.maximum > 1;
            }
            void* qState = settings.elementalBurst || settings.burstEnergy ? ResolveSkill(component, 4) : nullptr;
            if (settings.elementalBurst && ReadCooldown(qState, row.qSample, display.q))
                Format(display.q, row.qSample, display.qText);
            if (settings.burstEnergy)
                display.energy = GuardReadBurstEnergy(row.sample, component, qState, display.energyReady);
            return display;
        }

        void RenderRow(void* object, Row& row, const RowDisplay& display)
        {
            // Split cold E/Q ring setup across row updates. Live overlays bypass this gate.
            bool ringSetupAvailable = true;
            const auto geometry = GuardRowGeometry(object, row, display.eText[0] != 0,
                display.qText[0] || display.energy >= 0 || display.alwaysShowBurstIcon);
            void* parent = geometry.parent;
            // Both labels are children of the row, so a natively hidden Q
            // button or swap-CD parent cannot hide our cooldown label.
            const bool visibleE = UpdateTimer(row.e, display.e, display.eText, object, parent, geometry.e, ringSetupAvailable);
            UpdateCooldownTrack(row.eTrack, object, parent, geometry.e, visibleE ? display.e.fraction : -1.0f, ringSetupAvailable);
            if (!visibleE || !display.showCharges || !GuardShowCharges(&row.charges, &row.e, &display.e))
                HideCharges(row.charges);
            const bool visibleQ = UpdateTimer(row.q, display.q, display.qText, object, parent, geometry.q, ringSetupAvailable);
            UpdateBurstOverlay(row, object, geometry, visibleQ ? display.q.fraction : -1.0f, display.energy,
                display.energyReady, display.alwaysShowBurstIcon, ringSetupAvailable);
        }

        void UpdateView(void* object, Row& row)
        {
            const auto settings = Config::Get();
            if ((!settings.elementalSkill && !settings.elementalBurst && !settings.burstEnergy &&
                !settings.alwaysShowBurstIcon) || g_UIFault.load())
            {
                ClearView(row);
                return;
            }
            const auto guid = Read<uint64_t>(object, 0x178);
            void* component = Read<void*>(object, 0x188);
            void* avatar = component ? Read<void*>(component, 0x28) : nullptr;
            // Never clear on transient identity changes: switching characters
            // reuses the row and its overlays. While party data is briefly
            // unavailable, keep the last view instead of blanking it.
            if (!guid || !PartyAvatar(object, avatar, guid))
                return;
            AdoptRow(object, row, guid);
            RenderRow(object, row, ReadRowDisplay(row, component, settings));
            row.pendingSpriteButton = (row.e.failedTemplate || row.q.failedTemplate ||
                (row.energy.sourceMask && !row.energy.mask) || row.energy.failedSpecialMask ||
                row.eTrack.failedTemplate || row.qTrack.failedTemplate ||
                row.icon.failedSprite) ? Read<void*>(object, 0x50) : nullptr;
        }

        void GuardRemove(TextView* view)
        {
            __try { RemoveText(*view); }
            __except (EXCEPTION_EXECUTE_HANDLER) { *view = {}; g_UIFault.store(true); }
        }

        void GuardRemoveCharges(ChargeView* view)
        {
            __try { RemoveCharges(*view); }
            __except (EXCEPTION_EXECUTE_HANDLER) { view->transform = nullptr; g_UIFault.store(true); }
        }

        void GuardClear(Row* row)
        {
            // Clean each overlay independently if a retained Unity object is stale.
            GuardRemoveCharges(&row->charges);
            RemoveCooldownTrack(row->eTrack);
            RemoveCooldownTrack(row->qTrack);
            RemoveBurstEnergy(row->energy);
            RemoveBurstIcon(row->icon);
            GuardRemove(&row->e);
            GuardRemove(&row->q);
        }

        void GuardView(void* object, Row* row, bool fromTeamUpdate)
        {
            __try
            {
                // The controller already checked that this paused row is active in the hierarchy.
                // A row that disabled itself during its own native Update must wait for that path.
                if (fromTeamUpdate || g_GetEnabled(object, nullptr)) UpdateView(object, *row);
            }
            __except (EXCEPTION_EXECUTE_HANDLER)
            {
                if (!g_UIFault.exchange(true))
                    Support::Log("Skill cooldown HUD stopped after an invalid native object.");
                GuardClear(row);
            }
        }

        Row& RefreshRow(void* object, uint64_t guid)
        {
            Row& row = g_Rows[object];
            AdoptRow(object, row, guid);
            return row;
        }

        void __fastcall HookSkillSpriteLoaded(void* button, void* sprite, void* method)
        {
            g_SkillSpriteLoaded(button, sprite, method);
            if (!sprite || !button) return;
            // Unity has just applied the sprite. Defer any clone creation to the next row update.
            for (auto& entry : g_Rows)
                if (entry.second.pendingSpriteButton == button) RetryMissingTemplates(entry.second);
        }

        void __fastcall HookSetup(void* object, uint64_t guid, void* method)
        {
            g_Setup(object, guid, method);
            RetryMissingTemplates(RefreshRow(object, guid));
        }

        void __fastcall HookBind(void* controller, void* object, int slot, uint64_t guid,
                                 bool first, bool second, void* method)
        {
            g_Bind(controller, object, slot, guid, first, second, method);
            {
                std::lock_guard<std::mutex> lock(g_PartyMutex);
                g_Controller.store(controller);
            }
            RetryMissingTemplates(RefreshRow(object, guid));
        }

        void DiscoverRow(void* object)
        {
            __try
            {
                const auto guid = Read<uint64_t>(object, 0x178);
                if (guid) RefreshRow(object, guid);
            }
            __except (EXCEPTION_EXECUTE_HANDLER) { g_UIFault.store(true); }
        }

        void RefreshDisabledRows(void* controller)
        {
            void* list = Read<void*>(controller, g_Native->layout.TeamRows);
            const int count = list ? Read<int>(list, 0x18) : 0;
            if (count < 0 || count > 32) return;
            for (int i = 0; i < count; ++i)
            {
                void* object = ListEntry(list, i);
                if (!Alive(object) || g_GetEnabled(object, nullptr)) continue;
                const auto guid = Read<uint64_t>(object, 0x178);
                // Discover the current row even when attaching after HUD setup,
                // including a one-character party with no enabled row callbacks.
                Row* row = nullptr;
                if (guid && !g_UIFault.load())
                    row = &RefreshRow(object, guid);
                else
                {
                    const auto it = g_Rows.find(object);
                    if (it != g_Rows.end()) row = &it->second;
                }
                if (!row) continue;
                if (!Alive(row->cachedGameObject)) row->cachedGameObject = g_GameObject(object, nullptr);
                void* gameObject = row->cachedGameObject;
                const bool hidden = !guid || !Alive(gameObject) ||
                    !g_GetActiveInHierarchy(gameObject, nullptr);
                // A hidden row keeps its overlays: they hide with the parent
                // and return instantly. Clearing here flickered the display
                // during combat and fed the rebuild storm.
                if (hidden) continue;
                GuardView(object, row, true);
            }
        }

        void GuardDisabledRows(void* controller)
        {
            __try { RefreshDisabledRows(controller); }
            __except (EXCEPTION_EXECUTE_HANDLER)
            {
                if (!g_UIFault.exchange(true))
                    Support::Log("Skill cooldown HUD stopped after an invalid team list.");
                for (auto& entry : g_Rows) GuardClear(&entry.second);
            }
        }

        void __fastcall HookUpdateTeam(void* controller, void* method)
        {
            g_Controller.store(controller);
            // SetupAnimator/FadeOutEnd disable the on-field MonoTeamBtn, so
            // Unity no longer calls its Update. Refresh only those paused rows
            // from the live UI controller; leave the native behaviour disabled.
            g_UpdateTeam(controller, method);
            GuardDisabledRows(controller);
        }

        void __fastcall HookUpdate(void* object, void* method)
        {
            g_Update(object, method);
            auto it = g_Rows.find(object);
            if (it == g_Rows.end() && !g_UIFault.load())
            {
                // Also support attaching after the native main page is built.
                DiscoverRow(object);
                it = g_Rows.find(object);
            }
            if (it != g_Rows.end()) GuardView(object, &it->second, false);
        }

        void __fastcall HookDisable(void* object, void* method)
        {
            // Keep identity and overlays while the native HUD is hidden:
            // clearing during OnDisable propagation corrupted Unity's
            // activation iteration and made the display flicker in combat.
            g_Disable(object, method);
            const auto it = g_Rows.find(object);
            if (it != g_Rows.end()) RetryMissingTemplates(it->second);
        }

        void __fastcall HookDestroy(void* object, void* method)
        {
            // Clones die with their parent row; avoid SetActive/Destroy inside OnDestroy.
            g_Rows.erase(object);
            RememberParty(object, 0);
            g_Destroy(object, method);
        }

        void* Address(const Patterns::Method& entry)
        {
            if (!entry.bytes || !*entry.bytes || !entry.rva || entry.rva >= g_End - g_Base || g_End - g_Base - entry.rva < 32) return nullptr;
            void* address = reinterpret_cast<void*>(g_Base + entry.rva);
            const bool valid = &entry == &g_Native->SetActive ? Support::SharedSetActive(address, entry.bytes) :
                Support::Match(address, entry.bytes);
            if (!valid)
            {
                char message[96]{};
                sprintf_s(message, "Entry verification failed at RVA 0x%llX.", static_cast<unsigned long long>(entry.rva));
                Support::Log(message);
            }
            return valid ? address : nullptr;
        }

        template<typename T> bool Load(T& function, const Patterns::Method& entry)
        {
            function = reinterpret_cast<T>(Address(entry));
            return function != nullptr;
        }

        bool ImageMatches(const wchar_t* executableName)
        {
            g_Native = nullptr;
            g_End = 0;
            __try
            {
                auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(g_Base);
                if (dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew <= 0 || dos->e_lfanew > 0x1000)
                    return false;
                auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(g_Base + dos->e_lfanew);
                if (nt->Signature != IMAGE_NT_SIGNATURE || nt->FileHeader.Machine != IMAGE_FILE_MACHINE_AMD64 ||
                    nt->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC) return false;
                for (const auto* profile : Patterns::SkillCooldownProfiles)
                {
                    if (_wcsicmp(executableName, profile->executableName) != 0 ||
                        nt->FileHeader.TimeDateStamp != profile->Timestamp ||
                        nt->OptionalHeader.SizeOfImage != profile->ImageSize) continue;
                    g_Native = profile;
                    g_End = g_Base + profile->ImageSize;
                    return true;
                }
                char message[128]{};
                sprintf_s(message, "Unsupported image: timestamp 0x%08lX, size 0x%08lX.",
                    nt->FileHeader.TimeDateStamp, nt->OptionalHeader.SizeOfImage);
                Support::Log(message);
                return false;
            }
            __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
        }
    }

    bool IsSupportedExecutable(const wchar_t* executableName)
    {
        for (const auto* profile : Patterns::SkillCooldownProfiles)
            if (_wcsicmp(executableName, profile->executableName) == 0) return true;
        return false;
    }

    bool Init(const wchar_t* executableName)
    {
        g_Base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
        if (!g_Base || !ImageMatches(executableName))
        {
            Support::Log("Inactive: skill cooldown functions require a verified CN or OS 7.3 image and layout.");
            return false;
        }
        bool valid = true;
#define LOAD(name, field) valid = Load(field, g_Native->name) && valid
        LOAD(StringNew, g_StringNew);
        LOAD(ResolveSkill, g_Resolve); LOAD(DecodeFloat, g_DecodeFloat); LOAD(DecodeInt, g_DecodeInt);
        LOAD(CloneText, g_Clone); LOAD(DestroyObject, g_DestroyObject);
        LOAD(GetTransform, g_Transform); LOAD(GetGameObject, g_GameObject);
        LOAD(GameObjectTransform, g_ObjectTransform);
        LOAD(GetEnabled, g_GetEnabled); LOAD(GetActiveInHierarchy, g_GetActiveInHierarchy);
        LOAD(SetEnabled, g_SetEnabled); LOAD(SetActive, g_SetActive);
        LOAD(GetRect, g_GetRect); LOAD(SetPosition, g_SetPosition);
        LOAD(SetAnchoredPosition3D, g_SetAnchoredPosition3D);
        LOAD(TransformPoint, g_TransformPoint); LOAD(SetScale, g_SetScale); LOAD(SetSize, g_SetSize);
        LOAD(InverseTransformPoint, g_InversePoint);
        LOAD(SetAnchorMin, g_AnchorMin); LOAD(SetAnchorMax, g_AnchorMax); LOAD(SetPivot, g_Pivot);
        LOAD(SetText, g_SetText); LOAD(SetAlignment, g_Alignment); LOAD(SetRaycast, g_SetRaycast);
        LOAD(FindTransform, g_FindTransform); LOAD(ComponentByType, g_ComponentByType);
        LOAD(ComponentByName, g_ComponentByName); LOAD(SetMaskFill, g_SetMaskFill);
        LOAD(ConcatStrings, g_Concat); LOAD(SetColor, g_SetColor); LOAD(SetMaterial, g_SetMaterial);
        LOAD(GetBurstEnergy, g_GetBurstEnergy); LOAD(GetChildComponents, g_GetChildComponents);
        LOAD(IsEnergySkillButtonActive, g_IsEnergySkillButtonActive); LOAD(GetCanvasGroupAlpha, g_GetCanvasGroupAlpha);
        LOAD(GetIconSprite, g_GetIconSprite); LOAD(SetIconSprite, g_SetIconSprite);
        LOAD(GetBaseType, g_GetBaseType);
        LOAD(SetAsLastSibling, g_SetAsLastSibling);
        LOAD(GetImageDrawingDimensions, g_GetDrawingDimensions);
        LOAD(SetMaskReverse, g_SetMaskReverse);
        LOAD(LocalToWorldMatrix, g_LocalToWorld); LOAD(WorldToLocalMatrix, g_WorldToLocal);
#undef LOAD
        struct Hook { const Patterns::Method* entry; void* replacement; void** original; void* address; };
        Hook hooks[] = {
            {&g_Native->BindTeam, reinterpret_cast<void*>(HookBind), reinterpret_cast<void**>(&g_Bind)},
            {&g_Native->UpdateTeam, reinterpret_cast<void*>(HookUpdateTeam), reinterpret_cast<void**>(&g_UpdateTeam)},
            {&g_Native->SetupRow, reinterpret_cast<void*>(HookSetup), reinterpret_cast<void**>(&g_Setup)},
            {&g_Native->UpdateRow, reinterpret_cast<void*>(HookUpdate), reinterpret_cast<void**>(&g_Update)},
            {&g_Native->DisableRow, reinterpret_cast<void*>(HookDisable), reinterpret_cast<void**>(&g_Disable)},
            {&g_Native->DestroyRow, reinterpret_cast<void*>(HookDestroy), reinterpret_cast<void**>(&g_Destroy)},
            {&g_Native->SetupCharges, reinterpret_cast<void*>(HookSetupCharges), reinterpret_cast<void**>(&g_SetupCharges)},
            {&g_Native->SkillSpriteLoaded, reinterpret_cast<void*>(HookSkillSpriteLoaded), reinterpret_cast<void**>(&g_SkillSpriteLoaded)}
        };
        for (auto& hook : hooks)
        {
            hook.address = Address(*hook.entry);
            valid = hook.address && valid;
        }
        if (!valid)
        {
            Support::Log("Inactive: native entry verification failed; no hooks installed.");
            return false;
        }
        if (MH_Initialize() != MH_OK)
        { Support::Log("Inactive: MinHook initialization failed."); return false; }
        size_t installed = 0;
        for (auto& hook : hooks)
        {
            if (MH_CreateHook(hook.address, hook.replacement, hook.original) != MH_OK)
            {
                while (installed) MH_RemoveHook(hooks[--installed].address);
                Support::Log("Inactive: hook creation failed; partial hooks removed.");
                return false;
            }
            ++installed;
        }
        // Only this plugin's hooks are enabled or rolled back. In particular,
        // never enable/disable another module's MinHook registry globally.
        bool queued = true;
        for (auto& hook : hooks)
            queued = MH_QueueEnableHook(hook.address) == MH_OK && queued;
        if (!queued || MH_ApplyQueued() != MH_OK)
        {
            for (auto& created : hooks) MH_DisableHook(created.address);
            for (auto& created : hooks) MH_RemoveHook(created.address);
            Support::Log("Inactive: hook enabling failed; all DisplayCD hooks rolled back.");
            return false;
        }
        char message[160]{};
        sprintf_s(message, "Eight DisplayCD HUD hooks enabled (%s). Native state is read without changing cooldowns.",
            g_Native->name);
        Support::Log(message);
        return true;
    }
}
