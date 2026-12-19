// Test doubles for the client symbols CoA.lib references (RealmDataClient: realm switch, WDB cache, reload UI;
// AnimationCountClient: the Engine model count). CoATests links CoA without the client libraries, and these symbols
// live in Wow's root-level sources (Client.cpp, Client_CVar.cpp, Client_Console.cpp) that no archive exports; linking
// the real client would pull the whole game into the test binary. Nothing here runs in a test path.
#include "WoW/Source/WowSvcs/WowSvcsClient/ClientServices.h"
#include "WoW/Source/Client.h"
#include "WoW/Source/Ui/GameUI.h"
#include "WoW/Source/WorldClient/Map.h"
#include "WoW/Source/WorldClient/World.h"
#include "Engine/Source/FrameScript/FrameScript.h"
#include "WoW/Source/ObjectMgrClient/ObjectMgrClient.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/WowServices/GruntLogin.h"
#include "WoW/Source/WowServices/RealmConnection.h"
#include "Engine/Source/Model2/M2Model.h"
#include "GameVersion.h"

// Values mirror the real initializers so a stubbed path sees the same pre-login state.
char s_localeCode[5] = "enUS";
int32_t s_locale = 0;
const char* s_dataDirectories[3] = { "Data\\", "..\\Data\\", "Data\\" };
uint16_t g_coaLogonBuild = GAME_BUILD;
uint32_t g_coaAuthSessionBuild = 12344;
uint32_t g_animationCount = 506;
int32_t CGGameUI::m_iCurrentMapID = 0;
CVar* ClientServices::s_realmNameVar = nullptr;

void FrameScript_Execute(const char*, const char*, const char*) {
}

int32_t CCommand_ReloadUI(const char*, const char*) {
    return 0;
}

void ListArchiveFiles(SArchive*, const char*, int32_t (*)(const char*, void*), void*) {
}

void CMap::Load(const char*, int32_t) {
}

namespace World {
bool MapIsDungeon() {
    return false;
}
}

CGPlayer_C* ClntObjMgrGetActivePlayerObj() {
    return nullptr;
}

void GameTablesInitialize() {
}

void ClientServices::InitLoginServerCVars(int32_t, const char*) {
}