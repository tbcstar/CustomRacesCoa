#include "WoW/Source/ConsoleDevice/DisplayFallbackPolicy.h"

#include <cstdio>

namespace {
    bool InRange(int32_t value, int32_t low, int32_t high) {
        return value >= low && value <= high;
    }

    const char* Text(const char* value) {
        return value ? value : "(null)";
    }
}

DisplayPolicyDecision DisplayFallbackDecide(const DisplayPolicyInput& input) {
    if (input.exactHit) {
        return { DisplayPolicy_DbHit, "db_hit" };
    }

    if (input.inferHit) {
        return { DisplayPolicy_InferHit, "infer_hit" };
    }

    if (input.adapterIdOk || input.adapterInferOk || input.displayAdapterPresent) {
        return { DisplayPolicy_Fallback, "fallback" };
    }

    return { DisplayPolicy_Fatal, "fatal_no_device" };
}

bool DisplayVideoHwRecordSafe(const VideoHardwareRec& rec) {
    // Bounds cover every array ConsoleDetectSetDefaults indexes with a video index.
    return InRange(rec.m_farclipIdx, 0, 4)
        && InRange(rec.m_detailDoodadDensityIdx, 0, 3)
        && InRange(rec.m_animatingDoodadIdx, 0, 1)
        && InRange(rec.m_waterLodidx, 0, 1)
        && InRange(rec.m_particleDensityIdx, 0, 3)
        && InRange(rec.m_unitDrawDistIdx, 0, 3)
        && InRange(rec.m_smallCullDistIdx, 0, 3)
        && InRange(rec.m_resolutionIdx, 0, 6)
        && rec.m_oglOverrides != nullptr
        && rec.m_d3DOverrides != nullptr;
}

void DisplayBuildSyntheticVideoHw(VideoHardwareRec& out) {
    out.m_id = 1;
    out.m_vendorID = 0xFFFF;
    out.m_deviceID = 0;
    out.m_farclipIdx = 2;
    out.m_terrainLoddistIdx = 0;
    out.m_terrainShadowLod = 1;
    out.m_detailDoodadDensityIdx = 2;
    out.m_detailDoodadAlpha = 255;
    out.m_animatingDoodadIdx = 0;
    out.m_trilinear = 1;
    out.m_numLights = 2;
    out.m_specularity = 1;
    out.m_waterLodidx = 0;
    out.m_particleDensityIdx = 1;
    out.m_unitDrawDistIdx = 1;
    out.m_smallCullDistIdx = 1;
    out.m_resolutionIdx = 4;
    out.m_baseMipLevel = 0;
    out.m_oglOverrides = "";
    out.m_d3DOverrides = "";
    out.m_fixLag = 0;
    out.m_multisample = 0;
    out.m_atlasdisable = 0;
}

uint32_t DisplayFallbackVideoId() {
    return 1;
}

void DisplayFormatProbeLog(const DisplayProbeLog& probe, char* out, uint32_t size) {
    if (!out || size == 0) {
        return;
    }

    std::snprintf(out, size,
        "DisplayProbe: branch=%s adapterIdRet=%d vid=0x%04X did=0x%04X dverHi=0x%08X dverLo=0x%08X "
        "driverSource=%s displayAdapterCount=%d displayPrimary=%d rawDeviceId=\"%s\" rawDeviceIdStatus=%s "
        "inferRet=%d inferVendor=0x%04X inferDid=0x%04X dbLoaded=%d dbNumRecords=%d dbReadFailed=%d "
        "setVideoIdxHit=%d matchStage=%s matchedVideoId=%u finalVideoId=%u videoHwSource=%s",
        Text(probe.branch),
        static_cast<int>(probe.adapterIdRet),
        static_cast<unsigned>(probe.vendorId),
        static_cast<unsigned>(probe.deviceId),
        static_cast<unsigned>(probe.driverVersionHi),
        static_cast<unsigned>(probe.driverVersionLo),
        Text(probe.driverSource),
        static_cast<int>(probe.displayAdapterCount),
        static_cast<int>(probe.displayPrimary),
        Text(probe.rawDeviceId),
        Text(probe.rawDeviceIdStatus),
        static_cast<int>(probe.inferRet),
        static_cast<unsigned>(probe.inferVendorId),
        static_cast<unsigned>(probe.inferDeviceId),
        static_cast<int>(probe.dbLoaded),
        static_cast<int>(probe.dbNumRecords),
        static_cast<int>(probe.dbReadFailed),
        static_cast<int>(probe.setVideoIdxHit),
        Text(probe.matchStage),
        static_cast<unsigned>(probe.matchedVideoId),
        static_cast<unsigned>(probe.finalVideoId),
        Text(probe.videoHwSource));
}
