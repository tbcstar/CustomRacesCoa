#ifndef RETAIL_CAPE_PHYSICS_H
#define RETAIL_CAPE_PHYSICS_H

#include <cmath>
#include <cstdint>

#include "Engine/Source/Tempest/C44Matrix.h"
#include "Engine/Source/Tempest/C3Vector.h"

// Spring motion for cloaks: the five-bone Retail cape chain (key bones 36..40) driven through the procedural
// transform slot. Nothing is stored in a file; every model keeps one State in CapePhysicsRig.h.
namespace CapePhysics {

inline constexpr uint32_t Links = 5;
inline constexpr uint32_t FirstKey = 36;
inline constexpr uint32_t ProcedurallyDriven = 0x80;
inline constexpr float RangeYards = 45.0f;

struct Settings {
    bool enabled = true;
    float hz[5] = {3.2f, 2.8f, 2.4f, 2.1f, 1.9f};
    float zeta = 0.42f;
    float gain = 2.0f;
    float heightPower = 1.6f;
    float maxBack = 0.30f;
    float maxForward = 0.012f;
    float maxSide = 0.10f;
    float windMix = 0.045f;
    float windMax = 0.22f;
    float worldMix = 0.10f;
    float turnMix = 0.6f;
    float flare = 0.0f;
    float customFlare = 0.82f;
};

inline Settings& Config() {
    static Settings settings;
    return settings;
}

// The flare is a posture, not motion; strength stays 1.0 here because the upstream strength tiers are not ported.
inline float StrengthFlare(float strength) {
    return 0.75f + 0.25f * strength;
}

inline float Clamp(float value, float limit) {
    return limit > 0.0f ? limit * std::tanh(value / limit) : 0.0f;
}

inline void Cross(const float a[3], const float b[3], float out[3]) {
    out[0] = a[1] * b[2] - a[2] * b[1];
    out[1] = a[2] * b[0] - a[0] * b[2];
    out[2] = a[0] * b[1] - a[1] * b[0];
}

// Rodrigues rotation about the bone pivot by the rotation vector w; layout matches BodyShape::ToMatrix.
inline C44Matrix RotationMatrix(const float w[3]) {
    C44Matrix m;
    m.Identity();
    const float t2 = w[0] * w[0] + w[1] * w[1] + w[2] * w[2];
    if (t2 > 1e-12f) {
        const float th = std::sqrt(t2), ux = w[0] / th, uy = w[1] / th, uz = w[2] / th;
        const float c = std::cos(th), s = std::sin(th), v = 1.0f - c;
        m.a0 = c + ux * ux * v; m.a1 = uy * ux * v + uz * s; m.a2 = uz * ux * v - uy * s;
        m.b0 = ux * uy * v - uz * s; m.b1 = c + uy * uy * v; m.b2 = uz * uy * v + ux * s;
        m.c0 = ux * uz * v + uy * s; m.c1 = uy * uz * v - ux * s; m.c2 = c + uz * uz * v;
    }
    return m;
}

inline void Anchor(const float pivot[3], const C44Matrix& m, float out[3]) {
    out[0] = pivot[0] * m.a0 + pivot[1] * m.b0 + pivot[2] * m.c0 + m.d0;
    out[1] = pivot[0] * m.a1 + pivot[1] * m.b1 + pivot[2] * m.c1 + m.d1;
    out[2] = pivot[0] * m.a2 + pivot[1] * m.b2 + pivot[2] * m.c2 + m.d2;
}

inline void ToBoneFrame(const C44Matrix& m, const float v[3], float out[3]) {
    const float rows[3][3] = {{m.a0, m.a1, m.a2}, {m.b0, m.b1, m.b2}, {m.c0, m.c1, m.c2}};
    for (int i = 0; i < 3; ++i) {
        const float len2 = rows[i][0] * rows[i][0] + rows[i][1] * rows[i][1] + rows[i][2] * rows[i][2];
        out[i] = len2 > 1.0e-6f ? (v[0] * rows[i][0] + v[1] * rows[i][1] + v[2] * rows[i][2]) / len2 : 0.0f;
    }
}

inline void Untwist(const C44Matrix& r, const float pivot[3], float inout[3]) {
    const float x = inout[0] - pivot[0], y = inout[1] - pivot[1], z = inout[2] - pivot[2];
    inout[0] = pivot[0] + x * r.a0 + y * r.a1 + z * r.a2;
    inout[1] = pivot[1] + x * r.b0 + y * r.b1 + z * r.b2;
    inout[2] = pivot[2] + x * r.c0 + y * r.c1 + z * r.c2;
}

inline bool WithinRange(const float a[3], const float b[3]) {
    const float dx = a[0] - b[0], dy = a[1] - b[1], dz = a[2] - b[2];
    return dx * dx + dy * dy + dz * dz <= RangeYards * RangeYards;
}

inline bool VisibleForPhysics(bool loaded, bool hidden, bool disablePending,
                              float alpha, float alphaScale, float fadeAlpha) {
    return loaded && !hidden && !disablePending && alpha != 0.0f && alphaScale != 0.0f && fadeAlpha > 0.0f;
}

struct Spring {
    bool primed = false;
    float q[3] = {};
    float v[3] = {};
    float last[3] = {};

    void Reset() {
        primed = false;
    }

    void Kick(const float dv[3]) {
        if (primed) {
            for (int i = 0; i < 3; ++i) {
                v[i] -= dv[i];
            }
        }
    }

    void Step(const float anchor[3], float dt, float hz, float zeta, float out[3]) {
        out[0] = out[1] = out[2] = 0.0f;
        float jump = 0.0f;
        if (primed) {
            for (int i = 0; i < 3; ++i) {
                const float d = std::fabs(anchor[i] - last[i]);
                if (d > jump) {
                    jump = d;
                }
            }
        }
        if (!primed || !(dt > 0.0f) || dt > 0.25f || jump > 0.6f) {
            primed = true;
            for (int i = 0; i < 3; ++i) {
                q[i] = last[i] = anchor[i];
                v[i] = 0.0f;
            }
            return;
        }
        const float w = 6.2831853f * (hz > 0.5f ? hz : 0.5f);
        const float k = w * w;
        const float c = 2.0f * (zeta > 0.05f ? zeta : 0.05f) * w;
        float va[3];
        for (int i = 0; i < 3; ++i) {
            va[i] = (anchor[i] - last[i]) / dt;
        }
        const float simDt = dt < 0.05f ? dt : 0.05f;
        int steps = static_cast<int>(std::ceil(simDt * 120.0f));
        if (steps < 1) {
            steps = 1;
        }
        const float h = simDt / static_cast<float>(steps);
        for (int n = 0; n < steps; ++n) {
            const float t = static_cast<float>(n + 1) / static_cast<float>(steps);
            for (int i = 0; i < 3; ++i) {
                const float pa = last[i] + (anchor[i] - last[i]) * t;
                const float acc = -k * (q[i] - pa) - c * (v[i] - va[i]);
                v[i] += acc * h;
                q[i] += v[i] * h;
            }
        }
        for (int i = 0; i < 3; ++i) {
            last[i] = anchor[i];
            out[i] = q[i] - anchor[i];
            if (std::fabs(out[i]) > 0.3f) {
                q[i] = anchor[i];
                v[i] = 0.0f;
                out[i] = 0.0f;
            }
        }
    }
};

struct Motion {
    bool valid = false;
    float pos[3] = {};
    float facing = 0.0f;
};

struct State {
    const void* model = nullptr;
    bool searched = false, found = false, applied = false;
    uint32_t boneCount = 0;
    uint32_t bone[5] = {};
    int32_t parent[5] = {};
    float pivot[5][3] = {}, tip[5][3] = {};
    Spring spring[5];
    double lastTime = 0.0;
    bool worldPrimed = false, hasLastVel = false;
    float lastPos[3] = {}, lastWorldVel[3] = {}, smoothVel[3] = {};
    bool hasFacing = false, hasYawRate = false;
    float lastFacing = 0.0f, lastYawRate = 0.0f;
    bool hasSpine = false;
    float spinePivot[3] = {};
    uint32_t spineBone = 0;
};

template <class Model>
inline void Detect(Model* model, State& s) {
    s.model = model;
    s.searched = true;
    s.found = false;
    s.hasSpine = false;
    s.spineBone = 0;
    s.boneCount = model->GetBoneCount();
    uint32_t index[Links];
    int32_t parentOf[Links];
    for (uint32_t k = 0; k < Links; ++k) {
        index[k] = 0xFFFFFFFFu;
        parentOf[k] = -1;
    }
    for (uint32_t i = 0; i < s.boneCount; ++i) {
        int32_t key = 0, parent = -1;
        C3Vector pivot;
        if (!model->GetBoneInfoByIndex(i, key, parent, pivot)) {
            continue;
        }
        const int32_t k = key - static_cast<int32_t>(FirstKey);
        if (k >= 0 && k < static_cast<int32_t>(Links) && index[k] == 0xFFFFFFFFu) {
            index[k] = i;
            parentOf[k] = parent;
            s.pivot[k][0] = pivot.x;
            s.pivot[k][1] = pivot.y;
            s.pivot[k][2] = pivot.z;
        }
    }
    for (uint32_t k = 0; k < Links; ++k) {
        if (index[k] == 0xFFFFFFFFu) {
            return;
        }
        if (k > 0 && parentOf[k] != static_cast<int32_t>(index[k - 1])) {
            return;
        }
    }
    if (parentOf[0] < 0 || static_cast<uint32_t>(parentOf[0]) >= s.boneCount) {
        return;
    }
    for (uint32_t k = 1; k < Links; ++k) {
        if (!(s.pivot[k][2] < s.pivot[k - 1][2] - 0.05f) || std::fabs(s.pivot[k][1]) > 0.1f) {
            return;
        }
    }
    for (uint32_t k = 0; k < Links; ++k) {
        s.bone[k] = index[k];
        s.parent[k] = parentOf[k];
        for (int a = 0; a < 3; ++a) {
            s.tip[k][a] = k + 1 < Links ? s.pivot[k + 1][a] : s.pivot[k][a];
        }
        if (k + 1 == Links) {
            s.tip[k][2] = s.pivot[k][2] - 0.27f;
        }
    }
    int32_t spineKey = 0, spineParent = -1;
    C3Vector spinePivot;
    const uint32_t spine = model->FindBoneIndexByKey(4);
    if (spine != 0xFFFFFFFFu && model->GetBoneInfoByIndex(spine, spineKey, spineParent, spinePivot)) {
        s.hasSpine = true;
        s.spineBone = spine;
        s.spinePivot[0] = spinePivot.x;
        s.spinePivot[1] = spinePivot.y;
        s.spinePivot[2] = spinePivot.z;
    }
    s.found = true;
}

template <class Model>
inline void Release(Model* model, State& s) {
    if (s.applied && model && model->IsLoaded() && s.found && model->GetBoneCount() == s.boneCount) {
        for (uint32_t k = 0; k < Links; ++k) {
            model->SetBoneFlagsByIndex(s.bone[k], 0, ProcedurallyDriven);
        }
    }
    s.applied = false;
    for (uint32_t k = 0; k < Links; ++k) {
        s.spring[k].Reset();
    }
    s.worldPrimed = s.hasLastVel = s.hasFacing = s.hasYawRate = false;
    s.smoothVel[0] = s.smoothVel[1] = s.smoothVel[2] = 0.0f;
    s.lastTime = 0.0;
}

template <class Model>
inline void Update(Model* model, State& s, bool run, const Motion* motion,
                   const C44Matrix* spineTwist, double nowSeconds) {
    if (!model || !model->IsLoaded()) {
        return;
    }
    if (s.model != static_cast<const void*>(model)) {
        s = State();
    }
    if (!s.searched || s.boneCount != model->GetBoneCount()) {
        Release(model, s);
        Detect(model, s);
    }
    if (!s.found) {
        return;
    }
    if (!std::isfinite(nowSeconds) || nowSeconds < 0.0) {
        Release(model, s);
        return;
    }
    const double rawDt = s.lastTime > 0.0 ? nowSeconds - s.lastTime : 0.0;
    if (!std::isfinite(rawDt) || rawDt < 0.0) {
        Release(model, s);
        return;
    }
    const float dt = static_cast<float>(rawDt);
    if (!std::isfinite(dt)) {
        Release(model, s);
        return;
    }
    s.lastTime = nowSeconds;

    if (!run) {
        Release(model, s);
        return;
    }

    const Settings& cfg = Config();
    const float strength = 1.0f;

    float kick[3] = {0.0f, 0.0f, 0.0f};
    float turn = 0.0f;
    bool motionValid = motion && motion->valid;
    if (motionValid) {
        for (int i = 0; i < 3; ++i) {
            if (!std::isfinite(motion->pos[i])) {
                motionValid = false;
            }
        }
        if (!std::isfinite(motion->facing)) {
            motionValid = false;
        }
    }
    if (motionValid) {
        bool haveVel = false;
        float vw[3] = {0.0f, 0.0f, 0.0f};
        if (s.worldPrimed && dt > 0.0f && dt < 0.25f) {
            float dp[3];
            for (int i = 0; i < 3; ++i) {
                dp[i] = motion->pos[i] - s.lastPos[i];
            }
            if (dp[0] * dp[0] + dp[1] * dp[1] + dp[2] * dp[2] < 9.0f) {
                for (int i = 0; i < 3; ++i) {
                    vw[i] = dp[i] / dt;
                }
                haveVel = true;
            }
        }
        const float cf = std::cos(motion->facing), sf = std::sin(motion->facing);
        if (haveVel) {
            const float local[3] = {cf * vw[0] + sf * vw[1], -sf * vw[0] + cf * vw[1], vw[2]};
            float a = dt / 0.15f;
            if (a > 1.0f) {
                a = 1.0f;
            }
            for (int i = 0; i < 3; ++i) {
                s.smoothVel[i] += (local[i] - s.smoothVel[i]) * a;
            }
            if (s.hasLastVel) {
                const float dvw[3] = {vw[0] - s.lastWorldVel[0], vw[1] - s.lastWorldVel[1], vw[2] - s.lastWorldVel[2]};
                kick[0] = cfg.worldMix * (cf * dvw[0] + sf * dvw[1]);
                kick[1] = cfg.worldMix * (-sf * dvw[0] + cf * dvw[1]);
                kick[2] = cfg.worldMix * dvw[2];
                for (int i = 0; i < 3; ++i) {
                    kick[i] = Clamp(kick[i], 0.8f);
                }
            }
        }
        for (int i = 0; i < 3; ++i) {
            s.lastWorldVel[i] = vw[i];
            s.lastPos[i] = motion->pos[i];
        }
        s.hasLastVel = haveVel;
        s.worldPrimed = true;
        if (s.hasFacing && dt > 0.0f && dt < 0.25f) {
            const float pi = 3.14159265f;
            const float dyaw = std::remainder(motion->facing - s.lastFacing, 2.0f * pi);
            const float rate = dyaw / dt;
            if (s.hasYawRate) {
                turn = Clamp(rate - s.lastYawRate, 30.0f);
            }
            s.lastYawRate = rate;
            s.hasYawRate = true;
        } else {
            s.hasYawRate = false;
        }
        s.lastFacing = motion->facing;
        s.hasFacing = true;
    } else {
        s.worldPrimed = s.hasLastVel = s.hasFacing = s.hasYawRate = false;
    }

    C44Matrix parentMatrix;
    if (!model->GetBoneAnimatedMatrix(s.parent[0], parentMatrix)) {
        return;
    }

    float windX = 0.0f;
    if (cfg.windMix * s.smoothVel[0] > 0.0f) {
        windX = -cfg.windMix * s.smoothVel[0];
        if (windX < -cfg.windMax) {
            windX = -cfg.windMax;
        }
    }
    float windY = cfg.windMix * 0.5f * s.smoothVel[1];
    if (windY > cfg.windMax * 0.5f) {
        windY = cfg.windMax * 0.5f;
    }
    if (windY < -cfg.windMax * 0.5f) {
        windY = -cfg.windMax * 0.5f;
    }
    windY = -windY;

    float w[Links][3];
    for (uint32_t k = 0; k < Links; ++k) {
        w[k][0] = w[k][1] = w[k][2] = 0.0f;
        const float height = static_cast<float>(k + 1) / static_cast<float>(Links);
        float anchor[3];
        Anchor(s.tip[k], parentMatrix, anchor);
        if (spineTwist && s.hasSpine) {
            Untwist(*spineTwist, s.spinePivot, anchor);
        }
        const float tk[3] = {kick[0] - cfg.turnMix * turn * anchor[1], kick[1] + cfg.turnMix * turn * anchor[0], kick[2]};
        s.spring[k].Kick(tk);
        float d[3], local[3];
        s.spring[k].Step(anchor, dt, cfg.hz[k], cfg.zeta, d);
        d[0] += windX * height;
        d[1] += windY * height;
        ToBoneFrame(parentMatrix, d, local);
        float depth = (s.pivot[0][2] - s.tip[k][2]) / (s.pivot[0][2] - s.tip[Links - 1][2] > 0.1f ? s.pivot[0][2] - s.tip[Links - 1][2] : 0.1f);
        if (depth < 0.05f) {
            depth = 0.05f;
        }
        const float weight = std::pow(depth, cfg.heightPower) * cfg.gain * strength;
        float lx = local[0] * weight;
        if (lx > cfg.maxForward) {
            lx = cfg.maxForward;
        }
        if (lx < -cfg.maxBack) {
            lx = -cfg.maxBack;
        }
        local[0] = lx;
        local[1] = Clamp(local[1] * weight, cfg.maxSide);
        local[2] = 0.0f;

        float residual[3] = {local[0], local[1], local[2]};
        for (uint32_t j = 0; j < k; ++j) {
            const float arm[3] = {s.tip[k][0] - s.pivot[j][0], s.tip[k][1] - s.pivot[j][1], s.tip[k][2] - s.pivot[j][2]};
            float moved[3];
            Cross(w[j], arm, moved);
            for (int a = 0; a < 3; ++a) {
                residual[a] -= moved[a];
            }
        }
        const float r[3] = {s.tip[k][0] - s.pivot[k][0], s.tip[k][1] - s.pivot[k][1], s.tip[k][2] - s.pivot[k][2]};
        const float r2 = r[0] * r[0] + r[1] * r[1] + r[2] * r[2];
        if (r2 > 1e-6f) {
            float cross[3];
            Cross(r, residual, cross);
            for (int a = 0; a < 3; ++a) {
                w[k][a] = cross[a] / r2;
            }
        }
        const float len = std::sqrt(w[k][0] * w[k][0] + w[k][1] * w[k][1] + w[k][2] * w[k][2]);
        if (len > 0.7f) {
            for (int a = 0; a < 3; ++a) {
                w[k][a] *= 0.7f / len;
            }
        }
    }

    for (uint32_t k = 0; k < Links; ++k) {
        for (int a = 0; a < 3; ++a) {
            if (!std::isfinite(w[k][a])) {
                Release(model, s);
                return;
            }
        }
    }

    bool appended = s.bone[0] + Links <= s.boneCount && s.bone[0] + Links + 2 >= s.boneCount;
    for (uint32_t k = 1; k < Links; ++k) {
        appended = appended && s.bone[k] == s.bone[0] + k;
    }
    const float restFlare = (appended ? cfg.customFlare : cfg.flare) * StrengthFlare(strength);
    for (uint32_t k = 0; k < Links; ++k) {
        w[k][1] += restFlare * static_cast<float>(k + 1) / 15.0f;
    }
    for (uint32_t k = 0; k < Links; ++k) {
        for (int a = 0; a < 3; ++a) {
            if (!std::isfinite(w[k][a])) {
                Release(model, s);
                return;
            }
        }
    }
    for (uint32_t k = 0; k < Links; ++k) {
        model->SetBoneProceduralTransformByIndex(s.bone[k], RotationMatrix(w[k]));
        model->SetBoneFlagsByIndex(s.bone[k], ProcedurallyDriven, ProcedurallyDriven);
    }
    s.applied = true;
}

} // namespace CapePhysics

#endif
