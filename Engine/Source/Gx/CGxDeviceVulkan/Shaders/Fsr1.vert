// The FSR1 upscale pass's vertex stage: the same full-screen triangle as the present pass, from
// gl_VertexIndex alone, with the source texture coordinate at each corner.
#version 450

layout(location = 0) out vec2 vTexCoord;

void main()
{
    vTexCoord   = vec2((gl_VertexIndex << 1) & 2, gl_VertexIndex & 2);
    gl_Position = vec4(vTexCoord * 2.0 - 1.0, 0.0, 1.0);
}
