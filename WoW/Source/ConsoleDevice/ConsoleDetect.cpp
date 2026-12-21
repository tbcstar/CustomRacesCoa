#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <windows.h>
#include "ConsoleDetect.h"
#include "DisplayFallbackPolicy.h"
#include "Engine/Source/Gx/CGxFormat.h"
#include "Engine/Source/Gx/Gx.h"
#include "Engine/Source/Os/Gui.h"
#include "Engine/Source/Os/Processor.h"
#include "Engine/Source/Os/System.h"
#include "Engine/Source/Storm/H/storm.h"
#include "WoW/Source/Client.h"
#include "WoW/Source/Hardware.h"

// STATIC: 0x00ADBE24
static CpuHardware s_cpuHwSettings[] = {
    { 0, 0, 0, 0, 0, 0 },
    { 1, 1, 1, 1, 1, 1 },
};

// STATIC: 0x00ADBE54
static SoundHardware s_soundHwSettings = { 1, false };

// STATIC: 0x00ADBE5C
static uint32_t s_detailDoodadDensity[] = { 8, 12, 16, 24 };

// STATIC: 0x00ADBE6C
static bool s_animatingDoodads[] = { false, false, false, true };

// STATIC: 0x00ADBE70
static uint32_t s_waterLOD[] = { 0, 0, 0, 1 };

// STATIC: 0x00ADBE80
static float s_particleDensity[] = { 0.3f, 0.4f, 0.5f, 0.6f, 0.9f, 1.0f, 1.0f, 1.0f };

// STATIC: 0x00ADBEA0
static float s_unitDrawDist[] = { 35.0f, 50.0f, 50.0f, 75.0f, 75.0f, 300.0f, 300.0f, 300.0f };

// STATIC: 0x00ADBEC0
static float s_smallCull[] = { 0.08f, 0.08f, 0.07f, 0.07f, 0.07f, 0.07f, 0.04f, 0.04f };

// STATIC: 0x00ADBEE0
static float s_distCull[] = { 350.0f, 350.0f, 400.0f, 400.0f, 450.0f, 450.0f, 500.0f, 500.0f };

// STATIC: 0x00ADBF00
static float s_farClip[] = { 200.0f, 277.0f, 300.0f, 350.0f, 350.0f, 400.0f, 450.0f, 550.0f, 450.0f, 777.0f };

// STATIC: 0x00ADBF28
static const char* s_hwRegNames[] = { "HWCpuIdx", "HWMemIdx", "HWVideoID", "HWSoundIdx" };

// STATIC: 0x00CABE98
static CGxFormat s_formats[] = {
    CGxFormat(false, { 640, 480 }, CGxFormat::Fmt_Rgb565, CGxFormat::Fmt_Ds160, 60, 0, true, false, true, true, 0),
    CGxFormat(false, { 800, 600 }, CGxFormat::Fmt_Rgb565, CGxFormat::Fmt_Ds160, 60, 0, true, false, true, true, 0),
    CGxFormat(false, { 640, 480 }, CGxFormat::Fmt_ArgbX888, CGxFormat::Fmt_Ds24X, 60, 0, true, false, true, true, 0),
    CGxFormat(false, { 800, 600 }, CGxFormat::Fmt_ArgbX888, CGxFormat::Fmt_Ds24X, 60, 0, true, false, true, true, 0),
    CGxFormat(false, { 1024, 768 }, CGxFormat::Fmt_ArgbX888, CGxFormat::Fmt_Ds24X, 60, 0, true, false, true, true, 0),
    CGxFormat(false, { 1280, 1024 }, CGxFormat::Fmt_ArgbX888, CGxFormat::Fmt_Ds24X, 60, 0, true, false, true, true, 0),
    CGxFormat(false, { 1600, 1200 }, CGxFormat::Fmt_ArgbX888, CGxFormat::Fmt_Ds24X, 60, 0, true, false, true, true, 0),
};

// VERIFY: 419fe4e8 auto

static bool s_videoDbReadFailed = false;
static bool s_usedDisplayFallback = false;
static void (*s_prevReadFailedHook)(const char*, const char*) = nullptr;

static bool ContainsVideoHardwareDbc(const char* name) {
    if (!name) {
        return false;
    }
    static const char kNeedle[] = "videohardware.dbc";
    for (const char* p = name; *p; ++p) {
        int32_t i = 0;
        while (kNeedle[i] && p[i]) {
            char c = p[i];
            if (c >= 'A' && c <= 'Z') {
                c = static_cast<char>(c - 'A' + 'a');
            }
            if (c != kNeedle[i]) {
                break;
            }
            ++i;
        }
        if (!kNeedle[i]) {
            return true;
        }
    }
    return false;
}

static void VideoDbReadFailedHook(const char* name, const char* archive) {
    if (ContainsVideoHardwareDbc(name) && !s_videoDbReadFailed) {
        s_videoDbReadFailed = true;
        char clean[400];
        uint32_t j = 0;
        if (archive) {
            for (uint32_t i = 0; archive[i] && j + 1 < sizeof(clean); ++i) {
                char c = archive[i];
                clean[j++] = (c == '\r' || c == '\n') ? ' ' : c;
            }
        }
        clean[j] = '\0';
        char line[1024];
        std::snprintf(line, sizeof(line), "DisplayProbe: dbReadFailed file=VideoHardware.dbc archive=\"%s\"", clean);
        GxLog("%s", line);
        GxLogFlush();
    }
    if (s_prevReadFailedHook) {
        s_prevReadFailedHook(name, archive);
    }
}

static bool ProbeDisplayAdapters(int32_t* count, bool* hasPrimary, char* rawDeviceId, uint32_t rawSize, const char** status) {
    int32_t found = 0;
    bool primary = false;
    if (rawSize > 0) {
        rawDeviceId[0] = '\0';
    }
    const char* result = "empty";
    DISPLAY_DEVICEA device;
    for (DWORD i = 0;; ++i) {
        memset(&device, 0, sizeof(device));
        device.cb = sizeof(device);
        if (!EnumDisplayDevicesA(nullptr, i, &device, 0)) {
            if (i == 0) {
                static char failedStatus[32];
                std::snprintf(failedStatus, sizeof(failedStatus), "failed_at_%lu", static_cast<unsigned long>(i));
                result = failedStatus;
            }
            break;
        }
        ++found;
        if (!primary && (device.StateFlags & DISPLAY_DEVICE_PRIMARY_DEVICE)) {
            primary = true;
            if (rawSize > 0) {
                size_t n = strlen(device.DeviceID);
                if (n >= rawSize) {
                    n = rawSize - 1;
                }
                memcpy(rawDeviceId, device.DeviceID, n);
                rawDeviceId[n] = '\0';
            }
        }
    }
    if (found > 0) {
        if (!primary) {
            result = "no_primary";
        } else if (rawSize > 0 && rawDeviceId[0] == '\0') {
            result = "empty";
        } else {
            result = "ok";
        }
    }
    *count = found;
    *hasPrimary = primary;
    *status = result;
    return found > 0;
}

static VideoHardwareRec* GetVideoRecordSafe(int32_t id) {
    if (g_videoHardwareDB.m_numRecords <= 0 || g_videoHardwareDB.m_records == nullptr || g_videoHardwareDB.m_recordsById == nullptr) {
        return nullptr;
    }
    return g_videoHardwareDB.GetRecord(id);
}

static const VideoHardwareRec* PickFallbackRecord(uint32_t* outId, const char** outSource) {
    static const uint32_t kGenericIds[] = { 1, 168, 169, 170 };
    if (g_videoHardwareDB.m_numRecords > 0 && g_videoHardwareDB.m_records != nullptr && g_videoHardwareDB.m_recordsById != nullptr) {
        for (uint32_t id : kGenericIds) {
            const VideoHardwareRec* rec = g_videoHardwareDB.GetRecord(static_cast<int32_t>(id));
            if (rec != nullptr && rec->m_vendorID == 0xFFFF && DisplayVideoHwRecordSafe(*rec)) {
                if (outId) {
                    *outId = DisplayFallbackVideoId();
                }
                if (outSource) {
                    *outSource = "db";
                }
                return rec;
            }
        }
    }
    static VideoHardwareRec s_synthetic;
    static bool s_syntheticBuilt = false;
    if (!s_syntheticBuilt) {
        DisplayBuildSyntheticVideoHw(s_synthetic);
        s_syntheticBuilt = true;
    }
    if (outId) {
        *outId = DisplayFallbackVideoId();
    }
    if (outSource) {
        *outSource = "synthetic";
    }
    return &s_synthetic;
}

static void LogDisplayProbe(const DisplayProbeLog& probe) {
    char line[2048];
    DisplayFormatProbeLog(probe, line, sizeof(line));
    GxLog("%s", line);
}

// OFFSET: 0x0076B3F0
void ConsoleDetectSetDefaults(DefaultSettings& defaults, const Hardware& hardware) {
    const VideoHardwareRec* video = hardware.m_videoHw;
    const CpuHardware* cpu = hardware.m_cpuHw;

    defaults.m_farClip = s_farClip[2 * video->m_farclipIdx + cpu->m_farclipIdx];
    defaults.m_terrainShadowLOD = video->m_terrainShadowLod;
    defaults.m_detailDoodadDensity = s_detailDoodadDensity[video->m_detailDoodadDensityIdx];
    defaults.m_detailDoodadAlpha = video->m_detailDoodadAlpha;
    defaults.m_animatingDoodads = s_animatingDoodads[2 * video->m_animatingDoodadIdx + cpu->m_animatingDoodadIdx];
    defaults.m_trilinear = video->m_trilinear != 0;
    defaults.m_numLights = video->m_numLights;
    defaults.m_specular = video->m_specularity != 0;
    defaults.m_specularity = video->m_specularity != 0;
    defaults.m_waterLOD = s_waterLOD[2 * video->m_waterLodidx + cpu->m_waterLODIdx];
    defaults.m_particleDensity = s_particleDensity[2 * video->m_particleDensityIdx + cpu->m_particleDensityIdx];
    defaults.m_unitDrawDist = s_unitDrawDist[2 * video->m_unitDrawDistIdx + cpu->m_unitDrawDistIdx];
    defaults.m_smallCull = s_smallCull[2 * video->m_smallCullDistIdx + cpu->m_smallCullDistIdx];
    defaults.m_distCull = s_distCull[2 * video->m_smallCullDistIdx + cpu->m_smallCullDistIdx];
    defaults.m_format = &s_formats[video->m_resolutionIdx];
    defaults.m_baseMipLevel = video->m_baseMipLevel;
    defaults.unk_0019 = true;
    defaults.m_numChannels = 0;
    defaults.m_fivePointOne = false;
}

// VERIFY: 2f86cffe auto
// OFFSET: 0x0076B520
void ConsoleDetectSetDefaultsFormat(DefaultSettings& defaults, const Hardware& hardware) {
    defaults.m_format = &s_formats[hardware.m_videoHw->m_resolutionIdx];
}

// VERIFY: d4b42eb1 auto
// OFFSET: 0x0076B540
static void SetVideoIdx(Hardware& hardware) {
    for (int32_t i = 1; i < g_videoHardwareDB.m_numRecords; i++) {
        const VideoHardwareRec* rec = i < 0 || i >= g_videoHardwareDB.m_numRecords ? nullptr : &g_videoHardwareDB.m_records[i];

        if (hardware.m_videoDevice.m_vendorID == rec->m_vendorID && hardware.m_videoDevice.m_deviceID == rec->m_deviceID) {
            hardware.m_videoID = rec->m_id;
            return;
        }
    }
}

// VERIFY: b9267b57 manual
// OFFSET: 0x0076B5A0
static void ShowFatalMessageBox(int32_t stringID, const char* message) {
    Startup_StringsRec* titleRec = g_startup_StringsDB.GetRecord(1);
    const char* caption = titleRec ? titleRec->m_message : "World of Warcraft";
    Startup_StringsRec* rec = g_startup_StringsDB.GetRecord(stringID);

    OsGuiMessageBox(OsGuiGetWindow(OSGUI_WINDOW_TYPE_FRONT), OSGUI_MESSAGE_STYLE_OK, rec ? rec->m_message : message, caption);
    exit(0);
}

// VERIFY: ddc03ad3 auto
// OFFSET: 0x0076B620
void ConsoleDetectSaveHardware(const Hardware& hardware, bool& changed) {
    uint32_t cpuIdx;
    uint32_t memIdx;
    uint32_t videoID;
    uint32_t soundIdx;

    if (!SRegLoadValue("World of Warcraft\\Client", s_hwRegNames[0], 0, &cpuIdx)) {
        cpuIdx = hardware.m_cpuIdx;
    }

    if (!SRegLoadValue("World of Warcraft\\Client", s_hwRegNames[1], 0, &memIdx)) {
        memIdx = hardware.m_memIdx;
    }

    if (!SRegLoadValue("World of Warcraft\\Client", s_hwRegNames[2], 0, &videoID)) {
        videoID = hardware.m_videoID;
    }

    if (!SRegLoadValue("World of Warcraft\\Client", s_hwRegNames[3], 0, &soundIdx)) {
        soundIdx = hardware.m_soundIdx;
    }

    bool genericVideo = videoID == 1 || videoID == 168 || videoID == 169 || videoID == 170;

    if (s_usedDisplayFallback) {
        changed = false;
    } else if (hardware.m_cpuIdx == cpuIdx && hardware.m_memIdx == memIdx && (genericVideo || hardware.m_videoID == videoID) && hardware.m_soundIdx == soundIdx) {
        changed = false;
    } else {
        Startup_StringsRec* titleRec = g_startup_StringsDB.GetRecord(1);
        const char* caption = titleRec ? titleRec->m_message : "World of Warcraft";
        Startup_StringsRec* rec = g_startup_StringsDB.GetRecord(5);
        const char* message = rec ? rec->m_message : "Hardware changed.  Reload default settings?";

        changed = OsGuiMessageBox(OsGuiGetWindow(OSGUI_WINDOW_TYPE_FRONT), OSGUI_MESSAGE_STYLE_YESNO, message, caption) == OSGUI_MESSAGE_RESULT_YESOK;
    }

    SRegSaveValue("World of Warcraft\\Client", s_hwRegNames[0], 0, hardware.m_cpuIdx);
    SRegSaveValue("World of Warcraft\\Client", s_hwRegNames[1], 0, hardware.m_memIdx);
    SRegSaveValue("World of Warcraft\\Client", s_hwRegNames[2], 0, hardware.m_videoID);
    SRegSaveValue("World of Warcraft\\Client", s_hwRegNames[3], 0, hardware.m_soundIdx);
}

// VERIFY: 7f8168dc manual
// OFFSET: 0x0076BA30
void ConsoleDetectDetectHardware(Hardware& hardware, bool& changed) {
    if (OsIsRemoteSession()) {
        ShowFatalMessageBox(12, "Running World of Warcraft through a Remote Desktop connection is not supported.  Exiting program.");
    }

    s_videoDbReadFailed = false;
    s_usedDisplayFallback = false;
    s_prevReadFailedHook = g_sfileReadFailedHook;
    g_sfileReadFailedHook = VideoDbReadFailedHook;
    g_videoHardwareDB.Load(__FILE__, __LINE__);
    g_sfileReadFailedHook = s_prevReadFailedHook;
    s_prevReadFailedHook = nullptr;

    bool dbUsable = g_videoHardwareDB.m_numRecords > 0 && g_videoHardwareDB.m_records != nullptr && g_videoHardwareDB.m_recordsById != nullptr;

    hardware.m_cpuIdx = static_cast<int64_t>(OsGetProcessorTicksPerSecond()) * 0.000001f > 1500.0f;
    hardware.m_memIdx = 0;
    hardware.m_videoID = 0;

    DisplayProbeLog probe{};
    probe.branch = "none";
    probe.driverSource = "none";
    probe.rawDeviceId = "";
    probe.rawDeviceIdStatus = "empty";
    probe.matchStage = "none";
    probe.videoHwSource = "db";
    probe.dbLoaded = g_videoHardwareDB.m_loaded ? 1 : 0;
    probe.dbNumRecords = g_videoHardwareDB.m_numRecords;
    probe.dbReadFailed = s_videoDbReadFailed ? 1 : 0;

    int32_t displayCount = 0;
    bool displayPrimary = false;
    char rawDeviceId[260] = { 0 };
    const char* rawStatus = "empty";
    DisplayPolicyInput in{};
    in.displayAdapterPresent = ProbeDisplayAdapters(&displayCount, &displayPrimary, rawDeviceId, sizeof(rawDeviceId), &rawStatus);
    probe.displayAdapterCount = displayCount;
    probe.displayPrimary = displayPrimary ? 1 : 0;
    probe.rawDeviceId = rawDeviceId;
    probe.rawDeviceIdStatus = rawStatus;

    int32_t adapterIdRet = GxAdapterID(hardware.m_videoDevice.m_vendorID, hardware.m_videoDevice.m_deviceID, hardware.m_videoDevice.m_driverVersionHi, hardware.m_videoDevice.m_driverVersionLo);
    in.adapterIdOk = adapterIdRet != 0;
    probe.adapterIdRet = adapterIdRet ? 1 : 0;
    probe.vendorId = hardware.m_videoDevice.m_vendorID;
    probe.deviceId = hardware.m_videoDevice.m_deviceID;
    probe.driverVersionHi = hardware.m_videoDevice.m_driverVersionHi;
    probe.driverVersionLo = hardware.m_videoDevice.m_driverVersionLo;
    if (!adapterIdRet) {
        probe.driverSource = "none";
    } else if (probe.driverVersionHi == 0 && probe.driverVersionLo == 0) {
        probe.driverSource = "enumdisplay";
    } else {
        probe.driverSource = "d3d9";
    }

    VideoHardwareRec* hit = nullptr;
    if (in.adapterIdOk && dbUsable) {
        SetVideoIdx(hardware);
        if (hardware.m_videoID) {
            probe.setVideoIdxHit = 1;
            hit = GetVideoRecordSafe(static_cast<int32_t>(hardware.m_videoID));
            if (hit) {
                in.exactHit = true;
                probe.matchStage = "exact";
                probe.matchedVideoId = static_cast<uint32_t>(hit->m_id);
            } else {
                hardware.m_videoID = 0;
            }
        }
    }

    if (!in.exactHit) {
        hardware.m_videoDevice.m_vendorID = 0xFFFF;
        probe.inferVendorId = hardware.m_videoDevice.m_vendorID;
        int32_t inferRet = GxAdapterInfer(hardware.m_videoDevice.m_deviceID);
        probe.inferRet = inferRet ? 1 : 0;
        probe.inferDeviceId = hardware.m_videoDevice.m_deviceID;
        in.adapterInferOk = inferRet != 0 && hardware.m_videoDevice.m_deviceID != 0;
        if (in.adapterInferOk && dbUsable) {
            SetVideoIdx(hardware);
            if (hardware.m_videoID) {
                probe.setVideoIdxHit = 1;
                hit = GetVideoRecordSafe(static_cast<int32_t>(hardware.m_videoID));
                if (hit) {
                    in.inferHit = true;
                    probe.matchStage = "generic";
                    probe.matchedVideoId = static_cast<uint32_t>(hit->m_id);
                } else {
                    hardware.m_videoID = 0;
                }
            }
        }
    }

    DisplayPolicyDecision decision = DisplayFallbackDecide(in);
    if (decision.decision == DisplayPolicy_Fatal) {
        probe.branch = decision.branch;
        probe.finalVideoId = 0;
        LogDisplayProbe(probe);
        GxLogFlush();
        ShowFatalMessageBox(11, "Failed to find a suitable display device.  Exiting program.");
    } else if (decision.decision == DisplayPolicy_Fallback) {
        uint32_t fallbackId = 0;
        const char* source = "db";
        const VideoHardwareRec* rec = PickFallbackRecord(&fallbackId, &source);
        bool synthetic = std::strcmp(source, "synthetic") == 0;
        hardware.m_videoID = fallbackId;
        hardware.m_videoHw = const_cast<VideoHardwareRec*>(rec);
        s_usedDisplayFallback = true;
        probe.branch = synthetic ? "fallback_synthetic" : "fallback_db_generic";
        probe.videoHwSource = synthetic ? "synthetic" : "db";
        probe.finalVideoId = hardware.m_videoID;
        LogDisplayProbe(probe);
        GxLogFlush();
    } else {
        probe.branch = decision.branch;
        hardware.m_videoID = static_cast<uint32_t>(hit->m_id);
        hardware.m_videoHw = hit;
        probe.videoHwSource = "db";
        probe.finalVideoId = hardware.m_videoID;
        LogDisplayProbe(probe);
    }

    hardware.m_soundIdx = 0;
    hardware.m_cpuHw = &s_cpuHwSettings[hardware.m_cpuIdx];
    hardware.m_soundHw = &s_soundHwSettings;

    ConsoleDetectSaveHardware(hardware, changed);

    char line[1024];
    GxLog("ConsoleDetectDetectHardware():");
    SStrPrintf(line, sizeof(line), "\tcpuIdx: %d", hardware.m_cpuIdx);
    GxLog(line);
    SStrPrintf(line, sizeof(line), "\tvideoID: %d", hardware.m_videoID);
    GxLog(line);
    SStrPrintf(line, sizeof(line), "\tsoundIdx: %d", hardware.m_soundIdx);
    GxLog(line);
    SStrPrintf(line, sizeof(line), "\tmemIdx: %d", hardware.m_memIdx);
    GxLog(line);
}
