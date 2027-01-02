// SPDX-License-Identifier: GPL-3.0-or-later
// Azeroth Remastered's HdTime.cpp; the cvars and their defaults (the donor pack's) are the donor's. hdTime works in every
// visual set; the sun and shadow cvars stay gated on visuals 2.
#include "WoW/Source/WorldClient/HD/HdTime.h"

#include "Engine/Source/ConsoleBase/ConsoleVar.h"
#include "WoW/Source/Ui/OptionCVars.h"
#include "WoW/Source/Ui/Visuals.h"
#include "WoW/Source/WorldClient/DayNight__DNInfo.h"

namespace {
    CVar* s_hdTime = nullptr;
    CVar* s_hdSunPath = nullptr;
    CVar* s_hdShadowSun = nullptr;
    CVar* s_hdShadowBillboard = nullptr;
    CVar* s_hdNightFloor = nullptr;
    CVar* s_hdAlwaysDay = nullptr;

    bool On() {
        return Visuals::Current() == Visuals::AzerothRemastered;
    }

    // Forced minutes since midnight (0 to 1439), or -1 when the override is off.
    int32_t ForcedMinutes() {
        if (!s_hdTime) return -1;  // any visuals: the override is the time of day, not a look
        float hours = s_hdTime->m_floatValue;
        if (hours < 0.0f && s_hdAlwaysDay && s_hdAlwaysDay->m_intValue) hours = 12.0f;   // hdAlwaysDay: the noon preset
        if (hours < 0.0f) return -1;
        if (hours >= 24.0f) hours = 0.0f;
        int32_t minutes = static_cast<int32_t>(hours * 60.0f + 0.5f);
        return minutes >= 1440 ? 0 : minutes;
    }
}

void HD::RegisterTimeCVars() {
    if (s_hdTime) return;
    s_hdTime = OptionCVars::Register("hdTime", "HD: -1 = real time, 0 to 24 = force this hour on this screen only", "-1");
    s_hdSunPath = OptionCVars::Register("hdSunPath", "HD: 0 = original sun, 1 = the sun sits where the world light comes from (like WoW Forever)", "1");
    s_hdShadowSun = OptionCVars::Register("hdShadowSun", "HD: 0 = original short shadows, 1 = shadows cast at the real sun height (long at dawn and dusk, like WoW Forever)", "1");
    s_hdShadowBillboard = OptionCVars::Register("hdShadowBillboard", "HD: 0 = original tree shadows (turn with the camera), 1 = tree leaf cards face the sun in the shadows (still), 2 = test: leaf cards cast no shadow", "1");
    s_hdNightFloor = OptionCVars::Register("hdNightFloor", "HD: lifts the night's ambient and diffuse light, 0 = original night, 1 = up to 3x at midnight; sky time fog unchanged", "0");
    s_hdAlwaysDay = OptionCVars::Register("hdAlwaysDay", "HD: 1 = always the noon light (same as hdTime 12; hdTime wins when set)", "0");
}

void HD::ApplyTimeOverride(DayNight::DNInfo* info) {
    int32_t minutes = ForcedMinutes();
    if (minutes < 0 || !info) return;
    info->m_timeOfDay = static_cast<uint32_t>(minutes);
    info->m_dayProgression = minutes * (1.0f / 1440.0f);
}

namespace {
    // Same curve as NightSky's Night(): 0 by day, 1 from 21:45 to 04:15.
    float NightAmount(float day) {
        auto smooth = [](float low, float high, float x) {
            const float t = x <= low ? 0.0f : (x >= high ? 1.0f : (x - low) / (high - low));
            return t * t * (3.0f - 2.0f * t);
        };
        return day > 0.5f ? smooth(0.823f, 0.906f, day) : 1.0f - smooth(0.177f, 0.240f, day);
    }

    void Lift(CImVector& c, float gain) {
        auto up = [gain](uint8_t v) {
            const float f = v * gain;
            return static_cast<uint8_t>(f >= 255.0f ? 255.0f : f);
        };
        c.r = up(c.r);
        c.g = up(c.g);
        c.b = up(c.b);
    }
}

// hdNightFloor: after SetLightColors so the derived mid lights and shadow colour are lifted too.
void HD::ApplyNightFloor(DayNight::DNInfo* info) {
    if (!info || !s_hdNightFloor) return;
    const float floor = OptionCVars::Float(s_hdNightFloor, 0.0f, 1.0f, 0.0f);
    if (floor <= 0.0f) return;
    const float night = NightAmount(info->m_dayProgression);
    if (night <= 0.0f) return;
    const float gain = 1.0f + 2.0f * floor * night;
    DayNight::CurrentLight& bands = info->m_bands;
    Lift(bands.m_ambient, gain);
    Lift(bands.m_diffuse, gain);
    Lift(info->m_light0.m_ambient, gain);
    Lift(info->m_light0.m_diffuse, gain);
    Lift(info->m_light0.m_mid0, gain);
    Lift(info->m_light0.m_mid1, gain);
    Lift(info->m_light1.m_ambient, gain);
    Lift(info->m_light1.m_diffuse, gain);
    Lift(info->m_light1.m_mid0, gain);
    Lift(info->m_light1.m_mid1, gain);
    Lift(info->m_shadowColor, gain);
}

int32_t HD::OverrideMinutes(int32_t realMinutes) {
    int32_t minutes = ForcedMinutes();
    return minutes < 0 ? realMinutes : minutes;
}

bool HD::SunFollowsLight() {
    return On() && OptionCVars::Bool(s_hdSunPath, false);
}

float HD::ShadowHeightScale() {
    return On() && OptionCVars::Bool(s_hdShadowSun, false) ? 1.0f : 5.0f;
}

bool HD::ShadowFullCasters() {
    return ShadowHeightScale() < 5.0f;
}

int32_t HD::ShadowBillboardMode() {
    // A bug fix, not a look, so every visual set gets it (stock trees' shadows turned with the camera).
    return OptionCVars::Int(s_hdShadowBillboard, 0, 2, 1);
}
