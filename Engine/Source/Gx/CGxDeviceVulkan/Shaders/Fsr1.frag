// The FSR1 world upscale: EASU (edge-adaptive directional upsampling, 12 taps) followed by an RCAS
// contrast-adaptive sharpen, folded into one fragment shader (the sharpen reads the EASU result at
// the four neighbours). Ported from WoWee's fsr_easu.frag.glsl and fsr_rcas.frag.glsl (MIT).
#version 450

layout(location = 0) in vec2 vTexCoord;
layout(location = 0) out vec4 outColor;

layout(set = 0, binding = 0) uniform sampler2D uInput;

layout(push_constant) uniform Fsr1Params
{
    vec4 inInfo;   // xy = input size, zw = 1 / input size
    vec4 outInfo;  // xy = output size, zw = 1 / output size
    vec4 sharp;    // x = sharpness, y = 0, zw unused
} pc;

vec3 Easu(vec2 uv)
{
    vec2 inTexel = pc.inInfo.zw;
    vec2 ratio   = pc.inInfo.xy * pc.outInfo.zw;  // input pixels per output pixel
    vec2 ip = uv * pc.outInfo.xy * ratio - 0.5;
    vec2 fp = floor(ip);
    vec2 ff = ip - fp;

    vec3 b = textureLod(uInput, (fp + vec2( 0.0, -1.0) + 0.5) * inTexel, 0.0).rgb;
    vec3 c = textureLod(uInput, (fp + vec2( 1.0, -1.0) + 0.5) * inTexel, 0.0).rgb;
    vec3 e = textureLod(uInput, (fp + vec2(-1.0,  0.0) + 0.5) * inTexel, 0.0).rgb;
    vec3 f = textureLod(uInput, (fp + vec2( 0.0,  0.0) + 0.5) * inTexel, 0.0).rgb;
    vec3 g = textureLod(uInput, (fp + vec2( 1.0,  0.0) + 0.5) * inTexel, 0.0).rgb;
    vec3 h = textureLod(uInput, (fp + vec2( 2.0,  0.0) + 0.5) * inTexel, 0.0).rgb;
    vec3 i = textureLod(uInput, (fp + vec2(-1.0,  1.0) + 0.5) * inTexel, 0.0).rgb;
    vec3 j = textureLod(uInput, (fp + vec2( 0.0,  1.0) + 0.5) * inTexel, 0.0).rgb;
    vec3 k = textureLod(uInput, (fp + vec2( 1.0,  1.0) + 0.5) * inTexel, 0.0).rgb;
    vec3 l = textureLod(uInput, (fp + vec2( 2.0,  1.0) + 0.5) * inTexel, 0.0).rgb;
    vec3 n = textureLod(uInput, (fp + vec2( 0.0,  2.0) + 0.5) * inTexel, 0.0).rgb;
    vec3 o = textureLod(uInput, (fp + vec2( 1.0,  2.0) + 0.5) * inTexel, 0.0).rgb;

    float bL = b.g, cL = c.g, eL = e.g, fL = f.g;
    float gL = g.g, hL = h.g, iL = i.g, jL = j.g;
    float kL = k.g, lL = l.g, nL = n.g, oL = o.g;

    float lenH = abs(eL - fL) + abs(fL - gL) + abs(iL - jL) + abs(jL - kL);
    float lenV = abs(bL - fL) + abs(fL - jL) + abs(cL - gL) + abs(gL - kL);

    float w1 = (1.0 - ff.x) * (1.0 - ff.y);
    float w2 = ff.x * (1.0 - ff.y);
    float w3 = (1.0 - ff.x) * ff.y;
    float w4 = ff.x * ff.y;

    float sharpness = pc.sharp.x;
    float edgeStr = max(abs(lenH - lenV) / (lenH + lenV + 1e-7), 0.0);
    float sharp = mix(0.0, sharpness, edgeStr);

    float maxW = max(max(w1, w2), max(w3, w4));
    w1 = mix(w1, float(w1 == maxW), sharp * 0.25);
    w2 = mix(w2, float(w2 == maxW), sharp * 0.25);
    w3 = mix(w3, float(w3 == maxW), sharp * 0.25);
    w4 = mix(w4, float(w4 == maxW), sharp * 0.25);

    float wSum = w1 + w2 + w3 + w4;
    w1 /= wSum; w2 /= wSum; w3 /= wSum; w4 /= wSum;

    vec3 color = f * w1 + g * w2 + j * w3 + k * w4;

    float aa = 0.125 * edgeStr;
    color = mix(color, (b + c + e + h + i + l + n + o) / 8.0, aa * 0.15);
    return color;
}

void main()
{
    vec2 t = pc.outInfo.zw;
    vec3 c = Easu(vTexCoord);
    vec3 n = Easu(vTexCoord - vec2(0.0, t.y));
    vec3 s = Easu(vTexCoord + vec2(0.0, t.y));
    vec3 w = Easu(vTexCoord - vec2(t.x, 0.0));
    vec3 e = Easu(vTexCoord + vec2(t.x, 0.0));

    float minL = min(min(n.g, s.g), min(w.g, e.g));
    float maxL = max(max(n.g, s.g), max(w.g, e.g));
    float contrast = max(n.g, max(s.g, max(w.g, e.g))) - minL;
    float w0 = pc.sharp.x * (1.0 - smoothstep(0.0, 0.3, contrast));
    vec3 avg = (n + s + w + e) * 0.25;
    vec3 sharpened = c + w0 * (c - avg);

    outColor = vec4(clamp(sharpened, 0.0, 1.0), 1.0);
}
