#include "CoA/Tests/TestMain.h"

#include "Engine/Source/Retail/CapePhysics.h"
#include "Engine/Source/Retail/CapePhysicsRig.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

using namespace CapePhysics;

namespace {

struct FakeBone {
    int32_t key;
    int32_t parent;
    float x, y, z;
};

struct FlagCall {
    uint32_t index, set, clear;
};

struct FakeModel {
    bool loaded = true;
    std::vector<FakeBone> bones;
    std::vector<C44Matrix> matrices;
    std::vector<C44Matrix> outputs;
    std::vector<FlagCall> flagCalls;
    std::vector<uint32_t> transformCalls;
    std::vector<std::pair<uint32_t, C44Matrix>> transforms;

    bool IsLoaded() { return loaded; }
    uint32_t GetBoneCount() { return static_cast<uint32_t>(bones.size()); }
    bool GetBoneInfoByIndex(uint32_t i, int32_t& key, int32_t& parent, C3Vector& pivot) {
        if (i >= bones.size()) return false;
        key = bones[i].key;
        parent = bones[i].parent;
        pivot = C3Vector(bones[i].x, bones[i].y, bones[i].z);
        return true;
    }
    uint32_t FindBoneIndexByKey(uint32_t key) {
        for (uint32_t i = 0; i < bones.size(); ++i) {
            if (static_cast<uint32_t>(bones[i].key) == key) return i;
        }
        return 0xFFFFFFFFu;
    }
    bool GetBoneAnimatedMatrix(uint32_t i, C44Matrix& out) {
        if (i >= matrices.size() || i >= bones.size()) return false;
        out = matrices[i];
        return true;
    }
    void SetBoneFlagsByIndex(uint32_t i, uint32_t set, uint32_t clear) {
        flagCalls.push_back({i, set, clear});
    }
    void SetBoneProceduralTransformByIndex(uint32_t i, const C44Matrix& m) {
        transformCalls.push_back(i);
        transforms.push_back({i, m});
        if (i < outputs.size()) outputs[i] = m;
    }
};

C44Matrix IdentityMatrix() {
    C44Matrix m;
    m.Identity();
    return m;
}

void ResetMatrices(FakeModel& m) {
    m.matrices.assign(m.bones.size(), IdentityMatrix());
    m.outputs.assign(m.bones.size(), IdentityMatrix());
    m.flagCalls.clear();
    m.transformCalls.clear();
    m.transforms.clear();
}

void AppendIdentity(FakeModel& m) {
    m.matrices.push_back(IdentityMatrix());
    m.outputs.push_back(IdentityMatrix());
}

// Root 0, spine key 4 at index 1, cape keys 36..40 at 2..6, then trailing bones.
FakeModel MakeChain(float x = 0.1f, float z0 = 1.0f, float step = 0.15f, int trailing = 3) {
    FakeModel m;
    m.bones.push_back({0, -1, 0.0f, 0.0f, 1.2f});
    m.bones.push_back({4, 0, 0.0f, 0.0f, 1.1f});
    for (uint32_t k = 0; k < Links; ++k) {
        const int32_t parent = k == 0 ? 0 : static_cast<int32_t>(m.bones.size() - 1);
        m.bones.push_back({static_cast<int32_t>(FirstKey + k), parent, x, 0.0f, z0 - step * static_cast<float>(k)});
    }
    for (int t = 0; t < trailing; ++t) {
        m.bones.push_back({100 + t, 0, 0.0f, 0.0f, 1.0f});
    }
    ResetMatrices(m);
    return m;
}

FakeModel MakePlain() {
    FakeModel m;
    m.bones.push_back({0, -1, 0.0f, 0.0f, 1.2f});
    m.bones.push_back({4, 0, 0.0f, 0.0f, 1.1f});
    m.bones.push_back({100, 0, 0.0f, 0.0f, 1.0f});
    ResetMatrices(m);
    return m;
}

Motion MakeMotion(float x, float y, float z, float facing) {
    Motion m;
    m.valid = true;
    m.pos[0] = x;
    m.pos[1] = y;
    m.pos[2] = z;
    m.facing = facing;
    return m;
}

struct ScopedSettings {
    Settings saved;
    ScopedSettings() : saved(Config()) { Config() = Settings(); }
    ~ScopedSettings() { Config() = saved; }
};

std::vector<std::string> g_lines;

void TestSink(const char* s) {
    g_lines.push_back(s);
}

struct ScopedSink {
    void (*saved)(const char*);
    ScopedSink() : saved(CommandOutput()) {
        g_lines.clear();
        CommandOutput() = &TestSink;
    }
    ~ScopedSink() { CommandOutput() = saved; }
};

bool SameSettings(const Settings& a, const Settings& b) {
    if (a.enabled != b.enabled || a.zeta != b.zeta || a.gain != b.gain || a.heightPower != b.heightPower ||
        a.maxBack != b.maxBack || a.maxForward != b.maxForward || a.maxSide != b.maxSide ||
        a.windMix != b.windMix || a.windMax != b.windMax || a.worldMix != b.worldMix ||
        a.turnMix != b.turnMix || a.flare != b.flare || a.customFlare != b.customFlare) {
        return false;
    }
    for (int i = 0; i < 5; ++i) {
        if (a.hz[i] != b.hz[i]) return false;
    }
    return true;
}

bool DebugCape() {
    return std::getenv("COA_CAPE_DEBUG") != nullptr;
}

struct RotVec {
    float x = 0.0f, y = 0.0f, z = 0.0f, angle = 0.0f;
};

// Storage layout mirrors C44Matrix: a0..c2 are the columns of the rotation R.
RotVec ExtractW(const C44Matrix& m) {
    RotVec r;
    const float vx = 0.5f * (m.b2 - m.c1);
    const float vy = 0.5f * (m.c0 - m.a2);
    const float vz = 0.5f * (m.a1 - m.b0);
    const float s = std::sqrt(vx * vx + vy * vy + vz * vz);
    float c = 0.5f * (m.a0 + m.b1 + m.c2 - 1.0f);
    c = std::max(-1.0f, std::min(1.0f, c));
    r.angle = std::atan2(s, c);
    if (s > 1e-7f) {
        const float k = r.angle / s;
        r.x = vx * k;
        r.y = vy * k;
        r.z = vz * k;
    }
    return r;
}

float AngleBetween(const C44Matrix& a, const C44Matrix& b) {
    const float tr = a.a0 * b.a0 + a.b0 * b.b0 + a.c0 * b.c0 +
                    a.a1 * b.a1 + a.b1 * b.b1 + a.c1 * b.c1 +
                    a.a2 * b.a2 + a.b2 * b.b2 + a.c2 * b.c2;
    float c = 0.5f * (tr - 1.0f);
    c = std::max(-1.0f, std::min(1.0f, c));
    return std::acos(c);
}

bool FiniteMatrix(const C44Matrix& m) {
    return std::isfinite(m.a0) && std::isfinite(m.a1) && std::isfinite(m.a2) &&
           std::isfinite(m.b0) && std::isfinite(m.b1) && std::isfinite(m.b2) &&
           std::isfinite(m.c0) && std::isfinite(m.c1) && std::isfinite(m.c2);
}

bool AllOutputsFinite(const FakeModel& m) {
    for (uint32_t i = 0; i < m.outputs.size(); ++i) {
        if (!FiniteMatrix(m.outputs[i])) return false;
    }
    return true;
}

void CruiseTo(FakeModel& m, float speed, float seconds, int fps) {
    State s;
    const int frames = static_cast<int>(std::lround(seconds * static_cast<float>(fps)));
    for (int n = 0; n <= frames; ++n) {
        const float t = static_cast<float>(n) / static_cast<float>(fps);
        Motion mo = MakeMotion(speed * t, 0.0f, 0.0f, 0.0f);
        Update(&m, s, true, &mo, nullptr, 1.0 + static_cast<double>(t));
    }
}

} // namespace

COA_TEST(CapePhysicsDefaultsMatchUpstream) {
    ScopedSettings scoped;
    const Settings& c = Config();
    CHECK(c.enabled == true);
    CHECK(c.hz[0] == 3.2f);
    CHECK(c.hz[1] == 2.8f);
    CHECK(c.hz[2] == 2.4f);
    CHECK(c.hz[3] == 2.1f);
    CHECK(c.hz[4] == 1.9f);
    CHECK(c.zeta == 0.42f);
    CHECK(c.gain == 2.0f);
    CHECK(c.heightPower == 1.6f);
    CHECK(c.maxBack == 0.30f);
    CHECK(c.maxForward == 0.012f);
    CHECK(c.maxSide == 0.10f);
    CHECK(c.windMix == 0.045f);
    CHECK(c.windMax == 0.22f);
    CHECK(c.worldMix == 0.10f);
    CHECK(c.turnMix == 0.6f);
    CHECK(c.flare == 0.0f);
    CHECK(c.customFlare == 0.82f);
    CHECK(Links == 5);
    CHECK(FirstKey == 36);
    CHECK(ProcedurallyDriven == 0x80);
    CHECK(RangeYards == 45.0f);
    CHECK(StrengthFlare(1.0f) == 1.0f);
    CHECK(std::fabs(StrengthFlare(0.0f) - 0.75f) < 1e-6f);
}

COA_TEST(CapePhysicsDetectChainOk) {
    FakeModel m = MakeChain();
    State s;
    Detect(&m, s);
    CHECK(s.model == &m);
    CHECK(s.searched);
    CHECK(s.found);
    CHECK(s.boneCount == m.GetBoneCount());
    CHECK(s.hasSpine);
    CHECK(s.spineBone == 1);
    for (uint32_t k = 0; k < Links; ++k) {
        CHECK(s.bone[k] == 2 + k);
        CHECK(s.parent[k] == (k == 0 ? 0 : static_cast<int32_t>(2 + k - 1)));
        CHECK(std::fabs(s.pivot[k][2] - (1.0f - 0.15f * static_cast<float>(k))) < 1e-5f);
        CHECK(std::fabs(s.pivot[k][0] - 0.1f) < 1e-6f);
    }
    CHECK(std::fabs(s.tip[0][2] - 0.85f) < 1e-5f);
    CHECK(std::fabs(s.tip[3][2] - 0.4f) < 1e-5f);
    CHECK(std::fabs(s.tip[4][2] - 0.13f) < 1e-5f);
    CHECK(std::fabs(s.spinePivot[2] - 1.1f) < 1e-5f);
}

COA_TEST(CapePhysicsDetectRequiresFiveKeys) {
    for (uint32_t missing = 0; missing < Links; ++missing) {
        FakeModel m = MakeChain();
        m.bones[2 + missing].key = 77;
        State s;
        Detect(&m, s);
        CHECK(s.searched);
        CHECK(!s.found);
    }
    FakeModel plain = MakePlain();
    State s;
    Detect(&plain, s);
    CHECK(s.searched);
    CHECK(!s.found);
    CHECK(!s.hasSpine);
}

COA_TEST(CapePhysicsDetectRejectsBrokenParent) {
    {
        FakeModel m = MakeChain();
        m.bones[4].parent = 0;
        State s;
        Detect(&m, s);
        CHECK(!s.found);
    }
    {
        FakeModel m = MakeChain();
        m.bones[6].parent = 2;
        State s;
        Detect(&m, s);
        CHECK(!s.found);
    }
    {
        FakeModel m = MakeChain();
        m.bones[2].parent = -1;
        State s;
        Detect(&m, s);
        CHECK(!s.found);
    }
}

COA_TEST(CapePhysicsDetectRejectsPivotGeometry) {
    {
        FakeModel m = MakeChain();
        m.bones[4].z = m.bones[3].z - 0.05f;
        State s;
        Detect(&m, s);
        CHECK(!s.found);
    }
    {
        FakeModel m = MakeChain();
        m.bones[3].y = 0.1f;
        State s;
        Detect(&m, s);
        CHECK(s.found);
    }
    {
        FakeModel m = MakeChain();
        m.bones[3].y = 0.101f;
        State s;
        Detect(&m, s);
        CHECK(!s.found);
    }
    {
        FakeModel m = MakeChain();
        m.bones[2].parent = static_cast<int32_t>(m.GetBoneCount());
        State s;
        Detect(&m, s);
        CHECK(!s.found);
    }
    {
        FakeModel m = MakeChain();
        m.bones[5].z = m.bones[4].z;
        State s;
        Detect(&m, s);
        CHECK(!s.found);
    }
}

COA_TEST(CapePhysicsDetectFirstDuplicateKeyWins) {
    FakeModel m = MakeChain();
    m.bones.push_back({36, 0, 0.0f, 0.9f, 0.5f});
    ResetMatrices(m);
    State s;
    Detect(&m, s);
    CHECK(s.found);
    CHECK(s.bone[0] == 2);
    CHECK(std::fabs(s.pivot[0][1]) < 1e-6f);
    CHECK(std::fabs(s.pivot[0][2] - 1.0f) < 1e-6f);
}

COA_TEST(CapePhysicsNoChainNoWrites) {
    ScopedSettings scoped;
    FakeModel m = MakePlain();
    State s;
    for (int n = 0; n < 3; ++n) {
        Motion mo = MakeMotion(0.05f * static_cast<float>(n), 0.0f, 0.0f, 0.0f);
        Update(&m, s, true, &mo, nullptr, 1.0 + n / 30.0);
    }
    CHECK(s.searched);
    CHECK(!s.found);
    CHECK(!s.applied);
    CHECK(m.flagCalls.empty());
    CHECK(m.transformCalls.empty());
    CHECK(m.transforms.empty());
}

COA_TEST(CapePhysicsReleaseClearsOnly0x80) {
    ScopedSettings scoped;
    FakeModel m = MakeChain();
    State s;
    Motion mo = MakeMotion(0.0f, 0.0f, 0.0f, 0.0f);
    Update(&m, s, true, &mo, nullptr, 1.0);
    CHECK(s.applied);
    CHECK(m.transformCalls.size() == 5);
    CHECK(m.flagCalls.size() == 5);
    for (uint32_t k = 0; k < Links; ++k) {
        CHECK(m.flagCalls[k].index == 2 + k);
        CHECK(m.flagCalls[k].set == 0x80);
        CHECK(m.flagCalls[k].clear == 0x80);
    }
    Release(&m, s);
    CHECK(!s.applied);
    CHECK(m.transformCalls.size() == 5);
    CHECK(m.flagCalls.size() == 10);
    for (uint32_t k = 0; k < Links; ++k) {
        const FlagCall& c = m.flagCalls[5 + k];
        CHECK(c.index == 2 + k);
        CHECK(c.set == 0);
        CHECK(c.clear == 0x80);
    }
    for (const FlagCall& c : m.flagCalls) {
        CHECK(c.clear != (ProcedurallyDriven << 1));
    }
    Release(&m, s);
    CHECK(m.flagCalls.size() == 10);
}

COA_TEST(CapePhysicsReleaseResetsSprings) {
    ScopedSettings scoped;
    FakeModel m = MakeChain();
    State s;
    for (int n = 0; n <= 15; ++n) {
        Motion mo = MakeMotion(0.05f * static_cast<float>(n), 0.0f, 0.0f, 0.0f);
        Update(&m, s, true, &mo, nullptr, 1.0 + n / 30.0);
    }
    CHECK(s.applied);
    CHECK(s.spring[0].primed);
    CHECK(s.worldPrimed);
    CHECK(s.hasFacing);
    Release(&m, s);
    CHECK(!s.applied);
    CHECK(!s.worldPrimed);
    CHECK(!s.hasLastVel);
    CHECK(!s.hasFacing);
    CHECK(!s.hasYawRate);
    CHECK(s.lastTime == 0.0);
    CHECK(s.smoothVel[0] == 0.0f && s.smoothVel[1] == 0.0f && s.smoothVel[2] == 0.0f);
    for (uint32_t k = 0; k < Links; ++k) {
        CHECK(!s.spring[k].primed);
    }
    Motion still = MakeMotion(0.75f, 0.0f, 0.0f, 0.0f);
    Update(&m, s, true, &still, nullptr, 100.0);
    CHECK(s.applied);
    for (uint32_t k = 0; k < Links; ++k) {
        CHECK(ExtractW(m.outputs[2 + k]).angle < 1e-5f);
    }
}

COA_TEST(CapePhysicsBoneCountChangeReDetects) {
    ScopedSettings scoped;
    FakeModel m = MakePlain();
    State s;
    Motion still = MakeMotion(0.0f, 0.0f, 0.0f, 0.0f);
    Update(&m, s, true, &still, nullptr, 1.0);
    CHECK(s.searched);
    CHECK(!s.found);
    CHECK(m.transformCalls.empty());
    for (uint32_t k = 0; k < Links; ++k) {
        const int32_t parent = k == 0 ? 0 : static_cast<int32_t>(m.bones.size() - 1);
        m.bones.push_back({static_cast<int32_t>(FirstKey + k), parent, 0.1f, 0.0f, 1.0f - 0.15f * static_cast<float>(k)});
        AppendIdentity(m);
    }
    Update(&m, s, true, &still, nullptr, 1.0 + 1.0 / 30.0);
    CHECK(s.found);
    CHECK(s.applied);
    CHECK(s.boneCount == m.GetBoneCount());
    CHECK(s.bone[0] == 3);
    CHECK(m.transformCalls.size() == 5);
    m.bones.push_back({200, 0, 0.0f, 0.0f, 1.0f});
    AppendIdentity(m);
    m.bones[5].parent = 0;
    Update(&m, s, true, &still, nullptr, 1.0 + 2.0 / 30.0);
    CHECK(s.boneCount == m.GetBoneCount());
    CHECK(!s.found);
    CHECK(!s.applied);
    CHECK(m.transformCalls.size() == 5);
}

COA_TEST(CapePhysicsModelSwapResetsState) {
    ScopedSettings scoped;
    FakeModel a = MakeChain();
    State s;
    Motion still = MakeMotion(0.0f, 0.0f, 0.0f, 0.0f);
    Update(&a, s, true, &still, nullptr, 1.0);
    CHECK(s.applied);
    CHECK(s.model == &a);
    CHECK(a.transformCalls.size() == 5);
    FakeModel b = MakePlain();
    Update(&b, s, true, &still, nullptr, 1.0);
    CHECK(s.model == &b);
    CHECK(!s.found);
    CHECK(!s.applied);
    CHECK(b.transformCalls.empty());
    FakeModel c = MakeChain(0.1f, 1.0f, 0.15f, 0);
    Update(&c, s, true, &still, nullptr, 1.0);
    CHECK(s.model == &c);
    CHECK(s.found);
    CHECK(s.applied);
    CHECK(c.transformCalls.size() == 5);
}

COA_TEST(CapePhysicsHardLimitsForwardBack) {
    ScopedSettings scoped;
    Config().windMix = 0.0f;
    Config().turnMix = 0.0f;
    Config().maxBack = 0.0005f;
    Config().maxForward = 0.0002f;
    FakeModel m = MakeChain(0.1f, 6.0f, 1.0f, 3);
    State s;
    float minLx = 0.0f;
    float maxLx = 0.0f;
    const float xs[] = {0.0f, 0.06f, 0.18f, 0.30f, 0.42f, 0.54f, 0.66f, 0.78f, 0.90f, 0.90f, 0.90f, 0.90f,
                        0.90f, 0.90f, 0.90f, 0.90f, 0.90f, 0.90f, 0.90f, 0.90f, 0.90f, 0.90f, 0.90f, 0.90f,
                        0.90f, 0.90f, 0.90f, 0.90f, 0.90f, 0.90f, 0.90f, 0.90f, 0.90f, 0.90f, 0.90f, 0.90f};
    const int count = static_cast<int>(sizeof(xs) / sizeof(xs[0]));
    for (int n = 0; n < count; ++n) {
        Motion mo = MakeMotion(xs[n], 0.0f, 0.0f, 0.0f);
        Update(&m, s, true, &mo, nullptr, 1.0 + n / 30.0);
        const RotVec rv = ExtractW(m.outputs[2]);
        const float lx = -rv.y;  // r0 = (0,0,-1): local.x = -w_y
        minLx = std::min(minLx, lx);
        maxLx = std::max(maxLx, lx);
    }
    if (DebugCape()) {
        std::printf("hardlimits minLx=%g maxLx=%g\n", minLx, maxLx);
    }
    CHECK(s.applied);
    CHECK(minLx >= -0.0005f - 1e-6f);
    CHECK(maxLx <= 0.0002f + 1e-6f);
    CHECK(minLx <= -0.0005f * 0.98f);
    CHECK(maxLx >= 0.0002f * 0.98f);
    CHECK(std::isfinite(minLx));
}

COA_TEST(CapePhysicsPerLinkAngleAtMost07) {
    ScopedSettings scoped;
    FakeModel m = MakeChain();
    State s;
    Motion still = MakeMotion(0.0f, 0.0f, 0.0f, 0.0f);
    Update(&m, s, true, &still, nullptr, 1.0);
    CHECK(s.applied);
    Config().gain = 400.0f;
    Config().maxBack = 1.5f;
    Config().maxForward = 0.5f;
    Config().maxSide = 0.5f;
    for (uint32_t k = 0; k < Links; ++k) {
        s.spring[k].v[0] = -24.0f;
        s.spring[k].v[1] = 3.0f;
    }
    Update(&m, s, true, &still, nullptr, 1.0 + 1.0 / 240.0);
    CHECK(s.applied);
    float maxAngle = 0.0f;
    for (uint32_t k = 0; k < Links; ++k) {
        const RotVec rv = ExtractW(m.outputs[2 + k]);
        if (DebugCape()) {
            std::printf("perlink k=%u angle=%g\n", k, rv.angle);
        }
        CHECK(std::isfinite(rv.angle));
        CHECK(rv.angle <= 0.7f + 1e-3f);
        maxAngle = std::max(maxAngle, rv.angle);
    }
    CHECK(maxAngle >= 0.699f);
}

COA_TEST(CapePhysicsFramerateIndependence) {
    ScopedSettings scoped;
    FakeModel m30 = MakeChain();
    FakeModel m60 = MakeChain();
    FakeModel m144 = MakeChain();
    CruiseTo(m30, 2.0f, 2.0f, 30);
    CruiseTo(m60, 2.0f, 2.0f, 60);
    CruiseTo(m144, 2.0f, 2.0f, 144);
    CHECK(AllOutputsFinite(m30) && AllOutputsFinite(m60) && AllOutputsFinite(m144));
    for (uint32_t k = 0; k < Links; ++k) {
        const float d1 = AngleBetween(m30.outputs[2 + k], m60.outputs[2 + k]);
        const float d2 = AngleBetween(m30.outputs[2 + k], m144.outputs[2 + k]);
        const float d3 = AngleBetween(m60.outputs[2 + k], m144.outputs[2 + k]);
        if (DebugCape()) {
            std::printf("framerate k=%u 30-60=%g 30-144=%g 60-144=%g\n", k, d1, d2, d3);
        }
        CHECK(d1 <= 0.02f);
        CHECK(d2 <= 0.02f);
        CHECK(d3 <= 0.02f);
    }
}

COA_TEST(CapePhysicsLongFrameNoKick) {
    ScopedSettings scoped;
    Config().windMix = 0.0f;
    FakeModel m = MakeChain();
    State s;
    Motion p0 = MakeMotion(0.0f, 0.0f, 0.0f, 0.0f);
    Update(&m, s, true, &p0, nullptr, 1.0);
    Motion p1 = MakeMotion(0.05f, 0.0f, 0.0f, 0.0f);
    Update(&m, s, true, &p1, nullptr, 1.0 + 1.0 / 30.0);
    Motion p2 = MakeMotion(0.15f, 0.0f, 0.0f, 0.0f);
    Update(&m, s, true, &p2, nullptr, 1.0 + 1.0 / 30.0 + 0.5);
    CHECK(s.applied);
    CHECK(s.worldPrimed);
    CHECK(!s.hasLastVel);
    for (uint32_t k = 0; k < Links; ++k) {
        CHECK(s.spring[k].primed);
        CHECK(std::fabs(s.spring[k].v[0]) < 1e-7f);
        CHECK(s.spring[k].v[1] == 0.0f);
        CHECK(ExtractW(m.outputs[2 + k]).angle < 1e-5f);
    }
    Motion p3 = MakeMotion(0.18f, 0.0f, 0.0f, 0.0f);
    Update(&m, s, true, &p3, nullptr, 1.0 + 1.0 / 30.0 + 0.5 + 1.0 / 30.0);
    CHECK(s.applied);
    CHECK(AllOutputsFinite(m));
}

COA_TEST(CapePhysicsZeroInputStatic) {
    ScopedSettings scoped;
    FakeModel m = MakeChain();
    State s;
    for (int n = 0; n <= 10; ++n) {
        Motion mo = MakeMotion(0.25f, -0.5f, 1.0f, 0.7f);
        Update(&m, s, true, &mo, nullptr, 1.0 + n / 30.0);
    }
    CHECK(s.applied);
    CHECK(m.transformCalls.size() == 55);
    CHECK(m.flagCalls.size() == 55);
    for (uint32_t k = 0; k < Links; ++k) {
        const RotVec rv = ExtractW(m.outputs[2 + k]);
        CHECK(rv.angle < 1e-5f);
        CHECK(m.outputs[2 + k].a0 > 0.99999f);
        CHECK(std::fabs(m.outputs[2 + k].d0) < 1e-6f && std::fabs(m.outputs[2 + k].d3 - 1.0f) < 1e-6f);
    }
}

COA_TEST(CapePhysicsNoNanOnExtremeInput) {
    ScopedSettings scoped;
    FakeModel m = MakeChain();
    State s;
    Motion still = MakeMotion(0.0f, 0.0f, 0.0f, 0.0f);
    Update(&m, s, true, &still, nullptr, 1.0);
    CHECK(s.applied);
    Motion big = MakeMotion(1e30f, -1e30f, 1e30f, 1e30f);
    Update(&m, s, true, &big, nullptr, 1.0 + 1.0 / 30.0);
    CHECK(AllOutputsFinite(m));
    Motion far = MakeMotion(1e15f, 0.0f, 0.0f, 0.0f);
    Update(&m, s, true, &far, nullptr, 1.0 + 2.0 / 30.0);
    CHECK(AllOutputsFinite(m));
    Motion inf = MakeMotion(INFINITY, 0.0f, 0.0f, 0.0f);
    Update(&m, s, true, &inf, nullptr, 1.0 + 3.0 / 30.0);
    CHECK(AllOutputsFinite(m));
    Motion nan = MakeMotion(NAN, 0.0f, 0.0f, 0.0f);
    Update(&m, s, true, &nan, nullptr, 1.0 + 4.0 / 30.0);
    CHECK(AllOutputsFinite(m));
    Motion nanFace = MakeMotion(0.0f, 0.0f, 0.0f, NAN);
    Update(&m, s, true, &nanFace, nullptr, 1.0 + 5.0 / 30.0);
    CHECK(AllOutputsFinite(m));
    Update(&m, s, true, &still, nullptr, NAN);
    CHECK(!s.applied);
    CHECK(AllOutputsFinite(m));
    Update(&m, s, true, &still, nullptr, -5.0);
    CHECK(!s.applied);
    Update(&m, s, true, &still, nullptr, 2.0);
    CHECK(s.applied);
    CHECK(AllOutputsFinite(m));
    Update(&m, s, true, &still, nullptr, 1e9);
    CHECK(AllOutputsFinite(m));
    Update(&m, s, true, &still, nullptr, 1e308);
    CHECK(AllOutputsFinite(m));
    CHECK(s.applied || !s.applied);
    Motion hugeStep = MakeMotion(0.0f, 0.0f, 0.0f, 0.0f);
    Update(&m, s, true, &hugeStep, nullptr, 1e308);
    CHECK(AllOutputsFinite(m));
}

COA_TEST(CapePhysicsAppendedGetsCustomFlare) {
    ScopedSettings scoped;
    FakeModel m = MakeChain(0.1f, 1.0f, 0.15f, 0);
    State s;
    Motion still = MakeMotion(0.0f, 0.0f, 0.0f, 0.0f);
    Update(&m, s, true, &still, nullptr, 1.0);
    CHECK(s.found);
    CHECK(s.applied);
    CHECK(s.bone[0] + Links == m.GetBoneCount());
    for (uint32_t k = 0; k < Links; ++k) {
        const RotVec rv = ExtractW(m.outputs[2 + k]);
        const float want = 0.82f * StrengthFlare(1.0f) * static_cast<float>(k + 1) / 15.0f;
        if (DebugCape()) {
            std::printf("appended k=%u y=%g want=%g\n", k, rv.y, want);
        }
        CHECK(std::fabs(rv.y - want) < 2e-5f);
        CHECK(std::fabs(rv.x) < 1e-6f);
        CHECK(std::fabs(rv.z) < 1e-6f);
    }
}

COA_TEST(CapePhysicsPlainChainFlareZero) {
    ScopedSettings scoped;
    FakeModel m = MakeChain();
    State s;
    Motion still = MakeMotion(0.0f, 0.0f, 0.0f, 0.0f);
    Update(&m, s, true, &still, nullptr, 1.0);
    CHECK(s.applied);
    CHECK(s.bone[0] + Links + 2 < m.GetBoneCount());
    for (uint32_t k = 0; k < Links; ++k) {
        CHECK(ExtractW(m.outputs[2 + k]).angle < 1e-6f);
    }
    Config().flare = 0.3f;
    Update(&m, s, true, &still, nullptr, 1.0 + 1.0 / 30.0);
    for (uint32_t k = 0; k < Links; ++k) {
        const RotVec rv = ExtractW(m.outputs[2 + k]);
        const float want = 0.3f * StrengthFlare(1.0f) * static_cast<float>(k + 1) / 15.0f;
        CHECK(std::fabs(rv.y - want) < 2e-5f);
    }
}

COA_TEST(CapePhysicsDepthWeighting) {
    ScopedSettings scoped;
    Config().windMix = 0.01f;
    FakeModel m = MakeChain();
    State s;
    for (int n = 0; n <= 90; ++n) {
        const float t = static_cast<float>(n) / 30.0f;
        Motion mo = MakeMotion(2.0f * t, 0.0f, 0.0f, 0.0f);
        Update(&m, s, true, &mo, nullptr, 1.0 + static_cast<double>(t));
    }
    CHECK(s.applied);
    const float span = s.pivot[0][2] - s.tip[4][2];
    const float denom = span > 0.1f ? span : 0.1f;
    const float depth0 = (s.pivot[0][2] - s.tip[0][2]) / denom;
    CHECK(std::fabs(depth0 - 0.15f / 0.87f) < 1e-4f);
    const float a0 = ExtractW(m.outputs[2]).angle;
    const float a4 = ExtractW(m.outputs[6]).angle;
    if (DebugCape()) {
        std::printf("depth0=%g a0=%g a4=%g\n", depth0, a0, a4);
    }
    CHECK(a0 > 0.0f);
    CHECK(a4 > a0 * 3.0f);
    CHECK(ExtractW(m.outputs[2]).y > 0.0f);
    CHECK(AllOutputsFinite(m));
}

COA_TEST(CapePhysicsWindSignAndTurnKick) {
    {
        ScopedSettings scoped;
        FakeModel m = MakeChain();
        CruiseTo(m, 2.0f, 1.5f, 30);
        const RotVec rv = ExtractW(m.outputs[2]);
        if (DebugCape()) {
            std::printf("wind w.x=%g w.y=%g w.z=%g angle=%g\n", rv.x, rv.y, rv.z, rv.angle);
        }
        CHECK(rv.y > 1e-4f);
        CHECK(rv.angle > 1e-4f);
    }
    {
        ScopedSettings scoped;
        FakeModel m = MakeChain();
        State s;
        const float facing[] = {0.0f, 0.0f, 0.05f, 0.15f, 0.25f};
        for (int n = 0; n < 5; ++n) {
            Motion mo = MakeMotion(0.0f, 0.0f, 0.0f, facing[n]);
            Update(&m, s, true, &mo, nullptr, 1.0 + n / 30.0);
        }
        const RotVec rv = ExtractW(m.outputs[2]);
        if (DebugCape()) {
            std::printf("turn w.x=%g w.y=%g angle=%g\n", rv.x, rv.y, rv.angle);
        }
        CHECK(rv.angle > 1e-4f);
        CHECK(rv.x < 0.0f);
    }
    {
        ScopedSettings scoped;
        Config().windMix = 0.0f;
        Config().turnMix = 0.0f;
        FakeModel m = MakeChain();
        State s;
        const float xs[] = {0.0f, 0.06f, 0.18f, 0.30f, 0.42f};
        for (int n = 0; n < 5; ++n) {
            Motion mo = MakeMotion(xs[n], 0.0f, 0.0f, 0.0f);
            Update(&m, s, true, &mo, nullptr, 1.0 + n / 30.0);
        }
        CHECK(s.applied);
        CHECK(ExtractW(m.outputs[2]).angle > 1e-4f);
        CHECK(AllOutputsFinite(m));
    }
}

COA_TEST(CapePhysicsWithinRangeBoundary) {
    const float o[3] = {0.0f, 0.0f, 0.0f};
    const float at[3] = {45.0f, 0.0f, 0.0f};
    CHECK(WithinRange(o, at));
    CHECK(WithinRange(at, o));
    const float inside[3] = {44.999f, 0.0f, 0.0f};
    CHECK(WithinRange(o, inside));
    const float outside[3] = {45.001f, 0.0f, 0.0f};
    CHECK(!WithinRange(o, outside));
    const float same[3] = {10.0f, 20.0f, 30.0f};
    CHECK(WithinRange(same, same));
    const float third = 45.0f / 1.7320508f;
    const float diag[3] = {third, third, third};
    CHECK(WithinRange(o, diag));
    const float diagOut[3] = {third * 1.0001f, third, third};
    CHECK(!WithinRange(o, diagOut));
}

COA_TEST(CapePhysicsVisiblePredicateTable) {
    CHECK(VisibleForPhysics(true, false, false, 1.0f, 1.0f, 1.0f));
    CHECK(!VisibleForPhysics(false, false, false, 1.0f, 1.0f, 1.0f));
    CHECK(!VisibleForPhysics(true, true, false, 1.0f, 1.0f, 1.0f));
    CHECK(!VisibleForPhysics(true, false, true, 1.0f, 1.0f, 1.0f));
    CHECK(!VisibleForPhysics(true, false, false, 0.0f, 1.0f, 1.0f));
    CHECK(!VisibleForPhysics(true, false, false, 1.0f, 0.0f, 1.0f));
    CHECK(!VisibleForPhysics(true, false, false, 1.0f, 1.0f, 0.0f));
    CHECK(!VisibleForPhysics(true, false, false, 1.0f, 1.0f, -0.5f));
    CHECK(VisibleForPhysics(true, false, false, 0.01f, 0.01f, 0.01f));
    CHECK(VisibleForPhysics(true, false, false, 255.0f, 255.0f, 0.5f));
}

COA_TEST(CapePhysicsSetCommandBadInputKeepsState) {
    ScopedSettings scoped;
    ScopedSink sink;
    CHECK(CommandCapeSet("coaCapeSet", "zeta 0.5") == 1);
    CHECK(std::fabs(Config().zeta - 0.5f) < 1e-6f);
    const Settings before = Config();
    struct Bad { const char* args; const char* message; };
    const Bad bad[] = {
        {"zeta 9", "coaCapeSet: zeta=9 out of range [0.05, 2] (unchanged)"},
        {"zeta abc", "coaCapeSet: invalid number 'abc' (unchanged)"},
        {"zeta NaN", "coaCapeSet: invalid number 'NaN' (unchanged)"},
        {"zeta inf", "coaCapeSet: invalid number 'inf' (unchanged)"},
        {"zeta 0.5x", "coaCapeSet: invalid number '0.5x' (unchanged)"},
        {"foo 1", "coaCapeSet: unknown setting 'foo'; known: enabled hz1..hz5 zeta gain heightPower maxBack maxForward maxSide windMix windMax worldMix turnMix flare customFlare"},
        {"zeta 0.5 7", "coaCapeSet: too many arguments (unchanged)"},
        {"enabled 2", "coaCapeSet: enabled=2 out of range [0, 1] (unchanged)"},
    };
    for (const Bad& b : bad) {
        g_lines.clear();
        CHECK(CommandCapeSet("coaCapeSet", b.args) == 1);
        CHECK(g_lines.size() == 1);
        if (g_lines.size() == 1) {
            if (DebugCape()) std::printf("bad [%s] -> [%s]\n", b.args, g_lines.back().c_str());
            CHECK(g_lines.back() == b.message);
        }
        CHECK(SameSettings(before, Config()));
    }
    const char* more[] = {"gain -1", "hz1 0.49", "hz5 10.001", "maxBack 2", "enabled 0.5", "zeta -0.1", "zeta", "  "};
    for (const char* a : more) {
        g_lines.clear();
        CHECK(CommandCapeSet("coaCapeSet", a) == 1);
        CHECK(g_lines.size() == 1);
        if (std::string(a) != "zeta" && std::string(a) != "  ") {
            CHECK(SameSettings(before, Config()));
        }
    }
    CHECK(std::fabs(Config().zeta - 0.5f) < 1e-6f);
}

COA_TEST(CapePhysicsSetCommandApplies) {
    ScopedSettings scoped;
    ScopedSink sink;
    const char* defaults = "enabled=1 hz1=3.2 hz2=2.8 hz3=2.4 hz4=2.1 hz5=1.9 zeta=0.42 gain=2 heightPower=1.6"
                           " maxBack=0.3 maxForward=0.012 maxSide=0.1 windMix=0.045 windMax=0.22 worldMix=0.1 turnMix=0.6 flare=0 customFlare=0.82";
    CHECK(CommandCapeSet("coaCapeSet", nullptr) == 1);
    CHECK(g_lines.size() == 1);
    if (g_lines.size() == 1) {
        if (g_lines.back() != defaults) std::printf("defaults mismatch: [%s]\n", g_lines.back().c_str());
        CHECK(g_lines.back() == defaults);
    }
    g_lines.clear();
    CHECK(CommandCapeSet("coaCapeSet", "   ") == 1);
    CHECK(g_lines.size() == 1 && g_lines.back() == defaults);
    g_lines.clear();
    CHECK(CommandCapeSet("coaCapeSet", "zeta") == 1);
    CHECK(g_lines.size() == 1 && g_lines.back() == "coaCapeSet: zeta=0.42");
    g_lines.clear();
    CHECK(CommandCapeSet("coaCapeSet", "zeta 0.5") == 1);
    CHECK(Config().zeta == 0.5f);
    CHECK(g_lines.size() == 1 && g_lines.back() == "coaCapeSet: zeta=0.5");
    g_lines.clear();
    CHECK(CommandCapeSet("coaCapeSet", "enabled 0") == 1);
    CHECK(!Config().enabled);
    CHECK(g_lines.size() == 1 && g_lines.back() == "coaCapeSet: enabled=0");
    g_lines.clear();
    CHECK(CommandCapeSet("coaCapeSet", "enabled 1.0") == 1);
    CHECK(Config().enabled);
    CHECK(g_lines.size() == 1 && g_lines.back() == "coaCapeSet: enabled=1");
    g_lines.clear();
    CHECK(CommandCapeSet("coaCapeSet", "hz3 4.5") == 1);
    CHECK(Config().hz[2] == 4.5f);
    CHECK(g_lines.size() == 1 && g_lines.back() == "coaCapeSet: hz3=4.5");
    g_lines.clear();
    CHECK(CommandCapeSet("coaCapeSet", "customFlare 0.5") == 1);
    CHECK(Config().customFlare == 0.5f);
    CHECK(g_lines.size() == 1 && g_lines.back() == "coaCapeSet: customFlare=0.5");
    g_lines.clear();
    CHECK(CommandCapeSet("coaCapeSet", "gain 0") == 1);
    CHECK(Config().gain == 0.0f);
    CHECK(g_lines.size() == 1 && g_lines.back() == "coaCapeSet: gain=0");
    g_lines.clear();
    CHECK(CommandCapeSet("coaCapeSet", "zeta 0.05") == 1);
    CHECK(Config().zeta == 0.05f);
    CHECK(g_lines.size() == 1 && g_lines.back() == "coaCapeSet: zeta=0.05");
    g_lines.clear();
    CHECK(CommandCapeSet("coaCapeSet", "zeta 2") == 1);
    CHECK(Config().zeta == 2.0f);
    CHECK(g_lines.size() == 1 && g_lines.back() == "coaCapeSet: zeta=2");
    g_lines.clear();
    CHECK(CommandCapeSet("coaCapeSet", "zeta 0.5") == 1);
    g_lines.clear();
    CHECK(CommandCapeSet("coaCapeSet", "") == 1);
    const char* modified = "enabled=1 hz1=3.2 hz2=2.8 hz3=4.5 hz4=2.1 hz5=1.9 zeta=0.5 gain=0 heightPower=1.6"
                           " maxBack=0.3 maxForward=0.012 maxSide=0.1 windMix=0.045 windMax=0.22 worldMix=0.1 turnMix=0.6 flare=0 customFlare=0.5";
    CHECK(g_lines.size() == 1);
    if (g_lines.size() == 1) {
        if (g_lines.back() != modified) std::printf("modified mismatch: [%s]\n", g_lines.back().c_str());
        CHECK(g_lines.back() == modified);
    }
    g_lines.clear();
    CHECK(CommandCapeSet("coaCapeSet", "zeta") == 1);
    CHECK(g_lines.size() == 1 && g_lines.back() == "coaCapeSet: zeta=0.5");
}
