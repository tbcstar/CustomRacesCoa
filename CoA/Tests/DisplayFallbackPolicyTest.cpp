#include "CoA/Tests/TestMain.h"
#include "WoW/Source/ConsoleDevice/DisplayFallbackPolicy.h"

#include <cstring>
#include <string>

namespace {
    DisplayPolicyInput Input(bool adapterIdOk, bool adapterInferOk, bool displayAdapterPresent, bool exactHit, bool inferHit) {
        DisplayPolicyInput input = {};
        input.adapterIdOk = adapterIdOk;
        input.adapterInferOk = adapterInferOk;
        input.displayAdapterPresent = displayAdapterPresent;
        input.exactHit = exactHit;
        input.inferHit = inferHit;
        return input;
    }

    DisplayProbeLog BaseProbe() {
        DisplayProbeLog probe = {};
        probe.branch = "fallback_db_generic";
        probe.adapterIdRet = 1;
        probe.vendorId = 0x10DE;
        probe.deviceId = 0x2684;
        probe.driverVersionHi = 0x0000001F;
        probe.driverVersionLo = 0x00001234;
        probe.driverSource = "d3d9";
        probe.displayAdapterCount = 2;
        probe.displayPrimary = 1;
        probe.rawDeviceId = "PCI\\VEN_10DE&DEV_2684";
        probe.rawDeviceIdStatus = "ok";
        probe.inferRet = 0;
        probe.inferVendorId = 0xFFFF;
        probe.inferDeviceId = 0;
        probe.dbLoaded = 1;
        probe.dbNumRecords = 7;
        probe.dbReadFailed = 1;
        probe.setVideoIdxHit = 0;
        probe.matchStage = "none";
        probe.matchedVideoId = 0;
        probe.finalVideoId = 1;
        probe.videoHwSource = "db";
        return probe;
    }

    bool Contains(const char* line, const char* needle) {
        return std::strstr(line, needle) != nullptr;
    }

    void CheckFields(const char* line) {
        static const char* fields[] = {
            "DisplayProbe:", "branch=", "adapterIdRet=", "vid=", "did=", "dverHi=", "dverLo=",
            "driverSource=", "displayAdapterCount=", "displayPrimary=", "rawDeviceId=",
            "rawDeviceIdStatus=", "inferRet=", "inferVendor=", "inferDid=", "dbLoaded=",
            "dbNumRecords=", "dbReadFailed=", "setVideoIdxHit=", "matchStage=",
            "matchedVideoId=", "finalVideoId=", "videoHwSource=",
        };

        for (const char* field : fields) {
            CHECK(Contains(line, field));
        }
    }
}

COA_TEST(DisplayFallback_ExactHit) {
    DisplayPolicyDecision d = DisplayFallbackDecide(Input(true, false, false, true, false));
    CHECK(d.decision == DisplayPolicy_DbHit);
    CHECK(std::strcmp(d.branch, "db_hit") == 0);
}

COA_TEST(DisplayFallback_InferHit) {
    DisplayPolicyDecision d = DisplayFallbackDecide(Input(true, true, false, false, true));
    CHECK(d.decision == DisplayPolicy_InferHit);
    CHECK(std::strcmp(d.branch, "infer_hit") == 0);
}

COA_TEST(DisplayFallback_UnknownVideoCardStillStarts) {
    DisplayPolicyDecision d = DisplayFallbackDecide(Input(true, false, true, false, false));
    CHECK(d.decision == DisplayPolicy_Fallback);
    CHECK(std::strcmp(d.branch, "fallback") == 0);
}

COA_TEST(DisplayFallback_AdapterIdZeroButDisplayPresent) {
    DisplayPolicyDecision d = DisplayFallbackDecide(Input(false, false, true, false, false));
    CHECK(d.decision == DisplayPolicy_Fallback);
    CHECK(std::strcmp(d.branch, "fallback") == 0);
}

COA_TEST(DisplayFallback_InferOkNoHit) {
    DisplayPolicyDecision d = DisplayFallbackDecide(Input(false, true, false, false, false));
    CHECK(d.decision == DisplayPolicy_Fallback);
    CHECK(std::strcmp(d.branch, "fallback") == 0);
}

COA_TEST(DisplayFallback_NoDeviceIsFatal) {
    DisplayPolicyDecision d = DisplayFallbackDecide(Input(false, false, false, false, false));
    CHECK(d.decision == DisplayPolicy_Fatal);
    CHECK(std::strcmp(d.branch, "fatal_no_device") == 0);
}

COA_TEST(DisplayFallback_SyntheticRecordIsSafe) {
    VideoHardwareRec rec;
    DisplayBuildSyntheticVideoHw(rec);
    CHECK(DisplayVideoHwRecordSafe(rec));
    CHECK(DisplayFallbackVideoId() == 1);
    CHECK(rec.m_id == 1);
    CHECK(rec.m_vendorID == 0xFFFF);
    CHECK(rec.m_deviceID == 0);
    CHECK(rec.m_farclipIdx >= 0 && rec.m_farclipIdx <= 4);
    CHECK(rec.m_detailDoodadDensityIdx >= 0 && rec.m_detailDoodadDensityIdx <= 3);
    CHECK(rec.m_animatingDoodadIdx >= 0 && rec.m_animatingDoodadIdx <= 1);
    CHECK(rec.m_waterLodidx >= 0 && rec.m_waterLodidx <= 1);
    CHECK(rec.m_particleDensityIdx >= 0 && rec.m_particleDensityIdx <= 3);
    CHECK(rec.m_unitDrawDistIdx >= 0 && rec.m_unitDrawDistIdx <= 3);
    CHECK(rec.m_smallCullDistIdx >= 0 && rec.m_smallCullDistIdx <= 3);
    CHECK(rec.m_resolutionIdx == 4);
    // Synthetic must not drop an unknown card to the lowest default tier.
    CHECK(rec.m_detailDoodadDensityIdx > 0);
    CHECK(rec.m_particleDensityIdx > 0);
    CHECK(rec.m_oglOverrides != nullptr && rec.m_d3DOverrides != nullptr);
}

COA_TEST(DisplayFallback_RejectsUnsafeRecord) {
    VideoHardwareRec rec;
    DisplayBuildSyntheticVideoHw(rec);
    CHECK(DisplayVideoHwRecordSafe(rec));

    rec.m_resolutionIdx = 7;
    CHECK(!DisplayVideoHwRecordSafe(rec));
    DisplayBuildSyntheticVideoHw(rec);
    rec.m_detailDoodadDensityIdx = 4;
    CHECK(!DisplayVideoHwRecordSafe(rec));
    DisplayBuildSyntheticVideoHw(rec);
    rec.m_oglOverrides = nullptr;
    CHECK(!DisplayVideoHwRecordSafe(rec));
    DisplayBuildSyntheticVideoHw(rec);
    rec.m_d3DOverrides = nullptr;
    CHECK(!DisplayVideoHwRecordSafe(rec));
    DisplayBuildSyntheticVideoHw(rec);
    rec.m_farclipIdx = -1;
    CHECK(!DisplayVideoHwRecordSafe(rec));
}

COA_TEST(DisplayFallback_ProbeLogFields) {
    char line[2048];
    DisplayProbeLog probe = BaseProbe();
    DisplayFormatProbeLog(probe, line, sizeof(line));
    CheckFields(line);
    CHECK(Contains(line, "vid=0x10DE"));
    CHECK(Contains(line, "did=0x2684"));
    CHECK(Contains(line, "rawDeviceId=\"PCI\\VEN_10DE&DEV_2684\""));
    CHECK(Contains(line, "dbNumRecords=7"));
    CHECK(Contains(line, "dbReadFailed=1"));
    CHECK(Contains(line, "finalVideoId=1"));
    CHECK(Contains(line, "branch=fallback_db_generic"));
    CHECK(std::strlen(line) < 2048);

    probe.dbNumRecords = 0;
    probe.dbLoaded = 0;
    probe.dbReadFailed = 0;
    probe.branch = "fallback_synthetic";
    probe.videoHwSource = "synthetic";
    DisplayFormatProbeLog(probe, line, sizeof(line));
    CheckFields(line);
    CHECK(Contains(line, "dbNumRecords=0"));
    CHECK(Contains(line, "dbReadFailed=0"));
    CHECK(Contains(line, "branch=fallback_synthetic"));
    CHECK(std::strlen(line) < 2048);

    static const char* branches[] = {
        "db_hit", "infer_hit", "fallback_db_generic", "fallback_synthetic", "fatal_no_device",
    };
    for (const char* branch : branches) {
        probe.branch = branch;
        DisplayFormatProbeLog(probe, line, sizeof(line));
        CHECK(Contains(line, branch));
        CHECK(std::strlen(line) < 2048);
    }

    char tiny[8];
    DisplayFormatProbeLog(probe, tiny, sizeof(tiny));
    CHECK(std::strlen(tiny) < sizeof(tiny));
    DisplayFormatProbeLog(probe, nullptr, 0);
}
