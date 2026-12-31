#include "WoW/Source/Ui/BodyShapeScripts.h"
#include "CoA/Source/Modules/EsteriaRaces.h"
#include "CharacterCreation.h"
#include "CoA/Source/Modules/CharacterCreate.h"
#include <cstdint>
#include <cstring>
#include <vector>
#include "Engine/Source/Tempest/C44Matrix.h"
#include "Engine/Source/Model2/M2Scene.h"
#include "WoW/Source/DB/Rec/SpellVisualKitRec.h"
#include "WoW/Source/DB/Rec/CharStartOutfitRec.h"
#include "WoW/Source/DB/Rec/SpellVisualEffectNameRec.h"
#include "Engine/Source/Model2/M2Model.h"
#include "Engine/Source/Model2/M2Shared.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "Engine/Source/Frame/CScriptObject.h"
#include "Engine/Source/Frame/CSimpleModel.h"
#include "Engine/Source/FrameScript/FrameScript.h"
#include "Engine/Source/FrameScript/FrameScript_Object.h"
#include "Engine/Source/lua-5.1/src/lauxlib.h"
#include "WoW/Common/ComponentCore/RetailRace.h"
#include "WoW/Source/Ui/BodyShapeScripts.h"
#include "Engine/Source/lua-5.1/src/lua.h"
#include "Engine/Source/Storm/H/storm.h"
#include "Engine/Source/SoundEngine/SoundEngine.h"
#include "WoW/Common/ComponentCore/CharacterComponent.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/DB/Rec/ChrClassesRec.h"
#include "WoW/Source/DB/Rec/ChrRacesRec.h"
#include "WoW/Source/DB/Rec/FactionGroupRec.h"
#include "WoW/Source/DB/Rec/FactionTemplateRec.h"
#include "WoW/Source/Glue/CharacterSelection.h"
#include "WoW/Source/Glue/CSimpleModelFFX.h"
#include "WoW/Source/Object/ObjectClient/Unit_C.h"
#include "WoW/Source/Ui/BarberShop.h"
#include "WoW/Source/Ui/LFGInfo.h"
#include "WoW/Source/WowSvcs/WowSvcsClient/ClientServices.h"
#include "WoW/Source/WowSvcs/WowSvcsClient/Types.h"


// VERIFY: a2e71192 auto
// OFFSET: 0x004E05B0
static int32_t Script_SetCharCustomizeFrame(lua_State* L) {
    if (!lua_isstring(L, 1)) {
        luaL_error(L, "Usage: SetCharCustomizeFrame(\"frameName\")");
        return 0;
    }

    CSimpleModelFFX* frame = static_cast<CSimpleModelFFX*>(CScriptObject::GetScriptObjectByName(lua_tolstring(L, 1, nullptr), CSimpleModel::GetObjectType()));

    if (frame) {
        CCharacterCreation::m_charCustomizeFrame = frame;
    }

    return 0;
}

// VERIFY: 3c9ef8ef manual
// OFFSET: 0x004DFA70
static int32_t Script_IsRaceClassRestricted(lua_State* L) {
    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: Script_IsRaceClassRestricted(raceID, classID)");
        return 0;
    }

    int32_t raceID = static_cast<int32_t>(static_cast<int64_t>(lua_tonumber(L, 1)));
    int32_t classID = static_cast<int32_t>(static_cast<int64_t>(lua_tonumber(L, 2)));
    bool restricted;

    switch (raceID) {
        case 1: {
            restricted = (CCharacterSelection::s_raceRestrictions[0] & (1 << classID)) != 0;
            break;
        }

        case 2: {
            restricted = (CCharacterSelection::s_raceRestrictions[5] & (1 << classID)) != 0;
            break;
        }

        case 3: {
            restricted = (CCharacterSelection::s_raceRestrictions[1] & (1 << classID)) != 0;
            break;
        }

        case 4: {
            restricted = (CCharacterSelection::s_raceRestrictions[3] & (1 << classID)) != 0;
            break;
        }

        case 5: {
            restricted = (CCharacterSelection::s_raceRestrictions[8] & (1 << classID)) != 0;
            break;
        }

        case 6: {
            restricted = (CCharacterSelection::s_raceRestrictions[7] & (1 << classID)) != 0;
            break;
        }

        case 7: {
            restricted = (CCharacterSelection::s_raceRestrictions[2] & (1 << classID)) != 0;
            break;
        }

        case 8: {
            restricted = (CCharacterSelection::s_raceRestrictions[6] & (1 << classID)) != 0;
            break;
        }

        case 10: {
            restricted = (CCharacterSelection::s_raceRestrictions[9] & (1 << classID)) != 0;
            break;
        }

        case 11: {
            restricted = (CCharacterSelection::s_raceRestrictions[4] & (1 << classID)) != 0;
            break;
        }

        default: {
            restricted = false;
            luaL_error(L, "Script_IsRaceClassRestricted: unsupported race ID(%d)", raceID);
            break;
        }
    }

    lua_pushnumber(L, restricted);
    return 1;
}

// VERIFY: 8e30f704 auto
// OFFSET: 0x004DFC90
static int32_t Script_UpdateCustomizationScene(lua_State* L) {
    CCharacterCreation::m_character->RenderPrep(0);
    return 0;
}

// VERIFY: 262c3be3 manual
// OFFSET: 0x004DFCA0
static int32_t Script_GetRandomName(lua_State* L) {
    char name[16];
    uint32_t length;

    do {
        CCharacterCreation::m_nameGen.GenerateName(name, 14);
        length = SStrLen(name);
    } while (length && (ClientServices::CharacterValidateName(name) != CHAR_NAME_SUCCESS || length < 4 || length > 10));

    lua_pushstring(L, name);
    return 1;
}

// VERIFY: d0094aee auto
// OFFSET: 0x004E0620
static int32_t Script_SetCharCustomizeBackground(lua_State* L) {
    if (!lua_isstring(L, 1)) {
        luaL_error(L, "Usage: SetCharCustomizeBackground(\"filename\")");
        return 0;
    }

    CCharacterCreation::SetCharCustomizeModel(lua_tolstring(L, 1, nullptr));
    return 0;
}

// VERIFY: 63616981 auto
// OFFSET: 0x004E0670
static int32_t Script_GetNameForRace(lua_State* L) {
    ChrRacesRec* raceRec = g_chrRacesDB.GetRecord(CCharacterCreation::m_character->m_data.m_preferences.m_raceID);
    const char* name = CGUnit_C::GetDisplayRaceNameFromRecord(raceRec, CCharacterCreation::m_character->m_data.m_preferences.m_sexID, nullptr);

    if (raceRec && name) {
        lua_pushstring(L, name);
        lua_pushstring(L, raceRec->m_clientFileString);
        return 2;
    }

    lua_pushnil(L);
    lua_pushnil(L);
    return 2;
}

// VERIFY: d4e5d7f0 manual
// OFFSET: 0x004E06F0
static int32_t Script_GetFactionForRace(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: GetFactionForRace(index)");
        return 0;
    }

    uint32_t index = static_cast<int32_t>(static_cast<int64_t>(lua_tonumber(L, 1))) - 1;
    int32_t raceID = index < CCharacterCreation::m_races.Count() ? CCharacterCreation::m_races.m_data[index] : 0;
    ChrRacesRec* raceRec = g_chrRacesDB.GetRecord(raceID);

    if (raceRec) {
        FactionTemplateRec* factionTemplate = g_factionTemplateDB.GetRecord(raceRec->m_factionID);

        if (factionTemplate) {
            for (int32_t i = 0; i < g_factionGroupDB.m_numRecords; i++) {
                FactionGroupRec* group = i >= 0 && i < g_factionGroupDB.m_numRecords ? &g_factionGroupDB.m_records[i] : nullptr;

                if (group && group->m_maskID && ((1 << group->m_maskID) & factionTemplate->m_factionGroup)) {
                    lua_pushstring(L, group->m_name);
                    lua_pushstring(L, group->m_internalName);
                    return 2;
                }
            }
        }
    }

    lua_pushnil(L);
    lua_pushnil(L);
    return 2;
}

// VERIFY: 3d7dbaad manual
// OFFSET: 0x004E0830
static int32_t Script_GetAvailableClasses(lua_State* L) {
    int32_t count = g_chrClassesDB.m_numRecords;
    // CoA: the extra classes push past Lua's default stack; without room the pushes overrun the heap.
    if (count > 0 && !lua_checkstack(L, 3 * count)) {
        luaL_error(L, "GetAvailableClasses: too many classes");
    }

    for (int32_t i = 0; i < count; i++) {
        ChrClassesRec* classRec = i >= 0 && i < g_chrClassesDB.m_numRecords ? &g_chrClassesDB.m_records[i] : nullptr;
        const char* name = CGUnit_C::GetDisplayClassNameFromRecord(classRec, CCharacterCreation::m_character->m_data.m_preferences.m_sexID, nullptr);
        bool available = ClientServices::Connection()->m_accountExpansion >= classRec->m_requiredExpansion;

        if (name) {
            lua_pushstring(L, name);
            lua_pushstring(L, classRec->m_filename);
            lua_pushnumber(L, available);
        } else {
            lua_pushnil(L);
            lua_pushnil(L);
            lua_pushnil(L);
        }
    }

    return 3 * count;
}

// VERIFY: 3d392030 auto
// OFFSET: 0x004E0900
int32_t Script_GetHairCustomization(lua_State* L) {
    int32_t raceID = CCharacterCreation::m_raceIndex < CCharacterCreation::m_races.Count() ? CCharacterCreation::m_races.m_data[CCharacterCreation::m_raceIndex] : 0;
    ChrRacesRec* raceRec = g_chrRacesDB.GetRecord(raceID);

    if (raceRec) {
        lua_pushstring(L, raceRec->m_hairCustomization);
        return 1;
    }

    lua_pushstring(L, "NORMAL");
    return 1;
}

// VERIFY: 485ac57c auto
// OFFSET: 0x004E0970
int32_t Script_GetFacialHairCustomization(lua_State* L) {
    int32_t raceID = CCharacterCreation::m_raceIndex < CCharacterCreation::m_races.Count() ? CCharacterCreation::m_races.m_data[CCharacterCreation::m_raceIndex] : 0;
    ChrRacesRec* raceRec = g_chrRacesDB.GetRecord(raceID);

    if (raceRec) {
        lua_pushstring(L, raceRec->m_facialHairCustomization[CCharacterCreation::m_character->m_data.m_preferences.m_sexID]);
        return 1;
    }

    lua_pushstring(L, "NORMAL");
    return 1;
}

// VERIFY: 611d2416 auto
// OFFSET: 0x004E09F0
static int32_t Script_GetSelectedRace(lua_State* L) {
    uint32_t raceIndex = CCharacterCreation::m_raceIndex;
    const uint32_t raceCount = CCharacterCreation::m_races.Count();

    // CoA: a cold creation screen has no index; report Human so the glue picks it.
    if (raceIndex >= raceCount) {
        const int32_t humanIndex = CCharacterCreation::FindRaceIndexByName("Human");
        if (humanIndex >= 0) {
            raceIndex = static_cast<uint32_t>(humanIndex);
        }
    }

    lua_pushnumber(L, raceIndex + 1);
    return 1;
}

// VERIFY: 72ee83a9 auto
// OFFSET: 0x004E0A30
static int32_t Script_GetSelectedSex(lua_State* L) {
    lua_pushnumber(L, g_scriptSexIndex[CCharacterCreation::m_character->m_data.m_preferences.m_sexID]);
    return 1;
}

// VERIFY: 0cf46c80 manual
// OFFSET: 0x004E0A60
static int32_t Script_GetSelectedClass(lua_State* L) {
    int32_t classID = CCharacterCreation::m_selectedClassID;
    ChrClassesRec* classRec = g_chrClassesDB.GetRecord(classID);

    if (!classRec) {
        return 0;
    }

    lua_pushstring(L, CGUnit_C::GetDisplayClassNameFromRecord(classRec, CCharacterCreation::m_character->m_data.m_preferences.m_sexID, nullptr));
    lua_pushstring(L, classRec->m_filename);

    int32_t index = 0;

    for (int32_t i = 0; i < g_chrClassesDB.m_numRecords; i++) {
        ChrClassesRec* rec = i >= 0 && i < g_chrClassesDB.m_numRecords ? &g_chrClassesDB.m_records[i] : nullptr;

        if (rec->m_id == classID) {
            index = i;
        }
    }

    lua_pushnumber(L, index + 1);

    uint8_t roles = CGLookingForGroup::GetClassRoles(CCharacterCreation::m_selectedClassID);
    lua_pushboolean(L, roles & 0x2);
    lua_pushboolean(L, roles & 0x4);
    lua_pushboolean(L, roles & 0x8);
    return 6;
}

// VERIFY: 8c236267 manual
// OFFSET: 0x004E0B50
static int32_t Script_CycleCharCustomization(lua_State* L) {
    // CoA: EsteriaCycle (orig table patch 0x00AC42BC): the Esteria "EA_*" commands take a string first argument.
    if (!lua_isnumber(L, 1)) {
        // CoA: class showcase (CharacterCreate.lua): EA_ANIM <AnimationData id> [blend] [readyOnly] -> length in ms,
        // 0 = no such animation, -1 = still loading (blend ms eases and waits for a load; a true 4th arg preloads only, never plays).
        if (lua_isstring(L, 1) && !std::strcmp(lua_tostring(L, 1), "EA_ANIM")) {
            CM2Model* model = CCharacterCreation::m_character ? CCharacterCreation::m_character->m_data.m_model : nullptr;
            const uint32_t id = static_cast<uint32_t>(static_cast<int64_t>(luaL_checknumber(L, 2)));
            double duration = -1;
            if (model && (model->m_fFlags & 1)) {
                duration = 0;
                M2Data* data = model->m_shared->m_data;
                const uint16_t index = model->HasSequence(id) ? model->FindSequenceIndex(data, id, 0) : 0xFFFF;
                if (index < data->m_sequences.m_count) {
                    const uint32_t blend = lua_isnumber(L, 3) ? static_cast<uint32_t>(lua_tonumber(L, 3)) : 0;
                    if (!(data->m_sequences[index].m_flags & 0x20)) {   // not in memory: playing it now would hold the old pose
                        model->LoadSequence(id);
                        lua_pushnumber(L, blend ? -1 : 0);
                        return 1;
                    }
                    if (lua_toboolean(L, 4)) {                          // only asked whether it is ready
                        lua_pushnumber(L, data->m_sequences[index].m_duration);
                        return 1;
                    }
                    duration = data->m_sequences[index].m_duration;
                    model->SetBoneSequence(0xFFFFFFFF, id, 0, 0, 1.0f, 1, 1);
                    M2ModelBone& root = model->m_bones[0];
                    if (blend && root.m_secondarySequence.m_sequenceIndex != 0xFFFF) {
                        root.m_blendEndTime = model->m_scene->m_time + blend;
                        root.m_invBlendDuration = 1.0f / blend;
                    }
                }
            }
            lua_pushnumber(L, duration);
            return 1;
        }
        // CoA: class showcase spell visuals: EA_FX <effect id> <attachment id> copies a character-select effect onto the creator model;
        // EA_FX 0 clears all; EA_KIT <kit id> seats them at hands/head/chest/base/breath/specials (no spell hand socket -> hand attachment) -> its animation.
        if (lua_isstring(L, 1) && !std::strcmp(lua_tostring(L, 1), "EA_KIT")) {
            SpellVisualKitRec* kit = g_spellVisualKitDB.GetRecord(static_cast<int32_t>(static_cast<int64_t>(luaL_checknumber(L, 2))));
            if (!kit) {
                lua_pushnumber(L, -1);
                return 1;
            }
            CM2Model* model = CCharacterCreation::m_character ? CCharacterCreation::m_character->m_data.m_model : nullptr;
            const struct { int32_t effect; uint32_t attach, fallback; } slots[] = {
                {kit->m_headEffect, 20, 11}, {kit->m_chestEffect, 34, 15}, {kit->m_baseEffect, 19, 0}, {kit->m_leftHandEffect, 21, 2},
                {kit->m_rightHandEffect, 22, 1}, {kit->m_breathEffect, 17, 11}, {kit->m_specialEffect[0], 23, 23},
                {kit->m_specialEffect[1], 24, 24}, {kit->m_specialEffect[2], 25, 25}};
            for (auto const& slot : slots) {
                if (slot.effect <= 0 || !model)
                    continue;
                lua_pushstring(L, "EA_FX");
                lua_replace(L, 1);
                lua_settop(L, 1);
                lua_pushnumber(L, slot.effect);
                lua_pushnumber(L, model->HasAttachment(slot.attach) ? slot.attach : slot.fallback);
                Script_CycleCharCustomization(L);
            }
            lua_settop(L, 0);
            lua_pushnumber(L, kit->m_animID);
            return 1;
        }
        // CoA (user 12-01): EA_ARM 1 puts the class's starting weapons in hand for the showcase when equipment is hidden;
        // EA_ARM 0 takes them away again (only what EA_ARM 1 added).
        if (lua_isstring(L, 1) && !std::strcmp(lua_tostring(L, 1), "EA_ARM")) {
            static bool armed = false;
            CCharacterComponent* character = CCharacterCreation::m_character;
            CM2Model* model = character ? character->m_data.m_model : nullptr;
            const bool on = luaL_checknumber(L, 2) != 0;
            if (!model) {
                armed = false;
                return 0;
            }
            if (!on && armed) {
                CCharacterComponent::RemoveHandItem(model, INVSLOT_MAINHAND, SHEATHE_NONE, false);
                CCharacterComponent::RemoveHandItem(model, INVSLOT_OFFHAND, SHEATHE_NONE, false);
                CCharacterComponent::RemoveHandItem(model, INVSLOT_OFFHAND, SHEATHE_NONE, true);
                CCharacterComponent::RemoveHandItem(model, INVSLOT_RANGED, SHEATHE_NONE, false);
                character->m_handItemDisplayID[0] = character->m_handItemDisplayID[1] = character->m_handItemDisplayID[2] = 0;
                armed = false;
            }
            bool holding = false;                   // equipment shown: the outfit weapons are already in hand
            for (CM2Model* attached = model->m_attachList; attached; attached = attached->m_attachNext)
                holding |= attached->m_attachmentId == ATTACH_HANDRIGHT || attached->m_attachmentId == ATTACH_HANDLEFT;
            if (on && !armed && !holding && !RetailRaceNaked(character)) {
                for (int32_t i = 0; i < g_charStartOutfitDB.m_numRecords; i++) {
                    CharStartOutfitRec* outfit = &g_charStartOutfitDB.m_records[i];
                    if (static_cast<uint8_t>(outfit->m_raceID) != character->m_data.m_preferences.m_raceID
                        || static_cast<uint8_t>(outfit->m_classID) != CCharacterCreation::m_selectedClassID
                        || static_cast<uint8_t>(outfit->m_sexID) != character->m_data.m_preferences.m_sexID)
                        continue;
                    for (int32_t j = 0; j < 24; j++) {
                        const int32_t type = outfit->m_inventoryType[j];
                        const bool hunter = CCharacterCreation::m_selectedClassID == 3;
                        const bool melee = type == INVTYPE_WEAPON || type == INVTYPE_2HWEAPON || type == INVTYPE_WEAPONMAINHAND
                            || type == INVTYPE_WEAPONOFFHAND || type == INVTYPE_SHIELD || type == INVTYPE_HOLDABLE;
                        const bool ranged = type == INVTYPE_RANGED || type == INVTYPE_RANGEDRIGHT;
                        if (outfit->m_displayItemID[j] > 0 && (hunter ? ranged : melee)) {
                            character->AddItemByType(static_cast<INVENTORY_TYPES>(type), outfit->m_displayItemID[j]);
                            armed = true;
                        }
                    }
                    break;
                }
            }
            return 0;
        }
        if (lua_isstring(L, 1) && !std::strcmp(lua_tostring(L, 1), "EA_FX")) {
            static std::vector<CM2Model*> effects;
            const int32_t id = static_cast<int32_t>(static_cast<int64_t>(luaL_checknumber(L, 2)));
            if (!id) {
                SE2::StopAllSounds("SCRIPTSOUND", 0.15f);   // CoA (user 12-01): the showcase's PlaySoundFile sounds end with it
                for (CM2Model* effect : effects) {
                    effect->DetachFromParent();
                    effect->Release();
                }
                effects.clear();
                return 0;
            }
            CM2Model* model = CCharacterCreation::m_character ? CCharacterCreation::m_character->m_data.m_model : nullptr;
            const uint32_t attach = static_cast<uint32_t>(luaL_checknumber(L, 3));
            SpellVisualEffectNameRec* rec = g_spellVisualEffectNameDB.GetRecord(id);
            if (!model || !rec || !model->HasAttachment(attach))
                return 0;
            CM2Model* effect = CCharacterCreation::m_charCustomizeFrame->GetScene()->CreateModel(rec->m_fileName, 0);
            if (!effect)
                return 0;
            C44Matrix matrix;
            matrix.Scale(rec->m_scale > 0 ? rec->m_scale : 1.0f);
            effect->m_fFlags |= 0x8000;
            effect->m_worldTransform = matrix;
            effect->AttachToParent(model, attach, nullptr, 0);
            effects.push_back(effect);      // our reference: released by EA_FX 0
            return 0;
        }
        return CoA::Esteria::Cycle(L);
    }

    if (!lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: CycleCharCustomization(index, delta)");
        return 0;
    }

    CHAR_CUSTOMIZATION_TYPE type = static_cast<CHAR_CUSTOMIZATION_TYPE>(static_cast<int32_t>(static_cast<int64_t>(lua_tonumber(L, 1))) - 1);
    int32_t delta = static_cast<int32_t>(static_cast<int64_t>(lua_tonumber(L, 2)));
    CCharacterCreation::CycleCharCustomization(type, delta);
    return 0;
}

// VERIFY: e5380494 auto
// OFFSET: 0x004E0BE0
static int32_t Script_GetCharacterCreateFacing(lua_State* L) {
    // CoA: AscCharacterCreate.cpp:GetCharacterCreateFacing (orig hook 0x4E0BE0) -- replaced: the preview's
    // facing override, else its transform's yaw.
    lua_pushnumber(L, CoA::CharacterCreate::FacingDegrees());
    return 1;
}

// VERIFY: 2d8b49e6 auto
// OFFSET: 0x004E0C10
static int32_t Script_SetCharacterCreateFacing(lua_State* L) {
    // CoA: AscCharacterCreate.cpp:SetCharacterCreateFacing (orig hook 0x4E0C10) -- replaced: a layer-1
    // facing override put straight on the preview models.
    CoA::CharacterCreate::SetFacingDegrees(static_cast<float>(luaL_checknumber(L, 1)));
    return 0;
}

// VERIFY: 8699a7d2 auto
// OFFSET: 0x004E0C60
static int32_t Script_CreateCharacter(lua_State* L) {
    if (lua_isstring(L, 1)) {
        lua_tolstring(L, 1, nullptr);
    }

    CCharacterCreation::CreateCharacter(lua_tolstring(L, 1, nullptr));
    return 0;
}

// VERIFY: 0866ae33 auto
// OFFSET: 0x004E0CA0
static int32_t Script_PaidChange_GetCurrentRaceIndex(lua_State* L) {
    lua_pushnumber(L, CCharacterCreation::GetExistingRaceIndex() + 1);
    return 1;
}

// VERIFY: 6c0afe43 auto
// OFFSET: 0x004E0CD0
static int32_t Script_PaidChange_GetCurrentClassIndex(lua_State* L) {
    lua_pushnumber(L, CCharacterCreation::GetExistingClassIndex() + 1);
    return 1;
}

// VERIFY: c7dacc88 manual
// OFFSET: 0x004E0D00
static int32_t Script_IsRaceClassValid(lua_State* L) {
    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: IsRaceClassValid(raceIndex, classIndex)");
        return 0;
    }

    uint32_t raceIndex = static_cast<uint32_t>(lua_tointeger(L, 1) - 1);
    int32_t classIndex = static_cast<int32_t>(lua_tointeger(L, 2) - 1);
    ChrClassesRec* classRec = classIndex >= 0 && classIndex < g_chrClassesDB.m_numRecords ? &g_chrClassesDB.m_records[classIndex] : nullptr;

    if (!classRec) {
        return 0;
    }

    int32_t classID = classRec->m_id;
    int32_t raceID = raceIndex < CCharacterCreation::m_races.Count() ? CCharacterCreation::m_races.m_data[raceIndex] : 0;

    if (IsRaceClassValid(raceID, classID)) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// VERIFY: e8f619c7 auto
// OFFSET: 0x004E0DD0
static int32_t Script_GetCreateBackgroundModel(lua_State* L) {
    if (SFile::IsTrial()) {
        lua_pushstring(L, "CharacterSelect");
        return 1;
    }

    if (CCharacterCreation::m_selectedClassID == 6) {
        ChrClassesRec* classRec = g_chrClassesDB.GetRecord(6);

        if (classRec) {
            lua_pushstring(L, classRec->m_filename);
            return 1;
        }
    } else {
        uint32_t raceID = CCharacterCreation::m_character->m_data.m_preferences.m_raceID;

        if (raceID == 7) {
            raceID = 3;
        } else if (raceID == 8) {
            raceID = 2;
        }

        ChrRacesRec* raceRec = g_chrRacesDB.GetRecord(raceID);

        if (raceRec) {
            lua_pushstring(L, raceRec->m_clientFileString);
            return 1;
        }
    }

    lua_pushstring(L, "");
    return 1;
}

// VERIFY: 2c992d0a auto
// OFFSET: 0x004E1880
static int32_t Script_GetAvailableRaces(lua_State* L) {
    uint32_t count = CCharacterCreation::m_races.Count();
    // CoA: the extra races push past Lua's default stack; without room the pushes overrun the heap.
    if (count && !lua_checkstack(L, static_cast<int32_t>(3 * count))) {
        luaL_error(L, "GetAvailableRaces: too many races");
    }

    for (uint32_t i = 0; i < count; i++) {
        lua_pushstring(L, CGUnit_C::GetDisplayRaceNameFromRecord(g_chrRacesDB.GetRecord(CCharacterCreation::m_races.m_data[i]), CCharacterCreation::m_character->m_data.m_preferences.m_sexID, nullptr));

        ChrRacesRec* raceRec = g_chrRacesDB.GetRecord(CCharacterCreation::m_races.m_data[i]);
        lua_pushstring(L, raceRec ? raceRec->m_clientFileString : nullptr);

        raceRec = g_chrRacesDB.GetRecord(CCharacterCreation::m_races.m_data[i]);
        bool available = raceRec ? ClientServices::Connection()->m_accountExpansion >= raceRec->m_requiredExpansion : false;
        lua_pushnumber(L, available);
    }

    return 3 * count;
}

// VERIFY: f1ab0bab manual
// OFFSET: 0x004E19A0
static int32_t Script_GetClassesForRace(lua_State* L) {
    uint32_t count = CCharacterCreation::m_classes.Count();
    // CoA: the extra classes push past Lua's default stack; without room the pushes overrun the heap.
    if (count && !lua_checkstack(L, static_cast<int32_t>(3 * count))) {
        luaL_error(L, "GetClassesForRace: too many classes");
    }

    for (uint32_t i = 0; i < count; i++) {
        ChrClassesRec* classRec = i < CCharacterCreation::m_classes.Count() ? CCharacterCreation::m_classes.m_data[i] : nullptr;
        const char* name = CGUnit_C::GetDisplayClassNameFromRecord(classRec, CCharacterCreation::m_character->m_data.m_preferences.m_sexID, nullptr);
        bool available = classRec && ClientServices::Connection()->m_accountExpansion >= classRec->m_requiredExpansion;

        if (name) {
            lua_pushstring(L, name);
            lua_pushstring(L, classRec->m_filename);
            lua_pushnumber(L, available);
        } else {
            lua_pushnil(L);
            lua_pushnil(L);
            lua_pushnil(L);
        }
    }

    return 3 * count;
}

// VERIFY: 21f49f77 auto
// OFFSET: 0x004E1A60
static int32_t Script_SetSelectedSex(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: SetSelectedSex(index)");
        return 0;
    }

    lua_Integer sex = lua_tointeger(L, 1);

    for (uint32_t i = 0; i < 3; i++) {
        if (sex == g_scriptSexIndex[i]) {
            CCharacterCreation::SetSelectedSex(i);
        }
    }

    return 0;
}

// VERIFY: 2a9ba016 manual
// OFFSET: 0x004E1AC0
static int32_t Script_SetSelectedClass(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: SetSelectedClass(index)");
        return 0;
    }

    int32_t index = static_cast<int32_t>(static_cast<int64_t>(lua_tonumber(L, 1))) - 1;
    ChrClassesRec* classRec = index >= 0 && index < g_chrClassesDB.m_numRecords ? &g_chrClassesDB.m_records[index] : nullptr;
    CCharacterCreation::SetSelectedClass(classRec->m_id);
    return 0;
}

// VERIFY: 19e1ce07 auto
// OFFSET: 0x004E1B60
static int32_t Script_RandomizeCharCustomization(lua_State* L) {
    CCharacterCreation::RandomizeCharCustomization();
    return 0;
}

// VERIFY: d87303ff auto
// OFFSET: 0x004E1B70
static int32_t Script_PaidChange_GetName(lua_State* L) {
    CharacterSelectionDisplay* display = CCharacterCreation::m_existingCharacterIndex >= 0 && CCharacterCreation::m_existingCharacterIndex < static_cast<int32_t>(CCharacterSelection::s_characterList.Count()) ? &CCharacterSelection::s_characterList[CCharacterCreation::m_existingCharacterIndex] : nullptr;

    if (display) {
        lua_pushstring(L, display->m_characterInfo.m_name);
        return 1;
    }

    lua_pushstring(L, nullptr);
    return 1;
}

// VERIFY: 2ac1e3c9 auto
// OFFSET: 0x004E2460
static int32_t Script_ResetCharCustomize(lua_State* L) {
    CCharacterCreation::ResetCharCustomizeInfo();
    return 0;
}

// VERIFY: 9ab9fa1a manual
// OFFSET: 0x004E2470
static int32_t Script_SetSelectedRace(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: SetSelectedRace(index)");
        return 0;
    }

    CCharacterCreation::SetSelectedRace(static_cast<uint32_t>(lua_tonumber(L, 1)) - 1);
    return 0;
}

// VERIFY: 63830e9b auto
// OFFSET: 0x004E24E0
static int32_t Script_UpdateCustomizationBackground(lua_State* L) {
    CCharacterCreation::SetSelectedRace(CCharacterCreation::m_raceIndex);
    return 0;
}

// VERIFY: ca2799b8 manual
// OFFSET: 0x004E2500
static int32_t Script_CustomizeExistingCharacter(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: CustomizeExistingCharacter(index)");
        return 0;
    }

    CCharacterCreation::SetToExistingCharacter(static_cast<uint32_t>(lua_tonumber(L, 1)) - 1);
    return 0;
}

// VERIFY: a77b42fd auto
// OFFSET: 0x00608560
static int32_t Script_PaidChange_GetPreviousRaceIndex(lua_State* L) {
    lua_pushnumber(L, 0.0);
    return 1;
}

// STATIC: 0x00AC4228
static FrameScript_Method s_scriptFunctions[] = {
    { "SetCharCustomizeFrame", &Script_SetCharCustomizeFrame },
    { "SetCharCustomizeBackground", &Script_SetCharCustomizeBackground },
    { "ResetCharCustomize", &Script_ResetCharCustomize },
    { "GetNameForRace", &Script_GetNameForRace },
    { "GetFactionForRace", &Script_GetFactionForRace },
    { "GetAvailableRaces", &Script_GetAvailableRaces },
    { "GetAvailableClasses", &Script_GetAvailableClasses },
    { "GetClassesForRace", &Script_GetClassesForRace },
    { "GetHairCustomization", &Script_GetHairCustomization },
    { "GetFacialHairCustomization", &Script_GetFacialHairCustomization },
    { "GetSelectedRace", &Script_GetSelectedRace },
    { "GetSelectedSex", &Script_GetSelectedSex },
    { "GetSelectedClass", &Script_GetSelectedClass },
    { "SetSelectedRace", &Script_SetSelectedRace },
    { "SetSelectedSex", &Script_SetSelectedSex },
    { "SetSelectedClass", &Script_SetSelectedClass },
    { "UpdateCustomizationBackground", &Script_UpdateCustomizationBackground },
    { "UpdateCustomizationScene", &Script_UpdateCustomizationScene },
    { "CycleCharCustomization", &Script_CycleCharCustomization },
    { "RandomizeCharCustomization", &Script_RandomizeCharCustomization },
    { "GetCharacterCreateFacing", &Script_GetCharacterCreateFacing },
    { "SetCharacterCreateFacing", &Script_SetCharacterCreateFacing },
    { "GetRandomName", &Script_GetRandomName },
    { "CreateCharacter", &Script_CreateCharacter },
    { "CustomizeExistingCharacter", &Script_CustomizeExistingCharacter },
    { "PaidChange_GetPreviousRaceIndex", &Script_PaidChange_GetPreviousRaceIndex },
    { "PaidChange_GetCurrentRaceIndex", &Script_PaidChange_GetCurrentRaceIndex },
    { "PaidChange_GetCurrentClassIndex", &Script_PaidChange_GetCurrentClassIndex },
    { "PaidChange_GetName", &Script_PaidChange_GetName },
    { "IsRaceClassValid", &Script_IsRaceClassValid },
    { "IsRaceClassRestricted", &Script_IsRaceClassRestricted },
    BODY_SHAPE_SCRIPT_ENTRIES
    { "GetCreateBackgroundModel", &Script_GetCreateBackgroundModel },
};

// VERIFY: 88b9bf9d auto
// OFFSET: 0x004DFD00
void CharacterCreateRegisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_scriptFunctions) / sizeof(s_scriptFunctions[0]); i++) {
        FrameScript_RegisterFunction(s_scriptFunctions[i].m_name, s_scriptFunctions[i].m_method);
    }
}

// VERIFY: 50e76597 auto
// OFFSET: 0x004DFD30
void CharacterCreateUnregisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_scriptFunctions) / sizeof(s_scriptFunctions[0]); i++) {
        FrameScript_UnregisterFunction(s_scriptFunctions[i].m_name);
    }
}
