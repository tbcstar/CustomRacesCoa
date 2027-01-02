// FSR 3.1 motion vectors: the previous-frame screen position of the world point under each
// low-resolution depth pixel, from one matrix (prevViewProj * inverse(curViewProj)) and the depth.
#version 450

layout(location = 0) in vec2 vTexCoord;
layout(location = 0) out vec4 outMotion;

layout(set = 0, binding = 0) uniform sampler2D uDepth;

layout(push_constant) uniform MotionParams
{
    mat4 curToPrev;   // previous view-projection * inverse(current view-projection), [0,1] depth, no jitter
    vec4 info;        // xy = render size in pixels (motion is written in pixels)
} pc;

void main()
{
    float depth = textureLod(uDepth, vTexCoord, 0.0).r;
    vec4 cur = vec4(vTexCoord * 2.0 - 1.0, depth, 1.0);
    vec4 prev = pc.curToPrev * cur;
    vec2 prevUv = prev.xy / prev.w * 0.5 + 0.5;
    outMotion = vec4((vTexCoord - prevUv) * pc.info.xy, 0.0, 0.0);
}
