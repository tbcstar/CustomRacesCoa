// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef WOW_SOURCE_WORLDCLIENT_HD_HDTERRAIN_H
#define WOW_SOURCE_WORLDCLIENT_HD_HDTERRAIN_H

#include <cstdint>

class CAaSphere;
class C3Vector;
class CGxShader;
class CM2Scene;

// Not in the original binary: 3.3.5 terrain shaders rewritten in HLSL with Forever's sky/horizon/ground ambient (visuals 2).
// CVars: hdTerrainLight (1 Forever, 2 3.3.5, 3 sun, 0 stock), hdLightAmbient, hdTerrainHemi, hdTerrainInfo.
namespace HD {

enum TerrainShaderKind {
    TerrainVertex = 0,  // CMap::vertexShader_Terrain[128]
    TerrainPixel1 = 1,  // CMap::pixelShader_Terrain1[32] (no dynamic shadow)
    TerrainPixel3 = 2,  // CMap::pixelShader_Terrain3[96] (Terrain3 or Terrain3_pcf, read from the shader's name)
};

void RegisterTerrainCVars();
// Starts compiling our terrain shaders on a background thread (once; from CMap::Initialize).
void TerrainShadersStart();
// Where the client picks a terrain shader: gives it our code or Blizzard's, to match hdTerrainLight and visuals.
void TerrainShader(CGxShader* shader, int32_t kind, int32_t permutation);
// Vertex c49..c53 and pixel c16.. for our shaders after the client's per-chunk terrain constants; `camera` is
// s_activeWorldView. clientSky (the chunk's c25 sun ambient) is the sky colour when Forever has no sky band.
void TerrainVertexConstants(const CAaSphere* sphere, CM2Scene* scene, const C3Vector* camera, const C3Vector* clientSky);
// Forever's horizon / sky and ground / sky ambient ratios (per channel) where the camera is (redone at most every 50 ms).
void TerrainHemisphere(float* horizon, float* ground);
// hdLightAmbient: ambient strength in Forever lighting (1 = Forever's).
float LightAmbientStrength();

}  // namespace HD

#endif
