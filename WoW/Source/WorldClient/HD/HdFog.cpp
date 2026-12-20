// SPDX-License-Identifier: GPL-3.0-or-later
// Azeroth Remastered's HdVulkanFog.cpp on GxEffects. The donor fogged its back buffer in place with its own depth;
// here the depth is CopyDepth and the composite writes the shared frame (HdFrame.h). The client's three sun shadow
// bands are bound as engine textures (the backend's are R32F colour targets: the shader's raw-depth path), and there
// is no Cata water plane yet. Layer choice, the constant rows, the march and the blurs are the donor's.
#include "WoW/Source/WorldClient/HD/HdFog.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

#include "Engine/Source/ConsoleBase/ConsoleVar.h"
#include "Engine/Source/Gx/CGxDevice/CGxDevice.h"
#include "Engine/Source/Gx/GxEffects.h"
#include "Engine/Source/Gx/CGxDeviceVulkan/Vulkan/FrameProbe.h"
#include "Engine/Source/Services/Texture.h"
#include "Engine/Source/ShaderEffect/ShadowCache.h"
#include "WoW/Source/DB/Rec/LightRec.h"
#include "WoW/Source/Ui/OptionCVars.h"
#include "WoW/Source/Ui/Visuals.h"
#include "WoW/Source/WorldClient/DayNight.h"
#include "WoW/Source/WorldClient/DayNight__DNInfo.h"
#include "WoW/Source/WorldClient/HD/HdCamera.h"
#include "WoW/Source/WorldClient/HD/HdForever.h"
#include "WoW/Source/WorldClient/HD/HdFrame.h"
#include "WoW/Source/WorldClient/HD/HdSky.h"
#include "WoW/Source/WorldClient/HD/HdStages.h"

namespace {
#include "WoW/Source/WorldClient/HD/Shaders/Spirv.inc"

    struct Row {
        float x = 0, y = 0, z = 0, w = 0;
    };

    // Constant block (std140): donor c0..c33, viewport (offset xy, inverse size zw), extra (projection jitter xy,
    // water plane height z + flag w), flags (x = hdPostfxFogRef mask; a new row is free, 4096B is pre-reserved).
    struct Parameters {
        Row r[34];
        Row viewport;
        Row extra;
        Row flags;
    };
    static_assert(sizeof(Parameters) == 37 * 16, "the constant rows");

    enum Pass : uint32_t { Single, March, Blur, Composite, kPasses };

    struct PendingProbe {
        GxEffects::Readback* read = nullptr;
        uint32_t x = 0, y = 0, width = 0, height = 0;
        char tag[32] = {};
        bool info = false;
        float weight = 0;
        uint64_t frame = 0;
        uint32_t resumes = 0;
    };

    struct State {
        GxEffects::Device* device = nullptr;
        const GxEffects::Program* programs[kPasses] = {};
        GxEffects::Program* probeProgram = nullptr;
        GxEffects::Texture* scatter[2] = {};
        GxEffects::Texture* depth = nullptr;
        GxEffects::Texture* probe = nullptr;
        uint32_t width = 0;
        uint32_t height = 0;
        bool probeDisabled = false;
        bool failed = false;
        std::vector<PendingProbe> pending;
        std::vector<float> scratch;
        char rawInfo[256] = {};
    };

    State s_state;
    CVar* s_enabled = nullptr;
    CVar* s_density = nullptr;
    CVar* s_sun = nullptr;
    CVar* s_ambient = nullptr;
    CVar* s_shadow = nullptr;
    CVar* s_ref = nullptr;
    CVar* s_debug = nullptr;
    CVar* s_info = nullptr;
    CVar* s_depthProbe = nullptr;
    char s_lastInfo[256] = {};
    // Which lights the fog came from this frame, for hdFogInfo: "L<id> s<setting>" with each nearby light's weight.
    char s_sources[160] = {};

    void Source(const LightRec* light, const HD::ForeverFog* fog, float weight) {
        const size_t used = std::strlen(s_sources);
        if (used + 24 >= sizeof s_sources) return;
        std::snprintf(s_sources + used, sizeof s_sources - used, "%sL%d %s%d w%.2f", used ? ", " : "", light->m_id,
                      fog ? "s" : "none", fog ? fog->setting : 0, weight);
    }

    void Info(const char* value) {
        if (s_info && std::strcmp(s_lastInfo, value)) {
            std::strncpy(s_lastInfo, value, sizeof s_lastInfo - 1);
            s_info->Set(s_lastInfo, true, false, false, false);
        }
    }

    float Clamp(float x, float lo, float hi) { return std::isfinite(x) ? std::clamp(x, lo, hi) : lo; }

    struct DepthStats {
        uint32_t x = 0, y = 0, width = 0, height = 0, count = 0;
        float min = 0, max = 0, p50 = 0, p90 = 0, p99 = 0, skyFrac = 0;
    };

    bool SkyRect(const HD::Camera& cam, uint32_t w, uint32_t h, uint32_t& x, uint32_t& y, uint32_t& rw, uint32_t& rh) {
        if (!cam.valid || !w || !h) return false;
        const uint32_t x0 = static_cast<uint32_t>(std::floor(std::clamp(cam.x, 0.0f, static_cast<float>(w))));
        const uint32_t y0 = static_cast<uint32_t>(std::floor(std::clamp(cam.y, 0.0f, static_cast<float>(h))));
        const uint32_t x1 = static_cast<uint32_t>(std::ceil(std::clamp(cam.x + cam.width, 0.0f, static_cast<float>(w))));
        const uint32_t y1 = static_cast<uint32_t>(std::ceil(std::clamp(cam.y + cam.height * 0.35f, 0.0f, static_cast<float>(h))));
        if (x1 <= x0 || y1 <= y0) return false;
        x = x0; y = y0; rw = x1 - x0; rh = y1 - y0;
        return true;
    }

    // pixels is the sky rectangle alone, packed with rows w wide (the probe reads only that band).
    DepthStats RawStats(const float* pixels, uint32_t x, uint32_t y, uint32_t w, uint32_t h) {
        DepthStats s;
        if (!pixels || !w || !h) return s;
        s.x = x; s.y = y; s.width = w; s.height = h;
        const size_t count = static_cast<size_t>(w) * h;
        std::vector<float> values(pixels, pixels + count);
        size_t sky = 0;
        for (float v : values) if (v >= 0.998046875f) ++sky;
        std::sort(values.begin(), values.end());
        s.count = static_cast<uint32_t>(count);
        s.min = values.front();
        s.max = values.back();
        s.skyFrac = static_cast<float>(sky) / static_cast<float>(count);
        auto Pct = [&](float q) {
            const float pos = q * static_cast<float>(values.size() - 1);
            const size_t i = static_cast<size_t>(pos);
            const float f = pos - static_cast<float>(i);
            return i + 1 < values.size() ? values[i] + (values[i + 1] - values[i]) * f : values[i];
        };
        s.p50 = Pct(0.50f);
        s.p90 = Pct(0.90f);
        s.p99 = Pct(0.99f);
        return s;
    }

    bool Invert(const float* m, float* out) {
        float inv[16];
        inv[0] = m[5] * m[10] * m[15] - m[5] * m[11] * m[14] - m[9] * m[6] * m[15] + m[9] * m[7] * m[14] + m[13] * m[6] * m[11] - m[13] * m[7] * m[10];
        inv[4] = -m[4] * m[10] * m[15] + m[4] * m[11] * m[14] + m[8] * m[6] * m[15] - m[8] * m[7] * m[14] - m[12] * m[6] * m[11] + m[12] * m[7] * m[10];
        inv[8] = m[4] * m[9] * m[15] - m[4] * m[11] * m[13] - m[8] * m[5] * m[15] + m[8] * m[7] * m[13] + m[12] * m[5] * m[11] - m[12] * m[7] * m[9];
        inv[12] = -m[4] * m[9] * m[14] + m[4] * m[10] * m[13] + m[8] * m[5] * m[14] - m[8] * m[6] * m[13] - m[12] * m[5] * m[10] + m[12] * m[6] * m[9];
        inv[1] = -m[1] * m[10] * m[15] + m[1] * m[11] * m[14] + m[9] * m[2] * m[15] - m[9] * m[3] * m[14] - m[13] * m[2] * m[11] + m[13] * m[3] * m[10];
        inv[5] = m[0] * m[10] * m[15] - m[0] * m[11] * m[14] - m[8] * m[2] * m[15] + m[8] * m[3] * m[14] + m[12] * m[2] * m[11] - m[12] * m[3] * m[10];
        inv[9] = -m[0] * m[9] * m[15] + m[0] * m[11] * m[13] + m[8] * m[1] * m[15] - m[8] * m[3] * m[13] - m[12] * m[1] * m[11] + m[12] * m[3] * m[9];
        inv[13] = m[0] * m[9] * m[14] - m[0] * m[10] * m[13] - m[8] * m[1] * m[14] + m[8] * m[2] * m[13] + m[12] * m[1] * m[10] - m[12] * m[2] * m[9];
        inv[2] = m[1] * m[6] * m[15] - m[1] * m[7] * m[14] - m[5] * m[2] * m[15] + m[5] * m[3] * m[14] + m[13] * m[2] * m[7] - m[13] * m[3] * m[6];
        inv[6] = -m[0] * m[6] * m[15] + m[0] * m[7] * m[14] + m[4] * m[2] * m[15] - m[4] * m[3] * m[14] - m[12] * m[2] * m[7] + m[12] * m[3] * m[6];
        inv[10] = m[0] * m[5] * m[15] - m[0] * m[7] * m[13] - m[4] * m[1] * m[15] + m[4] * m[3] * m[13] + m[12] * m[1] * m[7] - m[12] * m[3] * m[5];
        inv[14] = -m[0] * m[5] * m[14] + m[0] * m[6] * m[13] + m[4] * m[1] * m[14] - m[4] * m[2] * m[13] - m[12] * m[1] * m[6] + m[12] * m[2] * m[5];
        inv[3] = -m[1] * m[6] * m[11] + m[1] * m[7] * m[10] + m[5] * m[2] * m[11] - m[5] * m[3] * m[10] - m[9] * m[2] * m[7] + m[9] * m[3] * m[6];
        inv[7] = m[0] * m[6] * m[11] - m[0] * m[7] * m[10] - m[4] * m[2] * m[11] + m[4] * m[3] * m[10] + m[8] * m[2] * m[7] - m[8] * m[3] * m[6];
        inv[11] = -m[0] * m[5] * m[11] + m[0] * m[7] * m[9] + m[4] * m[1] * m[11] - m[4] * m[3] * m[9] - m[8] * m[1] * m[7] + m[8] * m[3] * m[5];
        inv[15] = m[0] * m[5] * m[10] - m[0] * m[6] * m[9] - m[4] * m[1] * m[10] + m[4] * m[2] * m[9] + m[8] * m[1] * m[6] - m[8] * m[2] * m[5];
        float det = m[0] * inv[0] + m[1] * inv[4] + m[2] * inv[8] + m[3] * inv[12];
        if (std::fabs(det) < 1e-12f) return false;
        det = 1.0f / det;
        for (int i = 0; i < 16; i++) out[i] = inv[i] * det;
        return true;
    }

    // The donor's Prepare: the projection, the camera's rotation and the viewport, from this frame's camera. Refuses
    // a reversed-Z or orthographic projection instead of running the D3D9 formula on it.
    bool Prepare(const HD::Camera& cam, uint32_t width, uint32_t height, Parameters& out) {
        const float* p = cam.projection;
        for (int i = 0; i < 16; ++i) {
            if (!std::isfinite(p[i]) || !std::isfinite(cam.view[i])) return false;
        }
        if (!cam.valid || p[0] == 0 || p[5] == 0 || std::fabs(p[11] - 1) > 1e-3f || std::fabs(p[15]) > 1e-3f || p[10] <= 0 || p[14] >= 0
            || cam.maxZ <= cam.minZ || cam.width <= 0 || cam.height <= 0) {
            return false;
        }
        float inv[16];
        if (!Invert(cam.view, inv)) return false;
        out.r[0] = { 1.0f / width, 1.0f / height, p[10], p[14] };
        out.r[1] = { p[0], p[5], p[8], p[9] };
        for (int i = 0; i < 3; ++i) out.r[2 + i] = { inv[i * 4], inv[i * 4 + 1], inv[i * 4 + 2], 0 };
        out.r[7].x = cam.minZ;
        out.r[7].y = cam.maxZ;
        out.viewport = { cam.x / width, cam.y / height, width / cam.width, height / cam.height };
        return true;
    }

    // Two Forever fogs blended, t = 0 keeps a, 1 gives b.
    void LerpFog(HD::ForeverFog& a, const HD::ForeverFog& b, float t) {
        for (int i = 0; i < 3; i++) HD::LerpFogLayer(a.layers[i], b.layers[i], t);
        if (b.count > a.count) a.count = b.count;
    }

    // Forever's fog for one light, clear weather blended to storm like the client's colours.
    bool LightFog(const LightRec* light, int32_t time, float storm, HD::ForeverFog& out) {
        if (!HD::ForeverFogAt(light, 0, time, &out)) return false;
        if (storm > 0.0f) {
            HD::ForeverFog stormFog;
            if (HD::ForeverFogAt(light, 2, time, &stormFog)) LerpFog(out, stormFog, storm);
        }
        return true;
    }

    // The fog at the camera: zone light then nearby area lights blended by distance (DayNight::BlendAreaLight);
    // non-fog lights fade it and unknown ones are skipped. Returns how much Forever fog there is here (0 none).
    float CurrentForeverFog(HD::ForeverFog& fog) {
        const DayNight::DNInfo& info = DayNight::g_dnInfo;
        const TSGrowableArray<const LightRec*>& lights = DayNight::g_areaLights;
        if (!lights.m_count) return 0.0f;
        int32_t time = static_cast<int32_t>(info.m_dayProgression * 2880.0f);
        float storm = info.m_stormBlend;

        bool have = LightFog(lights.m_data[0], time, storm, fog);
        float strength = have ? 1.0f : 0.0f;
        s_sources[0] = '\0';
        Source(lights.m_data[0], have ? &fog : nullptr, 1.0f);

        struct Near {
            const LightRec* light;
            float distSq;
            float weight;
        };
        Near nearLights[32];
        int32_t count = 0;
        for (uint32_t i = 1; i < lights.m_count && count < 32; i++) {
            const LightRec* light = lights.m_data[i];
            float dx = info.m_lightRefPos.x - light->m_gameCoords[0];
            float dy = info.m_lightRefPos.y - light->m_gameCoords[1];
            float dz = info.m_lightRefPos.z - light->m_gameCoords[2];
            float distSq = dx * dx + dy * dy + dz * dz;
            if (distSq >= light->m_gameFalloffEnd * light->m_gameFalloffEnd) continue;
            float distance = sqrtf(distSq);
            float weight = 1.0f;
            if (distance > light->m_gameFalloffStart) {
                float span = light->m_gameFalloffEnd - light->m_gameFalloffStart;
                weight = span > 0.0f ? Clamp(1.0f - (distance - light->m_gameFalloffStart) / span, 0.0f, 1.0f) : 0.0f;
            }
            if (weight <= 0.0f || !HD::ForeverHasLight(light)) continue;
            nearLights[count].light = light;
            nearLights[count].distSq = distSq;
            nearLights[count].weight = weight;
            count++;
        }
        // farthest first, so the nearest light wins
        for (int32_t i = 1; i < count; i++) {
            Near n = nearLights[i];
            int32_t j = i - 1;
            while (j >= 0 && nearLights[j].distSq < n.distSq) {
                nearLights[j + 1] = nearLights[j];
                j--;
            }
            nearLights[j + 1] = n;
        }
        for (int32_t i = 0; i < count; i++) {
            HD::ForeverFog other;
            float w = nearLights[i].weight;
            const bool found = LightFog(nearLights[i].light, time, storm, other);
            Source(nearLights[i].light, found ? &other : nullptr, w);
            if (found) {
                if (!have) {
                    fog = other;
                    have = true;
                    strength = w;
                } else {
                    LerpFog(fog, other, w);
                    strength += (1.0f - strength) * w;
                }
            } else {
                strength *= 1.0f - w;
            }
        }
        return have ? strength : 0.0f;
    }

    // The donor's BuildLive: camera, sun, debug mode and the three layers' rows.
    void BuildLayers(const HD::ForeverFog& fog, float weight, int32_t mode, int32_t refMask, Parameters& p) {
        p.flags.x = float(refMask);
        const DayNight::DNInfo& dn = DayNight::g_dnInfo;
        p.r[5] = { dn.m_cameraPos.x, dn.m_cameraPos.y, dn.m_cameraPos.z, dn.m_farClip > 50 ? dn.m_farClip : 1000 };
        C3Vector sun = DayNight::g_planets.m_sun.m_position;
        float sx = sun.x - dn.m_cameraPos.x, sy = sun.y - dn.m_cameraPos.y, sz = sun.z - dn.m_cameraPos.z;
        float length = std::sqrt(sx * sx + sy * sy + sz * sz);
        if (length < 1e-4f) {
            sx = 0;
            sy = 0;
            sz = 1;
            length = 1;
        }
        sx /= length;
        sy /= length;
        sz /= length;
        p.r[6] = { sx, sy, sz, 0 };
        p.r[7].z = float(mode);
        p.r[8] = { 5000, 1.0f / 5000, 0, 0 };
        float den = OptionCVars::Float(s_density, 0, 5, 1) * weight;
        float lit = OptionCVars::Float(s_sun, 0, 5, 1) * .88f;
        float base = OptionCVars::Float(s_ambient, 0, 5, 1) * .034f;
        for (int i = 0; i < 3 && i < fog.count; ++i) {
            const HD::ForeverFogLayer& l = fog.layers[i];
            if (!l.flags || l.density <= 0) continue;
            Row& a = p.r[9 + i * 5];
            Row& b = p.r[10 + i * 5];
            Row& c = p.r[11 + i * 5];
            Row& d = p.r[12 + i * 5];
            Row& e = p.r[13 + i * 5];
            a = { std::pow(l.emissive[0], 2.2f) * base, std::pow(l.emissive[1], 2.2f) * base, std::pow(l.emissive[2], 2.2f) * base, l.density * .0035f * den };
            b = { std::pow(l.diffuse[0], 2.2f) * l.intensity * lit, std::pow(l.diffuse[1], 2.2f) * l.intensity * lit, std::pow(l.diffuse[2], 2.2f) * l.intensity * lit, l.g };
            c = { l.start, l.strength, l.exponent, (l.flags & 1) ? 1.0f : 0 };
            float rel = (l.flags & 2) ? dn.m_playerPos.z : 0;
            d = { l.topRate * .01f, l.topHeight + rel, l.bottomRate * .01f, l.bottomHeight + rel };
            e = { std::pow(l.shadow[0], 2.2f) * base, std::pow(l.shadow[1], 2.2f) * base, std::pow(l.shadow[2], 2.2f) * base, l.shadowMul };
        }
        // r[33]: x shadow maps (set by Shadows), y comparison maps (never here), z how far the sun is up.
        p.r[33].z = Clamp(sz * 4 + .2f, 0, 1);
    }

    // Shadow maps when hdFogShadow is on above Medium: the client's three bands into slots 1..3 with their
    // matrices in r[24..32]. False when any band has no texture yet (an empty slot would read all in shadow).
    bool Shadows(GxEffects::Compute& compute, Parameters& p) {
        if (!OptionCVars::Bool(s_shadow, true) || CShadowCache::GetShadowMode() <= SHADOW_MEDIUM) return false;
        CGxTex* maps[3] = {};
        for (int i = 0; i < 3; ++i) {
            const CShadowBand& band = CShadowCache::s_extShadowBands[i];
            CTexture* texture = band.m_textures[band.m_current];
            maps[i] = texture ? TextureGetGxTex(texture, 1, nullptr) : nullptr;
            if (!maps[i] || maps[i]->m_needsCreation) return false;
        }
        for (int i = 0; i < 3; ++i) compute.textures[1 + i].engine = maps[i];
        static_assert(sizeof(CShadowCache::s_shadowMatrices[0]) == sizeof(Row), "a shadow matrix row");
        std::memcpy(&p.r[24], &CShadowCache::s_shadowMatrices[3], 9 * sizeof(Row));
        p.r[33].x = 1;
        return true;
    }

    // The programs and the textures for this device and target size. False when they cannot be made (for good on
    // this device when it is the programs).
    bool Ready(GxEffects::Device* device, uint32_t width, uint32_t height) {
        State& st = s_state;
        if (device != st.device) {
            // A new device: what the old one made is gone with it.
            for (PendingProbe& p : st.pending) st.device->CancelRead(p.read);
            st = State();
            st.device = device;
        }
        if (st.failed) return false;
        if (!st.programs[0]) {
            const uint32_t* code[kPasses] = { kFogSingle, kFogMarch, kFogBlur, kFogComposite };
            const size_t bytes[kPasses] = { sizeof kFogSingle, sizeof kFogMarch, sizeof kFogBlur, sizeof kFogComposite };
            bool ok = device->CanStore(GxEffects::Format::RGBA16F);
            for (uint32_t i = 0; i < kPasses && ok; ++i) {
                st.programs[i] = device->CreateProgram(code[i], bytes[i], "HD Fog");
                ok = st.programs[i] != nullptr;
            }
            if (!ok) {
                st.failed = true;
                Info("fog: no compute on this device (programs or RGBA16F storage)");
                return false;
            }
        }
        if (!st.probeProgram && !st.probeDisabled) {
            if (!device->CanStore(GxEffects::Format::R32F)) {
                st.probeDisabled = true;
                Info("fog: R32F storage unavailable, depth probe disabled");
            } else {
                st.probeProgram = device->CreateProgram(kFogProbe, sizeof kFogProbe, "HD Fog probe");
                if (!st.probeProgram) {
                    st.probeDisabled = true;
                    Info("fog: depth probe program could not be made");
                }
            }
        }
        if (st.width != width || st.height != height) {
            device->Destroy(st.scatter[0]);
            device->Destroy(st.scatter[1]);
            device->Destroy(st.depth);
            device->Destroy(st.probe);
            st.probe = nullptr;
            st.scatter[0] = device->CreateStorage(width, height, GxEffects::Format::RGBA16F);
            st.scatter[1] = device->CreateStorage(width, height, GxEffects::Format::RGBA16F);
            st.depth = device->CreateTexture(width, height, GxEffects::Format::Depth, false);
            if (!st.probeDisabled && st.probeProgram) {
                st.probe = device->CreateStorage(width, height, GxEffects::Format::R32F);
                if (!st.probe) {
                    st.probeDisabled = true;
                    Info("fog: R32F depth probe texture could not be made");
                }
            }
            st.width = width;
            st.height = height;
        }
        return st.scatter[0] && st.scatter[1] && st.depth;
    }

    // The readback runs asynchronously (BeginRead/PollRead): a synchronous Read would end and submit the
    // frame, and the next EnsureFrame would reset the clear that this probe is supposed to observe.
    void PollProbes(GxEffects::Device* device) {
        State& st = s_state;
        if (!device) return;
        for (size_t i = 0; i < st.pending.size();) {
            PendingProbe& p = st.pending[i];
            const size_t count = static_cast<size_t>(p.width) * p.height;
            if (st.scratch.size() < count) st.scratch.resize(count);
            if (!device->PollRead(p.read, st.scratch.data())) { ++i; continue; }
            const DepthStats stats = RawStats(st.scratch.data(), p.x, p.y, p.width, p.height);
            if (p.info) {
                std::snprintf(st.rawInfo, sizeof st.rawInfo,
                              "fog %.2f raw rect=%u,%u,%u,%u min=%.6f max=%.6f p50=%.6f p90=%.6f p99=%.6f skyFrac=%.3f frame=%llu passResumes=%u",
                              p.weight, stats.x, stats.y, stats.width, stats.height, stats.min, stats.max, stats.p50, stats.p90, stats.p99, stats.skyFrac,
                              static_cast<unsigned long long>(p.frame), p.resumes);
                CGxDevice::Log("fog %.2f raw rect=%u,%u,%u,%u min=%.6f max=%.6f p50=%.6f p90=%.6f p99=%.6f skyFrac=%.3f frame=%llu passResumes=%u\n",
                               p.weight, stats.x, stats.y, stats.width, stats.height, stats.min, stats.max, stats.p50, stats.p90, stats.p99, stats.skyFrac,
                               static_cast<unsigned long long>(p.frame), p.resumes);
            } else {
                CGxDevice::Log("hdDepthProbe %s rect=%u,%u,%u,%u min=%.6f max=%.6f p50=%.6f p90=%.6f p99=%.6f skyFrac=%.3f frame=%llu passResumes=%u\n",
                               p.tag, stats.x, stats.y, stats.width, stats.height, stats.min, stats.max, stats.p50, stats.p90, stats.p99, stats.skyFrac,
                               static_cast<unsigned long long>(p.frame), p.resumes);
            }
            st.pending.erase(st.pending.begin() + i);
        }
    }

    bool ProbeDepth(GxEffects::Device* device, uint32_t width, uint32_t height, const HD::Camera& cam, const char* tag, bool info, float weight,
                    uint64_t frame, uint32_t resumes) {
        State& st = s_state;
        if (!st.depth || !st.probe || !st.probeProgram) return false;
        uint32_t x = 0, y = 0, rw = 0, rh = 0;
        if (!SkyRect(cam, width, height, x, y, rw, rh)) return false;
        GxEffects::Compute compute;
        compute.program = st.probeProgram;
        compute.groupsX = (width + 7) / 8;
        compute.groupsY = (height + 7) / 8;
        compute.textures[0].texture = st.depth;
        compute.images[0] = st.probe;
        if (!device->Dispatch(compute)) return false;
        PendingProbe pending;
        pending.read = device->BeginRead(st.probe, x, y, rw, rh);
        if (!pending.read) return false;
        pending.x = x; pending.y = y; pending.width = rw; pending.height = rh;
        pending.info = info;
        pending.weight = weight;
        pending.frame = frame;
        pending.resumes = resumes;
        if (tag) std::snprintf(pending.tag, sizeof pending.tag, "%s", tag);
        st.pending.push_back(pending);
        return true;
    }

    // The frame fires AfterLiquids and the fog takes its turn there; World keeps its own readiness gates.
    void StageRun(void* user, const HD::Stages::Context& context) {
        (void)user;
        (void)context;
        HD::Fog::World();
    }

    // One line whenever the effective fog, ref mask or HdSky state changes: the value this frame uses, not a copy.
    void LogFogDiag() {
        static int32_t s_lastFog = -1;
        static int32_t s_lastRef = -1;
        static char s_lastSky[600] = "";
        const int32_t fog = OptionCVars::Bool(s_enabled, false) ? 1 : 0;
        const int32_t ref = OptionCVars::Int(s_ref, 0, 7, 0);
        char sky[600];
        HD::SkyDiagText(sky, sizeof sky);
        if (fog == s_lastFog && ref == s_lastRef && !std::strcmp(sky, s_lastSky)) return;
        s_lastFog = fog;
        s_lastRef = ref;
        std::strncpy(s_lastSky, sky, sizeof s_lastSky - 1);
        s_lastSky[sizeof s_lastSky - 1] = 0;
        CGxDevice::Log("hdFogDiag hdFog=%d hdPostfxFogRef=%d flags.x=%d hdFogFast=absent sky=%s\n",
                       fog, ref, fog ? ref : 0, sky);
    }
}

void HD::Fog::RegisterCVars() {
    if (s_enabled) return;
    HD::RegisterForeverCVars();
    s_enabled = OptionCVars::Register("hdFog", "HD: global volumetric fog, 0 off / 1 on", "1");
    s_density = OptionCVars::Register("hdFogDensity", "HD: fog density multiplier, 0..5", "3");
    s_sun = OptionCVars::Register("hdFogSun", "HD: sun scattering multiplier, 0..5", "1");
    s_ambient = OptionCVars::Register("hdFogAmbient", "HD: ambient fog multiplier, 0..5", "4.75");
    s_shadow = OptionCVars::Register("hdFogShadow", "HD: sun shadow cascades in the fog", "1");
    s_ref = OptionCVars::Register("hdPostfxFogRef", "HD: upstream fog/sky criteria bits 1 sky criterion, 2 sky keeps colour, 4 water cuts sky only; 0 = off", "0");
    s_debug = CVar::Register("hdFogDebug", "HD: 1 distance, 2 depth, 3 fog alone, 4 sun shadows, 5 raw depth", 0, "0", nullptr, CATEGORY_GRAPHICS, false, nullptr, false);
    s_info = CVar::Register("hdFogInfo", "HD: fog status", 0, "off", nullptr, CATEGORY_GRAPHICS, false, nullptr, false);
    s_depthProbe = CVar::Register("hdDepthProbe", "HD: 1 log sky depth snapshots at WorldFrame stages", 0, "0", nullptr, CATEGORY_GRAPHICS, false, nullptr, false);
    const HD::Stages::Stage stage{HD::Stages::Point::AfterLiquids, 100, "HD.Fog", nullptr, &StageRun, nullptr};
    if (!HD::Stages::Register(stage)) Info("fog: the stage table is full");
}

bool HD::Fog::DebugView() {
    return Visuals::Current() == Visuals::AzerothRemastered && OptionCVars::Bool(s_enabled, false)
        && OptionCVars::Int(s_debug, 0, 5, 0) != 0;
}

void HD::Fog::World() {
    if (GxEffects::Device* live = GxEffects::Get(); live && live == s_state.device) PollProbes(live);
    if (Visuals::Current() == Visuals::AzerothRemastered) LogFogDiag();
    if (Visuals::Current() != Visuals::AzerothRemastered || !OptionCVars::Bool(s_enabled, false)) {
        Info("off");
        return;
    }
    const int32_t mode = OptionCVars::Int(s_debug, 0, 5, 0);
    HD::ForeverFog fog = {};
    const float weight = CurrentForeverFog(fog);
    if (weight <= 0 && !mode) {
        char text[sizeof s_lastInfo];
        std::snprintf(text, sizeof text, "fog: no fog data here (%s)", s_sources);
        Info(text);
        return;
    }
    GxEffects::Device* device = GxEffects::Get();
    uint32_t width = 0;
    uint32_t height = 0;
    if (!device || !device->TargetSize(width, height)) {
        Info("fog: no GxEffects device (Vulkan only)");
        return;
    }
    if (!Ready(device, width, height)) {
        if (!s_state.failed) Info("fog: its textures could not be made");
        return;
    }
    Parameters p = {};
    if (!Prepare(HD::CurrentCamera(), width, height, p)) {
        Info("fog: no usable camera this frame (projection or viewport)");
        return;
    }
    const int32_t refMask = OptionCVars::Int(s_ref, 0, 7, 0);
    BuildLayers(fog, weight, mode, refMask, p);

    State& st = s_state;
    GxEffects::Compute compute;
    compute.groupsX = (width + 7) / 8;
    compute.groupsY = (height + 7) / 8;
    compute.textures[0].texture = st.depth;
    compute.images[1] = st.scatter[0];
    compute.images[2] = st.scatter[1];
    const bool shadows = Shadows(compute, p);
    compute.constants = reinterpret_cast<const float(*)[4]>(&p);
    compute.constantRows = sizeof p / 16;

    compute.images[0] = device->CopyDepth(st.depth) ? HD::Frame::Open(width, height) : nullptr;
    bool ok = compute.images[0] != nullptr;
    // The debug views 1, 2, 4 and 5 show raw data: the single pass. The others march, then blur the march's grain.
    if (mode == 1 || mode == 2 || mode == 4 || mode == 5) {
        compute.program = st.programs[Single];
        ok = ok && device->Dispatch(compute);
    } else {
        for (Pass pass : { March, Blur, Composite }) {
            compute.program = st.programs[pass];
            ok = ok && device->Dispatch(compute);
        }
    }
    if (!HD::Frame::Close() || !ok) {
        Info("fog: a copy, compute or the draw back failed");
        return;
    }
    char text[sizeof s_lastInfo];
    if (mode == 5) {
        uint64_t frame = 0;
        uint32_t resumes = 0;
        gxvk::vk::frame::ProbeStamp(frame, resumes);
        if (!ProbeDepth(device, width, height, HD::CurrentCamera(), nullptr, true, weight, frame, resumes)) {
            std::snprintf(text, sizeof text, "fog %.2f raw probe unavailable", weight);
            Info(text);
        } else {
            Info(st.rawInfo[0] ? st.rawInfo : "fog raw depth probe pending");
        }
        return;
    }
    char ref[16] = {};
    if (refMask) std::snprintf(ref, sizeof ref, " ref=%d", refMask);
    std::snprintf(text, sizeof text, "fog %.2f from %s; %s%s", weight, s_sources,
                  mode ? "debug view" : (shadows ? "shadow maps" : "no shadow maps (sun height retained)"), ref);
    Info(text);
}

bool HD::Fog::DepthProbe(const char* tag) {
    GxEffects::Device* device = GxEffects::Get();
    if (device && device == s_state.device) PollProbes(device);
    if (!s_depthProbe || OptionCVars::Int(s_depthProbe, 0, 1, 0) == 0) return false;
    uint32_t width = 0;
    uint32_t height = 0;
    if (!device || !device->TargetSize(width, height)) return false;
    if (!device->CanStore(GxEffects::Format::R32F) || !Ready(device, width, height)) return false;
    State& st = s_state;
    if (!st.depth || !st.probe || !st.probeProgram) return false;
    uint64_t frame = 0;
    uint32_t resumes = 0;
    gxvk::vk::frame::ProbeStamp(frame, resumes);
    gxvk::vk::frame::ProbeSuspend();
    if (!device->CopyDepth(st.depth)) {
        gxvk::vk::frame::ProbeRestore();
        return false;
    }
    const bool ok = ProbeDepth(device, width, height, HD::CurrentCamera(), tag, false, 0.0f, frame, resumes);
    gxvk::vk::frame::ProbeRestore();
    return ok;
}
