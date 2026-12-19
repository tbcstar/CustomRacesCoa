// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef WOW_SOURCE_WORLDCLIENT_HD_HDFOG_H
#define WOW_SOURCE_WORLDCLIENT_HD_HDFOG_H

// Azeroth Remastered's volumetric fog (hdFog) over GxEffects: Forever's three layers, picked by zone light and
// time of day, marched in 32 steps. Visuals 2 only; hdFogDebug views 1..5 show diagnostics when there is no data.
namespace HD::Fog {

void RegisterCVars();
// After the world, its liquids and weather, before the spells and particles.
void World();
// The debug view is on: AR visuals, hdFog and hdFogDebug != 0. Bloom and Grade leave it untouched.
bool DebugView();
// With hdDepthProbe on, logs the sky rectangle's raw depth at this stage and returns true.
bool DepthProbe(const char* tag);

}  // namespace HD::Fog

#endif
