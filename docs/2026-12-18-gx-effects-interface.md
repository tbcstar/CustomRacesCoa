# GxEffects pass interface (2026-12-18)

**Why this page.** `Engine/Source/Gx/GxEffects.h` documents a shader-level contract (bindings, `uv`, `gl_FragCoord`,
point lists, compute storage slots) that runs past the 1-2 line inline-comment budget in `CLAUDE.md`. The text below
was the header's own comment block until 2026-12-18; it moved here unchanged so the header can keep a short pointer.
Implementation: `Engine/Source/Gx/CGxDeviceVulkan/Vulkan/Effects.cpp`. Port history: [graphics/LUMENVEIL_PORT.md](graphics/LUMENVEIL_PORT.md).

**What it is.** Not in the original 3.3.5a binary. Full-screen post passes over the world for effects the engine's own
Gx pipeline cannot express (float targets, many samplers, a constant file, the world's depth as a texture):
Lumenveil's fog, lights and water. A backend that has them returns a device from `GxEffects::Get()`; the others
return null and the effects stay off. Vulkan is the only one so far.

**When it draws.** The passes run between the world's draws, on the render thread, while the world's own target is
bound: a pass with no target draws onto that target, `CopyColor` and `CopyDepth` copy it.

**Fragment program.** A SPIR-V fragment module drawn over a full-screen triangle, with this interface:

```
layout(location = 0) in vec2 uv;                          // 0,0 the top left of the viewport, 1,1 the bottom right
layout(set = 0, binding = 0..15) uniform sampler2D tN;    // or sampler3D: the pass's textures by slot
layout(set = 0, binding = 16) uniform Constants { vec4 c[kMaxConstantRows]; };
layout(location = 0) out vec4 colour;
```

`gl_FragCoord` is in target pixels, its centre at +0.5 (D3D9's `VPOS` is at the integer; subtract 0.5).

**Points.** A pass may instead draw points: a vertex program run `points` times (its index in `gl_VertexIndex`, no
vertex buffer) that writes `gl_Position` and `gl_PointSize`, with the same textures and constants as the fragment
program.

**Compute.** A SPIR-V compute module run over `groups` work groups, with the same textures and constants plus:

```
layout(set = 0, binding = 17..24, rgba16f) uniform image2D iN;   // the compute's storage textures by slot
layout(push_constant) uniform Push { ... };                      // up to kMaxPushBytes
```

Each storage texture is read and written in place (`imageLoad` / `imageStore`); the compute must not use an empty
image slot. Every write of an earlier pass or compute is visible to it, and its writes to the passes after it.
