#include "Engine/Source/Os/OsMemory.h"
#include "Engine/Source/Base/FrameBudget.h"
#include "RigidLayer.h"
#include "Engine/Source/Gx/GxRigid.h"
#include "Engine/Source/Gx/GxRecording.h"
#include "WoW/Source/WorldClient/TerrainStreamRadius.h"
#include "GroundProbe.h"
#include <chrono>
#include <cstring>
#include <cfloat>
#include "CoA/Source/Modules/Graphics.h"
#include "CWorldSceneRender.h"
#include "WoW/Source/WorldClient/Map.h"
#include "WoW/Source/WorldClient/World.h"
#include "Engine/Source/Gx/Gx.h"
#include "Engine/Source/Gxu/GxuScene.h"
#include "Engine/Source/Gx/CGxDevice/CGxDevice.h"
#include "Engine/Source/Model2/M2Scene.h"
#include "Engine/Source/Model2/WorldDoodads.h"
#include "Engine/Source/ShaderEffect/ShaderEffect.h"
#include "Engine/Source/Tempest/CMath.h"
#include "WoW/Source/LiquidSystem/Liquid.h"
#include "WoW/Source/Object/ObjectClient/Unit_C.h"
#include "WoW/Source/UIUtil/Camera.h"
#include "WoW/Source/UIUtil/Cursor.h"
#include "WoW/Source/Ui/WorldFrame.h"
#include "WoW/Source/WorldClient/CPortalView.h"
#include "WoW/Source/WorldClient/CWorldOcclusion.h"
#include "WoW/Source/WorldClient/DayNight.h"
#include "WoW/Source/WorldClient/DayNight__DNInfo.h"
#include "WoW/Source/WorldClient/DetailDoodad.h"
#include "WoW/Source/WorldClient/MapEntity.h"
#include "WoW/Source/WorldClient/MapObj.h"
#include "WoW/Source/WorldClient/MapObjDef.h"
#include "WoW/Source/WorldClient/MapRenderChunk.h"
#include "WoW/Source/WorldClient/MapWeather.h"
#include "WoW/Source/WorldClient/ShadowQuery.h"
#include "WoW/Source/WorldClient/SortTable.h"
#include "Engine/Source/Gx/CGxMatrixStack.h"
#include "Engine/Source/ShaderEffect/ShadowCache.h"
#include "Engine/Source/Tempest/C44Matrix.h"

// VERIFY: 78b69e1a manual
// OFFSET: 0x007D5610
void CWorldScene::RenderCollisionDebug() {
    if (!CMap::debugVertexArray.Count()) {
        return;
    }

    g_theGxDevicePtr->RsPush();
    GxRsSet(GxRs_PolygonOffset, 1.0f);

    C44Matrix matrix;
    matrix.Translate(C3Vector(-CWorldScene::s_activeWorldView.x, -CWorldScene::s_activeWorldView.y, -CWorldScene::s_activeWorldView.z));
    g_theGxDevicePtr->XformPushAndSet(GxXform_World, matrix);

    GxRsSet(GxRs_BlendingMode, 2);
    GxUpdateAlphaRef(GxRs_AlphaRef);
    GxRsSet(GxRs_Lighting, 0);
    GxRsSet(GxRs_DepthWrite, 0);
    GxRsSet(GxRs_DepthTest, 0);
    GxRsSet(GxRs_Culling, 0);

    CGxVertexPC* vertices = CMap::debugVertexArray.m_data;
    GxPrimVertexPtr(CMap::debugVertexArray.Count(), &vertices->p, sizeof(CGxVertexPC), nullptr, 0, &vertices->c, sizeof(CGxVertexPC), nullptr, 0, nullptr, 0);
    GxPrimIndexPtr(CMap::debugIndexArray.Count(), CMap::debugIndexArray.m_data);

    CGxBatch batch;
    batch.m_count = CMap::debugIndexArray.Count();
    batch.m_maxIndex = CMap::debugVertexArray.Count() - 1;
    batch.m_primType = GxPrim_Triangles;
    batch.m_start = 0;
    batch.m_minIndex = 0;
    g_theGxDevicePtr->Draw(&batch, 1);

    GxXformPop(GxXform_World);
    g_theGxDevicePtr->RsPop();
}

// VERIFY: cd492c82 manual
// OFFSET: 0x0079A870
void CWorldScene::Render(const C3Vector& cameraPos, float time) {
    FrameBudget::Scope stage(FrameBudget::Setup);
    if (!CWorldScene::s_viewerMapObjDef) {
        CWorldScene::ComputeExteriorSortDistances();
    }

    CWorldScene::UpdateViewerLiquid();
    g_theGxDevicePtr->RsPush();
    g_theGxDevicePtr->XformPush(GxXform_World);

    CWorldScene::s_unused_CD8774 = 0;
    GroundDepth::Begin(g_theGxDevicePtr->DeviceApi() == GxApi_Vulkan &&
        !CWorldScene::s_viewerMapObjDef && World::s_farClip >= 3500.f);
    CWorldScene::s_chunksRendered = 0;
    CWorldScene::nDoodadsRendered = 0;
    CWorldScene::s_unused_CD8624 = 0;
    CWorldScene::frustumStack[CWorldScene::frustumIndex].CalcPlanesFromCorners(CWorldScene::s_frustumCorners);
    CWorldScene::s_occlusionFarDepth = World::s_farClip - 33.333332f;
    CWorldScene::s_hasPendingExteriorGroups = CWorldScene::sortTable.m_pendingExteriorGroupList.Head() != nullptr;

    CGCamera* camera = CGWorldFrame::GetActiveCamera();
    CWorldScene::s_fogFovPadding = CWorld::farFog / cosf(camera->FOV() * 0.5f) - CWorld::farFog;

    World::UpdateObjectFadeouts();
    CMapRenderChunk::UpdatePools();
    CMapObj::UpdatePools();
    CDetailDoodad::UpdatePools();
    memset(CWorldScene::s_clipBufferMask, 0, sizeof(CWorldScene::s_clipBufferMask));

    for (uint32_t i = 0; i < sizeof(CWorldScene::s_clipBuffer) / sizeof(CWorldScene::s_clipBuffer[0]); i++) {
        CWorldScene::s_clipBuffer[i] = -1000000.0f;
    }

    stage.Set(FrameBudget::Cull);
    WorldDoodads::placements.clear();
    CWorldOcclusion::ClearVolumes();
    CWorldScene::AddWorldOccluders();

    if (CWorldScene::s_viewerMapObjDef) {
        CWorldScene::s_cullPassStamp++;

        if (CWorldScene::s_viewerMovedMapObjDef) {
            CWorldScene::s_viewerMovedMapObjDef->RenderWithCallback(&CWorldScene::s_viewerMovedMapObjGroups);
            CWorldScene::s_unk_ADF570.m_rect.minX = FLT_MAX;
            CWorldScene::s_unk_ADF570.m_rect.minY = FLT_MAX;
            CWorldScene::s_unk_ADF570.m_verts = nullptr;
            CWorldScene::s_unk_ADF570.m_rect.maxX = -FLT_MAX;
            CWorldScene::s_unk_ADF570.m_vertCount = 0;
            CWorldScene::s_unk_ADF570.m_rect.maxY = -FLT_MAX;
            CWorldScene::frustumPortalView.m_verts = nullptr;
            CWorldScene::frustumPortalView.m_vertCount = 0;
            CWorldScene::s_unk_ADF570.m_maxViewDepth = -1.0f;
            CWorldScene::frustumPortalView.m_rect.minX = FLT_MAX;
            CWorldScene::frustumPortalView.m_rect.minY = FLT_MAX;
            CWorldScene::frustumPortalView.m_rect.maxX = -FLT_MAX;
            CWorldScene::frustumPortalView.m_rect.maxY = -FLT_MAX;
            CWorldScene::frustumPortalView.m_maxViewDepth = -1.0f;
            CWorldScene::s_exteriorPortalViews.SetCount(0);
            CWorldScene::s_portalViews.SetCount(0);
        }

        CWorldScene::s_viewerMapObjDef->RenderWithCallback(&CWorldScene::s_viewerMapObjGroups);

        // CoA: AscGraphics.cpp:FUN_10262e10 (Extensions.dll patch 0x79AA42) -- terrainCulling other than "1" NOPs the jnp:
        // the sort table is always culled through the portal view, never cleared.
        if (CWorldScene::frustumPortalView.m_maxViewDepth < 0.0f && CoA::Graphics::TerrainCulling()) {
            CWorldScene::sortTable.Clear();
        } else {
            CWorldScene::s_occlusionNearDepth = CWorldScene::frustumPortalView.m_maxViewDepth + 33.333332f;
            CWorldScene::CullSortTable(&CWorldScene::frustumPortalView.m_rect);
        }

        CRect fullRect = { 0.0f, 0.0f, 1.0f, 1.0f };
        CWorldScene::CullThroughPortal(&fullRect);
    } else {
        CWorldScene::s_cullPassStamp++;
        CRect fullRect = { 0.0f, 0.0f, 1.0f, 1.0f };
        CWorldScene::s_unk_ADF570.m_rect = fullRect;
        CWorldScene::s_unk_ADF570.m_maxViewDepth = 0.0f;
        CWorldScene::s_unk_ADF570.m_vertCount = 0;
        CWorldScene::frustumPortalView.m_rect = fullRect;
        CWorldScene::frustumPortalView.m_maxViewDepth = 0.0f;
        CWorldScene::s_occlusionNearDepth = -10000.0f;
        CWorldScene::frustumPortalView.m_vertCount = 0;
        CWorldScene::CullSortTable(&CWorldScene::frustumPortalView.m_rect);
    }

    CWorldScene::CullMapObjDefGroup();
    CWorldScene::UpdateSortedModels();
    CWorldScene::sortTable.m_pendingExteriorGroupList.UnlinkAll();
    stage.Set(FrameBudget::Clear);

    DayNight::DNInfo* info = DayNight::GetInfo();
    CImVector clearColor;

    if (!g_theGxDevicePtr->MasterEnable(GxMasterEnable_PolygonFill)) {
        clearColor.b = 0x00;
        clearColor.g = 0x00;
        clearColor.r = 0x00;
        clearColor.a = 0xFF;
    } else if (CWorldScene::s_unk_ADF570.m_maxViewDepth < 0.0f) {
        clearColor = info->m_fogInterior.m_color;
    } else if (s_liquidTypeId || (!info->m_showSky && DayNight::GetFogOverride())) {
        clearColor = info->m_fog.m_color;
    } else {
        clearColor.b = 0x00;
        clearColor.g = 0x00;
        clearColor.r = 0x00;
        clearColor.a = 0x00;
    }

    GxSceneClear(GxBufferBit_Color | GxBufferBit_Depth, clearColor);
    CWorldScene::s_unk_B2EB68.Render();

    // CoA: AscAttachLate.cpp (Extensions.dll patch 0x79ABB3) -- je became jmp: always the active world view.
    if (false && CWorldScene::camTargetEntity) {
        C3Vector position = C3Vector(CWorldScene::camTargetEntity->m_position.x, CWorldScene::camTargetEntity->m_position.y, CWorldScene::camTargetEntity->m_position.z + 2.0f);
        CWorldScene::BuildViewMatrices(position);
    } else {
        CWorldScene::BuildViewMatrices(CWorldScene::s_activeWorldView);
    }

    CM2Scene* scene = World::s_m2Scene;

    if (scene) {
        FrameBudget::Scope part(FrameBudget::Animate);
        scene->m_flags |= 0x1;
        scene->AdvanceTime(static_cast<uint32_t>(CMath::fint_(time * 1000.0f)));
        WorldDoodads::Prepare();
        CoaHeapCheck("before M2 Animate");
        scene->Animate(cameraPos);
        WorldDoodads::placements.clear();
        CoaHeapCheck("after M2 Animate");
        scene->m_flags &= ~0x1;
    }

    CGUnit_C::UpdateMissileTrajectoryTargeting();
    {
        FrameBudget::Scope part(FrameBudget::Shadows);
        CShadowQuery::Update();
    }
    CShaderEffect::UpdateProjMatrix();
    CWorldScene::ApplyFogState();
    stage.Set(FrameBudget::Setup);
    // Reuse the opaque outdoor layer only; a moved camera or live lighting,
    // animation or streaming latency blocks it.
    using Clock = std::chrono::steady_clock;
    static Clock::time_point refreshed;
    static bool valid = false;
    static unsigned age = 0;
    static C44Matrix previousView, previousProjection;
    static C3Vector previousEye;
    static CBoundingBox previousViewport;
    static int32_t previousMap = -1;
    static uint32_t previousChunks = 0;
    static uint64_t previousFlags = 0;
    static bool stable = false;
    const auto& viewStack = g_theGxDevicePtr->m_xforms[GxXform_View];
    const auto& view = viewStack.m_mtx[viewStack.m_level];
    const auto& projection = g_theGxDevicePtr->m_projection;
    const auto& viewport = g_theGxDevicePtr->m_viewport;
    const bool eligible = GxRecording::reuseWorld && g_theGxDevicePtr->DeviceApi() == GxApi_Vulkan &&
        !s_viewerMapObjDef && !s_liquidTypeId && !s_highlightedObjectGuid.m_guid &&
        !(CWorld::enables & (Enable_ShowNormals | Enable_Portals)) &&
        (CWorld::enables & Enable_MapObjs) && (CWorld::enables & Enable_Chunks) &&
        s_chunksRendered >= 1024 && CMap::enableTerrainShaderVertex;
    GroundDepth::View survey{};
    if (GroundDepth::collecting && eligible) {
        const auto transform = view * g_theGxDevicePtr->m_projNative;
        static_assert(sizeof transform == sizeof survey.m);
        std::memcpy(survey.m, &transform, sizeof transform);
        survey.left = viewport.m_x.m_l;
        survey.right = viewport.m_x.m_h;
        survey.top = 1.f - viewport.m_y.m_h;
        survey.bottom = 1.f - viewport.m_y.m_l;
        survey.minZ = viewport.m_z.m_l;
        survey.maxZ = viewport.m_z.m_h;
    }
    const bool same = eligible && stable && previousMap == s_mapId && previousChunks == s_chunksRendered &&
        previousFlags == CWorld::enables &&
        !std::memcmp(&previousEye, &s_activeWorldView, sizeof previousEye) &&
        !std::memcmp(&previousView, &view, sizeof view) &&
        !std::memcmp(&previousProjection, &projection, sizeof projection) &&
        !std::memcmp(&previousViewport, &viewport, sizeof viewport);
    GxRecording::cameraChanged = eligible && stable && previousMap == s_mapId &&
        (std::memcmp(&previousEye, &s_activeWorldView, sizeof previousEye) ||
         std::memcmp(&previousView, &view, sizeof view) ||
         std::memcmp(&previousProjection, &projection, sizeof projection));
    GxRecording::restored = same && valid && age < 5 &&
        Clock::now() - refreshed < std::chrono::milliseconds(150) && GxRecording::WorldLayer(true);
    RigidDepth::Start(GxRecording::restored);
    g_previousWorldRestored = GxRecording::restored;
    stable = eligible;
    if (eligible && !same) {
        previousMap = s_mapId;
        previousFlags = CWorld::enables;
        previousChunks = s_chunksRendered;
        previousEye = s_activeWorldView;
        previousView = view;
        previousProjection = projection;
        previousViewport = viewport;
    }
    if (GxRecording::restored) {
        ++age;
        ++GxRecording::reused;
    } else {
        valid = false;
    }

    {
        FrameBudget::Scope part(FrameBudget::Terrain);
        if (GxRecording::restored) CWorldScene::RenderChunks();
        else GxRecording::terrain.Run(g_theGxDevicePtr->DeviceApi() == GxApi_Vulkan, GxRecording::sceneMode,
            [] { CWorldScene::RenderChunks(); });
    }
    {
        FrameBudget::Scope part(FrameBudget::Buildings);
        if (GxRecording::restored) CWorldScene::RenderMapObjDefGroups();
        else GxRecording::buildings.Run(g_theGxDevicePtr->DeviceApi() == GxApi_Vulkan, GxRecording::mode,
            [] { CWorldScene::RenderMapObjDefGroups(); });
    }
    stage.Set(FrameBudget::Depth);
    if (GroundDepth::collecting && eligible) GroundDepth::Capture(survey,
        {s_activeWorldView.x, s_activeWorldView.y, s_activeWorldView.z});
    GroundDepth::collecting = false;
    if (same && !GxRecording::restored && GxRecording::WorldLayer(false)) {
        valid = true;
        refreshed = Clock::now();
        age = 0;
        ++GxRecording::captures;
    }
    if (valid && GxRigid::enabled && World::s_farClip >= 3500.f)
        RigidDepth::Layer(GxRecording::restored);
    {
        FrameBudget::Scope part(FrameBudget::Horizon);
        CWorldScene::RenderHorizon();
    }
    GxRecording::restored = false;
    stage.Set(FrameBudget::Sky);

    if (CWorldScene::s_unk_ADF570.m_maxViewDepth >= 0.0f) {
        if (CWorldScene::s_exteriorPortalViews.Count()) {
            CWorldScene::CreateInversePortalList();
            CWorldScene::RenderPortalList(&CWorldScene::s_exteriorPortalViews, 1);
        }

        if (CWorldScene::s_portalViews.Count()) {
            CWorldScene::RenderPortalList(&CWorldScene::s_portalViews, 0);
        }

        if (CWorldScene::s_interiorSkybox) {
            DayNight::SetBlendSky(0, CWorldScene::s_interiorSkybox, 0, info->m_interiorFogBlend);
            DayNight::SetBlendSky(1, nullptr, 0, 0.0f);
        }

        if (!s_liquidTypeId) {
            DayNight::RenderSky(&CWorldScene::s_unk_ADF570);
        }
    }

    stage.Set(FrameBudget::Liquids);
    {
        FrameBudget::Scope part(FrameBudget::Units);
        CWorldScene::RenderEntitys();
    }
    {
        Liquid::UpdateProceduralTextures();
        CWorldScene::PrepareLiquidInstances();

        if ((CWorld::enables & 0x1000000) && CWorldScene::s_liquidRenderer) {
            CWorldScene::s_liquidRenderer->Flush(CWorldScene::s_activeWorldView, 0);
        }
    }

    CAaBox weatherBounds;
    weatherBounds.b = C3Vector(0.0f, 0.0f, 0.0f);
    weatherBounds.t = C3Vector(0.0f, 0.0f, 0.0f);

    if (World::s_weather && World::s_weather->GetActiveEffectBounds(&weatherBounds)) {
        weatherBounds.b.x = weatherBounds.b.x + CWorldScene::s_activeWorldView.x;
        weatherBounds.b.y = weatherBounds.b.y + CWorldScene::s_activeWorldView.y;
        weatherBounds.b.z = weatherBounds.b.z + CWorldScene::s_activeWorldView.z;
        weatherBounds.t.x = CWorldScene::s_activeWorldView.x + weatherBounds.t.x;
        weatherBounds.t.y = CWorldScene::s_activeWorldView.y + weatherBounds.t.y;
        weatherBounds.t.z = CWorldScene::s_activeWorldView.z + weatherBounds.t.z;
    }

    GxXformPop(GxXform_World);
    g_theGxDevicePtr->RsPop();
    CursorReleaseItemMips();

    if (CWorld::enables & 0x200000) {
        CWorldScene::RenderCollisionDebug();
        CMap::debugVertexArray.SetCount(0);
        CMap::debugIndexArray.m_count = 0;
    }
}


// VERIFY: 827be241 manual
// OFFSET: 0x007BB670
void CWorldScene::BuildViewMatrices(const C3Vector& position) {
    C44Matrix view;
    CGxMatrixStack& viewStack = g_theGxDevicePtr->m_xforms[GxXform_View];
    view = viewStack.m_mtx[viewStack.m_level];
    C44Matrix projection;
    projection = g_theGxDevicePtr->m_projection;
    C44Matrix viewProjection = view * projection;
    C3Vector normal = TransformDirection(C3Vector(0.0f, 0.0f, 1.0f), view);
    normal.Normalize();
    C3Vector relative = position - CWorldScene::s_activeWorldView;
    C3Vector projected = relative * viewProjection;
    CShadowCache::s_cutoffPlane.x = normal.x;
    CShadowCache::s_cutoffPlane.y = normal.y;
    CShadowCache::s_cutoffPlane.z = normal.z;
    CShadowCache::s_cutoffPlane.w = -(normal.x * projected.x + normal.y * projected.y + normal.z * projected.z);
    CShadowQuery::s_cutoffHeight = position.z + 2.0f;
}
