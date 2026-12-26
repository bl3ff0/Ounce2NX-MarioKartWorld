#version 450 core
#extension GL_EXT_texture_shadow_lod : enable
layout (binding = 0, std140) uniform _support_buffer
{
    uint alpha_test;
    uint is_bgra[8];
    precise vec4 viewport_inverse;
    precise vec4 viewport_size;
    int frag_scale_count;
    precise float render_scale[73];
    ivec4 tfe_offset;
    int tfe_vertex_count;
} support_buffer;
layout (binding = 1, std140) uniform _fp_c4 { precise vec4 data[4096]; } fp_c4;
layout (binding = 2, std140) uniform _fp_c3 { precise vec4 data[4096]; } fp_c3;
layout (binding = 0) uniform samplerCubeArray fp_t_tcb_8;
layout (location = 0) in vec4 in_attr0;
layout (location = 1) in vec4 in_attr1;
layout (location = 2) in vec4 in_attr2;
layout (location = 3) in vec4 in_attr3;
layout (location = 4) in vec4 in_attr4;
layout (location = 5) in vec4 in_attr5;
layout (location = 0) out vec4 out_attr0;
layout (location = 1) out vec4 out_attr1;
layout (location = 2) out vec4 out_attr2;
layout (location = 3) out vec4 out_attr3;
layout (location = 4) out vec4 out_attr4;
layout (location = 5) out vec4 out_attr5;
layout (location = 6) out vec4 out_attr6;
layout (location = 7) out vec4 out_attr7;
float layer;
vec3 leggi(vec3 d, float l)
{
    return textureLod(fp_t_tcb_8, vec4(d, layer), l).xyz;
}
vec3 faccia(vec3 a, float k)
{
    vec3 n = normalize(a);
    vec3 t = abs(n.z) < 0.999 ? normalize(vec3(-n.y, n.x, 0.0)) : normalize(vec3(0.0, -n.z, n.y));
    vec3 b = cross(n, t);
    vec3 s = vec3(0.0);
    s += leggi(t * fp_c4.data[2].x + b * fp_c4.data[2].y + n * fp_c4.data[2].z, fp_c4.data[34].x + 1.000) * fp_c4.data[34].y;
    s += leggi(t * fp_c4.data[8].x + b * fp_c4.data[8].y + n * fp_c4.data[8].z, fp_c4.data[40].x + 1.000) * fp_c4.data[40].y;
    s += leggi(t * fp_c4.data[11].x + b * fp_c4.data[11].y + n * fp_c4.data[11].z, fp_c4.data[43].x + 1.000) * fp_c4.data[43].y;
    s += leggi(t * fp_c4.data[13].x + b * fp_c4.data[13].y + n * fp_c4.data[13].z, fp_c4.data[45].x + 1.000) * fp_c4.data[45].y;
    s += leggi(t * fp_c4.data[20].x + b * fp_c4.data[20].y + n * fp_c4.data[20].z, fp_c4.data[52].x + 1.000) * fp_c4.data[52].y;
    s += leggi(t * fp_c4.data[23].x + b * fp_c4.data[23].y + n * fp_c4.data[23].z, fp_c4.data[55].x + 1.000) * fp_c4.data[55].y;
    s += leggi(t * fp_c4.data[25].x + b * fp_c4.data[25].y + n * fp_c4.data[25].z, fp_c4.data[57].x + 1.000) * fp_c4.data[57].y;
    s += leggi(t * fp_c4.data[30].x + b * fp_c4.data[30].y + n * fp_c4.data[30].z, fp_c4.data[62].x + 1.000) * fp_c4.data[62].y;
    return s * k;
}
void main()
{
    layer = float(clamp(uint(max(roundEven(fp_c3.data[0].x), 0.0)), 0u, 0xFFFFu));
    float k = 1.0 / max(fp_c4.data[34].y + fp_c4.data[40].y + fp_c4.data[43].y + fp_c4.data[45].y + fp_c4.data[52].y + fp_c4.data[55].y + fp_c4.data[57].y + fp_c4.data[62].y, 1e-6);
    out_attr0 = vec4(faccia(in_attr0.xyz, k), 1.0);
    out_attr1 = vec4(faccia(in_attr1.xyz, k), 1.0);
    out_attr2 = vec4(faccia(in_attr2.xyz, k), 1.0);
    out_attr3 = vec4(faccia(in_attr3.xyz, k), 1.0);
    out_attr4 = vec4(faccia(in_attr4.xyz, k), 1.0);
    out_attr5 = vec4(faccia(in_attr5.xyz, k), 1.0);
    out_attr6 = vec4(0.0);
    out_attr7 = vec4(0.0);
}
