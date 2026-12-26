#version 450 core
// The scene's enlargement to the window (832x464 to 1280x720). The game reads
// it with a bilinear filter, in linear light, and maps the tones after: a
// bright pixel beside a dark one turns the edge between them into steps. Here
// the twelve texels around the position are mapped first and blended along the
// edge: EASU, AMD FidelityFX FSR 1 (MIT, src/runtime/shaders/LICENSE-FSR1.txt).
layout (binding = 1, std140) uniform _fp_c3 { precise vec4 data[4096]; } fp_c3;
layout (binding = 0) uniform sampler2D fp_t_tcb_8;
layout (location = 0) in vec4 in_attr0;
layout (location = 0) out vec4 out_attr0;

vec3 toni(vec3 c)
{
    float l = dot(c, vec3(0.2126, 0.7152, 0.0722));
    float e = fp_c3.data[0].x;
    if (fp_c3.data[0].w != 0.0) {
        e += clamp(fp_c3.data[0].z / max(l, 1.0e-6), 0.0, 1.0) * fp_c3.data[0].y;
    }
    c *= e;
    vec3 s = 1.0 - exp2(fp_c3.data[1].y * c + fp_c3.data[1].z);
    return sqrt(max(mix(s, c, lessThan(c, vec3(fp_c3.data[1].x))), 0.0));
}
float luce(vec3 c) { return c.g + 0.5 * (c.r + c.b); }

void bordo(inout vec2 dir, inout float len, float w, float a, float b, float c, float d, float e)
{
    float dc = d - c, cb = c - b;
    float lx = max(abs(dc), abs(cb));
    float dx = d - b;
    dir.x += dx * w;
    lx = clamp(abs(dx) / max(lx, 1.0e-5), 0.0, 1.0);
    len += lx * lx * w;
    float ec = e - c, ca = c - a;
    float ly = max(abs(ec), abs(ca));
    float dy = e - a;
    dir.y += dy * w;
    ly = clamp(abs(dy) / max(ly, 1.0e-5), 0.0, 1.0);
    len += ly * ly * w;
}
void tocco(inout vec3 acc, inout float accw, vec2 v, float lob, float clp, vec3 c)
{
    float d2 = min(dot(v, v), clp);
    float wb = (0.25 * d2 - 1.25) * d2 + 1.0;
    float wa = lob * d2 - 1.0;
    float w = wb * (wa * wa);
    acc += c * w;
    accw += w;
}
void main()
{
    ivec2 n = textureSize(fp_t_tcb_8, 0);
    vec2 pp = in_attr0.xy * vec2(n) - 0.5;
    vec2 fp = floor(pp);
    pp -= fp;
    ivec2 p = ivec2(fp), m = n - 1;
    int x0 = clamp(p.x - 1, 0, m.x), x1 = clamp(p.x, 0, m.x), x2 = clamp(p.x + 1, 0, m.x), x3 = clamp(p.x + 2, 0, m.x);
    int y0 = clamp(p.y - 1, 0, m.y), y1 = clamp(p.y, 0, m.y), y2 = clamp(p.y + 1, 0, m.y), y3 = clamp(p.y + 2, 0, m.y);
#define T(x, y) toni(texelFetch(fp_t_tcb_8, ivec2(x, y), 0).xyz)
    vec3 b = T(x1, y0), c = T(x2, y0);
    vec3 e = T(x0, y1), f = T(x1, y1), g = T(x2, y1), h = T(x3, y1);
    vec3 i = T(x0, y2), j = T(x1, y2), k = T(x2, y2), l = T(x3, y2);
    vec3 o = T(x1, y3), q = T(x2, y3);
    float bl = luce(b), cl = luce(c), el = luce(e), fl = luce(f), gl = luce(g), hl = luce(h);
    float il = luce(i), jl = luce(j), kl = luce(k), ll = luce(l), ol = luce(o), ql = luce(q);
    vec2 dir = vec2(0.0);
    float len = 0.0;
    bordo(dir, len, (1.0 - pp.x) * (1.0 - pp.y), bl, el, fl, gl, jl);
    bordo(dir, len, pp.x * (1.0 - pp.y), cl, fl, gl, hl, kl);
    bordo(dir, len, (1.0 - pp.x) * pp.y, fl, il, jl, kl, ol);
    bordo(dir, len, pp.x * pp.y, gl, jl, kl, ll, ql);
    float dirr = dot(dir, dir);
    bool zro = dirr < 1.0 / 32768.0;
    dirr = zro ? 1.0 : inversesqrt(dirr);
    dir.x = zro ? 1.0 : dir.x;
    dir *= dirr;
    len *= 0.5;
    len *= len;
    float stretch = dot(dir, dir) / max(abs(dir.x), abs(dir.y));
    vec2 len2 = vec2(1.0 + (stretch - 1.0) * len, 1.0 - 0.5 * len);
    float lob = 0.5 + ((1.0 / 4.0 - 0.04) - 0.5) * len;
    float clp = 1.0 / lob;
    vec2 ax = dir * len2.x, ay = vec2(-dir.y, dir.x) * len2.y;
    vec2 sx = vec2(ax.x, ay.x), sy = vec2(ax.y, ay.y);
    vec2 v0 = -vec2(dot(pp, ax), dot(pp, ay));
    vec2 vu = v0 - sy, vd = v0 + sy, vd2 = vd + sy;
    vec3 acc = vec3(0.0);
    float accw = 0.0;
    tocco(acc, accw, v0, lob, clp, f);
    tocco(acc, accw, v0 + sx, lob, clp, g);
    tocco(acc, accw, vd, lob, clp, j);
    tocco(acc, accw, vd + sx, lob, clp, k);
    tocco(acc, accw, vu, lob, clp, b);
    tocco(acc, accw, vu + sx, lob, clp, c);
    tocco(acc, accw, v0 - sx, lob, clp, e);
    tocco(acc, accw, v0 + 2.0 * sx, lob, clp, h);
    tocco(acc, accw, vd - sx, lob, clp, i);
    tocco(acc, accw, vd + 2.0 * sx, lob, clp, l);
    tocco(acc, accw, vd2, lob, clp, o);
    tocco(acc, accw, vd2 + sx, lob, clp, q);
    vec3 r = acc / max(accw, 1.0 / 65536.0);
    vec3 mn = min(min(f, g), min(j, k)), mx = max(max(f, g), max(j, k));
    vec3 media = mix(mix(f, g, pp.x), mix(j, k, pp.x), pp.y);
    media = 0.5 * media + 0.0625 * (b + c + e + h + i + l + o + q);
    r += (r - media) * 0.350;
    r = clamp(r, mn, mx);
    out_attr0 = vec4(r * r * fp_c3.data[5].w, texture(fp_t_tcb_8, in_attr0.xy).w);
}
