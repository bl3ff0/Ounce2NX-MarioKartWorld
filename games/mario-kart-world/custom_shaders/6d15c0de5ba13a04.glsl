#version 450 core
#extension GL_ARB_gpu_shader_int64 : enable
#extension GL_ARB_shader_ballot : enable
#extension GL_ARB_shader_group_vote : enable
#extension GL_EXT_shader_image_load_formatted : enable
#extension GL_EXT_texture_shadow_lod : enable
#extension GL_ARB_compute_shader : enable
#extension GL_NV_viewport_array2 : enable
#pragma optionNV(fastmath off)

const int undef = 0;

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

layout (binding = 1, std140) uniform _cp_c1
{
    precise vec4 data[4096];
} cp_c1;

layout (binding = 2, std140) uniform _cp_c0
{
    precise vec4 data[4096];
} cp_c0;

layout (binding = 3, std140) uniform _cp_c3
{
    precise vec4 data[4096];
} cp_c3;

layout (binding = 4, std140) uniform _cp_c5
{
    precise vec4 data[4096];
} cp_c5;

layout (binding = 5, std140) uniform _cp_c4
{
    precise vec4 data[4096];
} cp_c4;

layout (binding = 0, std430) buffer _cp_s0
{
    uint data[];
} cp_s0;

layout (binding = 1, std430) buffer _cp_s1
{
    uint data[];
} cp_s1;

layout (binding = 2, std430) buffer _cp_s2
{
    uint data[];
} cp_s2;

layout (binding = 3, std430) buffer _cp_s3
{
    uint data[];
} cp_s3;

layout (binding = 0) uniform sampler2D cp_t_tcb_E;
layout (binding = 1) uniform sampler2D cp_t_tcb_10;
layout (binding = 2) uniform sampler2D cp_t_tcb_C;
layout (binding = 3) uniform sampler2D cp_t_tcb_A;
layout (binding = 4) uniform sampler2D cp_t_tcb_8;
layout (local_size_x = 8, local_size_y = 8, local_size_z = 1) in;

uint Helper_MultiplyHighU32(uint x, uint y)
{
    uint msb;
    uint lsb;
    umulExtended(x, y, msb, lsb);
    return msb;
}

// Far grass tufts (0823b08c2027a38d), also near the camera.
// The game draws the grass near the camera with mesh shaders, which this GPU
// does not have, and lets these tufts start 10 to 25 m away. Here they start at
// the camera, and more of them are placed there: up to NEAR a square metre,
// fewer with the distance, none of the added ones past REACH.
const float NEAR = 7.0;
const float REACH = 48.0;
const int MOST = 48; // added for one place, at most

uint word(uint at) { return cp_s1.data[at >> 2]; }
uint mixbits(uint v) { v ^= v >> 16; v *= 0x7feb352du; v ^= v >> 15; v *= 0x846ca68bu; return v ^ (v >> 16); }
float unit(uint v) { return uintBitsToFloat((v >> 9) + 0x3F800000u) - 1.0; }
vec2 place(vec2 p) { return p * 6.2500003E-05 + 0.5; }
float ground(vec2 uv) { return textureLod(cp_t_tcb_8, uv, textureLod(cp_t_tcb_A, uv, 0.0).x).x; }

void tuft(vec2 p, uint r0, uint r1, uint r2, float keep, bool added)
{
    vec2 uv = place(p);
    vec4 kinds = textureGather(cp_t_tcb_10, uv, 0);
    float cover = textureLod(cp_t_tcb_C, uv, textureLod(cp_t_tcb_E, uv, 0.0).x).x;
    uint kind = floatBitsToUint(kinds[r0 & 3u]);
    float u = unit(r1);
    if (kind == 0u || u > cover) {
        return;
    }
    float h = ground(uv);
    float dx = (ground(uv + vec2(6.25E-05, 0.0)) - h) * 1024.0;
    float dz = (ground(uv + vec2(0.0, 6.25E-05)) - h) * 1024.0;
    float inv = inversesqrt(dx * dx + dz * dz + 0.0687194914);
    float up = inv * 0.262144029;
    if (up < 0.5) {
        return;
    }
    vec3 at = vec3(p.x, h * 2000.0, p.y);
    vec4 one = vec4(at, 1.0);
    if (dot(cp_c3.data[0], one) >= 1.0 || dot(cp_c3.data[1], one) >= 1.0 ||
        dot(cp_c3.data[2], one) >= 1.0 || dot(cp_c3.data[3], one) >= 1.0) {
        return;
    }
    float dist = distance(at, cp_c3.data[4].xyz);
    float far = uintBitsToFloat(word(gl_WorkGroupID.z * 24u + 16u)) * (1.0 - unit(r2) * 0.2);
    float size = 1.0 - clamp((dist - far * 0.9) / (far * 0.1), 0.0, 1.0);
    if (added) {
        // Shorter towards the end of their reach, so none pops up.
        float left = clamp(1.0 - dist / REACH, 0.0, 1.0);
        if (unit(mixbits(r2)) * keep > NEAR * left * left) {
            return;
        }
        size *= clamp(left * 4.0, 0.0, 1.0);
    }
    if (size < 0.01) {
        return;
    }
    uint most = floatBitsToUint(cp_c4.data[0].y);
    uint count = floatBitsToUint(cp_c1.data[0].x) >> 2;
    uint n = atomicAdd(cp_s0.data[count], 1u);
    if (n >= most) {
        atomicMin(cp_s0.data[count], most);
        return;
    }
    uint type = min(kind, floatBitsToUint(cp_c4.data[0].x)) - 1u;
    uint from = (type * 48u + 16u) >> 2;
    vec4 box = vec4(uintBitsToFloat(cp_s2.data[from]), uintBitsToFloat(cp_s2.data[from + 1u]),
                    uintBitsToFloat(cp_s2.data[from + 2u]), uintBitsToFloat(cp_s2.data[from + 3u]));
    float grow = 1.0 + clamp((dist - cp_c5.data[0].y) / (cp_c5.data[1].x - cp_c5.data[0].y), 0.0, 1.0) *
                           (cp_c5.data[1].y - 1.0);
    uint to = n << 4;
    cp_s3.data[to] = floatBitsToUint(at.x);
    cp_s3.data[to + 1u] = floatBitsToUint(at.y);
    cp_s3.data[to + 2u] = floatBitsToUint(at.z);
    cp_s3.data[to + 3u] = floatBitsToUint(added ? unit(mixbits(r1)) : u);
    cp_s3.data[to + 4u] = floatBitsToUint(-dx * inv);
    cp_s3.data[to + 5u] = floatBitsToUint(up);
    cp_s3.data[to + 6u] = floatBitsToUint(-dz * inv);
    cp_s3.data[to + 7u] = floatBitsToUint(size);
    cp_s3.data[to + 8u] = floatBitsToUint((box.x + box.z) * 0.5);
    cp_s3.data[to + 9u] = floatBitsToUint((box.y + box.w) * 0.5);
    cp_s3.data[to + 10u] = floatBitsToUint(box.z - box.x);
    cp_s3.data[to + 11u] = floatBitsToUint(box.w - box.y);
    cp_s3.data[to + 12u] = floatBitsToUint(float(type));
    cp_s3.data[to + 13u] = floatBitsToUint(grow);
}

void main()
{
    if (gl_GlobalInvocationID == uvec3(0u)) {
        cp_s0.data[1] = 0u;
    }
    barrier();
    uint cell = gl_WorkGroupID.z * 24u;
    float per = 1.0 / float(gl_NumWorkGroups.y * 8u);
    vec2 step = vec2(uintBitsToFloat(word(cell + 8u)), uintBitsToFloat(word(cell + 12u))) * per;
    vec2 mid = (vec2(gl_GlobalInvocationID.xy) + 0.5) * step +
               vec2(uintBitsToFloat(word(cell)), uintBitsToFloat(word(cell + 4u)));
    // The place comes from the ground's own position, so a tuft stays where it
    // is while the camera moves.
    uint seed = mixbits(floatBitsToUint(mid.x) * 0x19660Du + mixbits(floatBitsToUint(mid.y) + 0x3C6EF35Fu));
    uint a = mixbits(seed + 1u), b = mixbits(seed + 2u);
    tuft(mid + step * (vec2(unit(a), unit(b)) - 0.5), a, mixbits(seed + 3u), mixbits(seed + 4u), 0.0, false);
    vec3 eye = cp_c3.data[4].xyz;
    float side = max(step.x, step.y);
    float close = max(distance(vec3(mid.x, ground(place(mid)) * 2000.0, mid.y), eye) - side, 0.0);
    float left = clamp(1.0 - close / REACH, 0.0, 1.0);
    int n = min(int(ceil(NEAR * left * left * step.x * step.y)), MOST);
    float keep = float(n) / max(step.x * step.y, 0.0001);
    for (int i = 0; i < n; i++) {
        uint s = mixbits(seed + 16u + uint(i) * 5u);
        uint c = mixbits(s + 1u), d = mixbits(s + 2u);
        tuft(mid + step * (vec2(unit(c), unit(d)) - 0.5), c, mixbits(s + 3u), mixbits(s + 4u), keep, true);
    }
}
