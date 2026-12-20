// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef WOW_SOURCE_WORLDCLIENT_HD_HDSKY_H
#define WOW_SOURCE_WORLDCLIENT_HD_HDSKY_H

#include <cstddef>
#include <cstdint>

// HdSky: Forever dnsky/dnclouds on the 3.3.5 domes (sky glow+dither, cloud sun scatter); hdSky 1=Forever, 2=3.3.5 look, 3=test view, 0=Blizzard.
// Only visuals 2; Vulkan needs install_hd_shaders.py. Other hdSky* cvars are registered in HdSky.cpp.
namespace HD {

enum SkyPass {
    SkyPass_Dome = 0,    // DNSky::Render (vertices: position, colour)
    SkyPass_Clouds = 1,  // DNClouds::Render (vertices: position, colour, texture coordinate)
};

void RegisterSkyCVars();
// After the render states, before the draw: binds our shaders and constants and returns true, or returns false and
// touches nothing (the fixed-function draw then happens as before). The caller's RsPop unbinds the shaders.
bool SkyBeginDraw(int32_t pass);
// After the draw when SkyBeginDraw returned true: gives the client its shader constants back.
void SkyEndDraw();
// One line, read only: hdSky=<mode> state=<idle|compiling|ready|failed> ps=<16 hex FNV-1a64 of the SkyPS module>
// info=<compile thread text>. Returns the characters written (0 when out is null or size is 0).
size_t SkyDiagText(char* out, size_t size);

}  // namespace HD

#endif
