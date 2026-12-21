#ifndef WOW_SOURCE_CONSOLE_DEVICE_DISPLAYFALLBACKPOLICY_H
#define WOW_SOURCE_CONSOLE_DEVICE_DISPLAYFALLBACKPOLICY_H

#include <cstdint>
#include "WoW/Source/DB/Rec/VideoHardwareRec.h"

enum EDisplayPolicyDecision : int32_t {
    DisplayPolicy_DbHit = 0,
    DisplayPolicy_InferHit = 1,
    DisplayPolicy_Fallback = 2,
    DisplayPolicy_Fatal = 3,
};

struct DisplayPolicyInput {
    bool adapterIdOk;
    bool adapterInferOk;
    bool displayAdapterPresent;
    bool exactHit;
    bool inferHit;
};

struct DisplayPolicyDecision {
    EDisplayPolicyDecision decision;
    const char* branch;
};

struct DisplayProbeLog {
    const char* branch;
    int32_t adapterIdRet;
    uint32_t vendorId;
    uint32_t deviceId;
    uint32_t driverVersionHi;
    uint32_t driverVersionLo;
    const char* driverSource;
    int32_t displayAdapterCount;
    int32_t displayPrimary;
    const char* rawDeviceId;
    const char* rawDeviceIdStatus;
    int32_t inferRet;
    uint32_t inferVendorId;
    uint32_t inferDeviceId;
    int32_t dbLoaded;
    int32_t dbNumRecords;
    int32_t dbReadFailed;
    int32_t setVideoIdxHit;
    const char* matchStage;
    uint32_t matchedVideoId;
    uint32_t finalVideoId;
    const char* videoHwSource;
};

DisplayPolicyDecision DisplayFallbackDecide(const DisplayPolicyInput& input);
bool DisplayVideoHwRecordSafe(const VideoHardwareRec& rec);
void DisplayBuildSyntheticVideoHw(VideoHardwareRec& out);
uint32_t DisplayFallbackVideoId();
void DisplayFormatProbeLog(const DisplayProbeLog& probe, char* out, uint32_t size);

#endif
