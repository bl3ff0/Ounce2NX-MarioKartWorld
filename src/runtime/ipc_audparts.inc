/* o2n-local: a large audio memory pool attached in parts, as the game fills
   it (game.ini audio_pool_parts). Included by ipc.c.

   Splatoon Raiders attaches one pool of 300 MiB at its start and fills it
   from the beginning; half of it was never written after hours of play. The
   whole pool attached means the whole pool mapped (aud_pools above), and the
   device mapping keeps every page of it for good.

   Here the game's own entry is sent with the size of the pool's first part.
   The game clears the whole pool at its start, so what it touched says
   nothing; every update (one each 5 ms) is read for addresses inside the
   pool (the wave buffers of the voices), and a part one of them names is
   attached in that same update, with an entry the game does not use: the
   service handles an update's pools before its voices. The service wants a
   wave buffer inside one pool: every part also covers the last
   AUD_PART_OVER bytes before it.
   The game does not write its unused entries anew, and a request that stays
   in the buffer is a new attach at every update (the service ran out of
   address space and stopped, 2153-1540): the entries are cleared as soon as
   the update came back, and their states in the reply with them. */
#include "o2n/commit.h"
#include "o2n/lend.h"

#define AUD_BIG_POOL (64ull << 20)
#define AUD_PART (8ull << 20)
#define AUD_PART_OVER (4ull << 20)
#define AUD_PARTS_MAX 128u
#define AUD_PART_TRIES 4u
#define AUD_POOL_REQUEST_DETACH 2u
#define AUD_POOL_ATTACHED 5u
#define AUD_STATUS_BYTES 0x10u
#define AUD_ERRORS 10u

enum { PART_NONE, PART_ASKED, PART_ON, PART_FAILED, PART_LEFT };

bool g_o2n_aud_parts; /* set at boot */

static struct {
    uint32_t handle;
    uint64_t base, len; /* len 0: no such pool */
    uint32_t n;         /* parts */
    uint32_t entries;   /* pool entries of an update */
    uint8_t st[AUD_PARTS_MAX];
    uint8_t tries[AUD_PARTS_MAX];
    uint16_t slot[AUD_PARTS_MAX]; /* its entry, 0xffff: none yet */
    uint32_t on, asked, failed;
    uint32_t logged, errors_logged;
    uint64_t errors;
    uint64_t longest; /* the longest sound across two parts */
    uint64_t bytes;   /* attached or asked for, the overlaps too */
    bool leaving;     /* the game detaches the pool with this update */
    uint8_t need[AUD_PARTS_MAX];
    /* The update being sent: its pool section, until it came back. */
    uint8_t *sec;
    uint64_t own_size; /* the game's own entry as the game wrote it, 0: not changed */
} g_aud_big;

static uint64_t part_hi(uint32_t g)
{
    uint64_t hi = (g + 1ull) * AUD_PART;
    return hi < g_aud_big.len ? hi : g_aud_big.len;
}

/* Without the overlap where memory lent by the menus (o2n/lend.h) ends: the
   kernel shares no range of two kinds of memory. */
static uint64_t part_lo(uint32_t g)
{
    if (!g) {
        return 0;
    }
    const uint64_t lo = g * AUD_PART - AUD_PART_OVER;
    const uint64_t edge = o2n_lend_edge(g_aud_big.base + lo, g_aud_big.base + part_hi(g));
    return edge && edge - g_aud_big.base <= g * AUD_PART ? edge - g_aud_big.base : lo;
}

static void part_need(uint64_t off)
{
    const uint32_t g = (uint32_t)(off / AUD_PART);
    if (g < g_aud_big.n) {
        g_aud_big.need[g] = 1;
    }
}

/* The parts that the words of an update's [p, p + bytes) name: an address
   inside the pool, with the size after it if that is one. */
static void aud_parts_named(const uint8_t *p, uint64_t bytes)
{
    const uint64_t base = g_aud_big.base, len = g_aud_big.len;
    for (uint64_t i = 0; i + 16 <= bytes; i += 8) {
        const uint64_t off = o2n_rd64(p + i) - base;
        if (off >= len) {
            continue;
        }
        part_need(off);
        const uint64_t size = o2n_rd64(p + i + 8);
        if (size && size <= len - off) {
            part_need(off + size - 1);
            const uint64_t g = off / AUD_PART;
            if (g != (off + size - 1) / AUD_PART && size > g_aud_big.longest) {
                g_aud_big.longest = size;
                if (off + size > (g + 2) * AUD_PART || off < (g + 1) * AUD_PART - AUD_PART_OVER) {
                    O2N_ERR("audio pool parts: a sound of %lu KiB at pool +0x%lx fits no part",
                            (unsigned long)(size >> 10), (unsigned long)off);
                }
            }
        }
    }
}

static void aud_entry_put(uint8_t *e, uint64_t addr, uint64_t size, uint32_t state)
{
    o2n_wr32(e, (uint32_t)addr);
    o2n_wr32(e + 4, (uint32_t)(addr >> 32));
    o2n_wr32(e + 8, (uint32_t)size);
    o2n_wr32(e + 12, (uint32_t)(size >> 32));
    o2n_wr32(e + 16, state);
}

/* An entry the game does not use, from the end; none taken by another part. */
static uint32_t aud_spare(const uint8_t *sec, uint32_t count)
{
    for (uint32_t k = count; k-- > 1;) {
        const uint8_t *e = sec + k * AUD_POOL_BYTES;
        if (o2n_rd64(e) || o2n_rd64(e + 8) || o2n_rd32(e + 16) > 1) {
            continue;
        }
        bool mine = false;
        for (uint32_t g = 0; g < g_aud_big.n && !mine; g++) {
            mine = g_aud_big.slot[g] == k;
        }
        if (!mine) {
            return k;
        }
    }
    return 0xffff;
}

/* The parts of the pool the game's update (pool section sec, count entries)
   needs now. true: the update was changed. */
static bool aud_parts_ask(uint8_t *sec, uint32_t count)
{
    bool changed = false;
    if (count != g_aud_big.entries) {
        return false;
    }
    for (uint32_t g = 1; g < g_aud_big.n; g++) {
        if (g_aud_big.st[g] != PART_NONE || !g_aud_big.need[g]) {
            continue;
        }
        if (g_aud_big.slot[g] == 0xffff) {
            g_aud_big.slot[g] = (uint16_t)aud_spare(sec, count);
        }
        const uint32_t k = g_aud_big.slot[g];
        const uint64_t lo = g_aud_big.base + part_lo(g), size = part_hi(g) - part_lo(g);
        const uint8_t *e = sec + k * AUD_POOL_BYTES;
        uint32_t rc = 0;
        /* Never more than the game asks for itself: the service is known to
           hold that much, and it stops the console when it has no room. */
        const bool room = g_aud_big.bytes + size <= g_aud_big.len;
        if (k == 0xffff || !room || o2n_rd64(e) || (rc = g_commit(lo, size)) != 0) {
            if (++g_aud_big.tries[g] >= AUD_PART_TRIES) {
                g_aud_big.st[g] = PART_FAILED;
                g_aud_big.failed++;
                O2N_ERR("audio pool parts: part %u of %u cannot be attached (%s, 0x%x): its "
                        "sounds stay silent",
                        g, g_aud_big.n,
                        k == 0xffff ? "no entry left"
                        : !room     ? "the service has no room"
                        : rc        ? "no memory"
                                    : "its entry is used",
                        rc);
            }
            continue;
        }
        aud_entry_put(sec + k * AUD_POOL_BYTES, lo, size, AUD_POOL_REQUEST_ATTACH);
        g_aud_big.sec = sec;
        g_aud_big.st[g] = PART_ASKED;
        g_aud_big.bytes += size;
        g_aud_big.asked++;
        changed = true;
        O2N_INFO("audio pool parts: part %u (pool +%u MiB) holds a sound that plays: attached", g,
                 (unsigned)(part_lo(g) >> 20));
    }
    return changed;
}

/* The game's request for entry k: true if it is about the big pool and the
   update was changed for it. */
static bool aud_big_request(const O2nIpcCall *c, uint8_t *sec, uint32_t count, uint32_t k)
{
    uint8_t *e = sec + k * AUD_POOL_BYTES;
    const uint64_t base = o2n_rd64(e), len = o2n_rd64(e + 8);
    const uint32_t state = o2n_rd32(e + 16);
    if (!g_o2n_aud_parts || len < AUD_BIG_POOL || !g_o2n_commit.bitmap ||
        !o2n_commit_inside(&g_o2n_commit, base) ||
        !o2n_commit_inside(&g_o2n_commit, base + len - 1)) {
        return false;
    }
    const bool same = g_aud_big.len == len && g_aud_big.base == base &&
                      g_aud_big.handle == c->handle;
    if (state == AUD_POOL_REQUEST_DETACH) {
        if (!same) {
            return false;
        }
        o2n_wr32(e + 8, (uint32_t)part_hi(0));
        o2n_wr32(e + 12, 0);
        for (uint32_t g = 1; g < g_aud_big.n; g++) {
            const uint32_t s = g_aud_big.slot[g];
            if (s != 0xffff && s < count && g_aud_big.st[g] == PART_ON) {
                aud_entry_put(sec + s * AUD_POOL_BYTES, base + part_lo(g),
                              part_hi(g) - part_lo(g), AUD_POOL_REQUEST_DETACH);
                g_aud_big.st[g] = PART_LEFT;
            }
        }
        g_aud_big.sec = sec;
        g_aud_big.own_size = len;
        g_aud_big.leaving = true;
        return true;
    }
    if (state != AUD_POOL_REQUEST_ATTACH) {
        return false;
    }
    const uint64_t n = (len + AUD_PART - 1) / AUD_PART;
    if (n > AUD_PARTS_MAX || count < n + 8 || count > 0xfffe) {
        return false;
    }
    if (!same) {
        o2n_memset(&g_aud_big, 0, sizeof(g_aud_big));
        g_aud_big.handle = c->handle;
        g_aud_big.base = base;
        g_aud_big.len = len;
        g_aud_big.n = (uint32_t)n;
        g_aud_big.entries = count;
        o2n_memset(g_aud_big.slot, 0xff, sizeof(g_aud_big.slot));
        O2N_INFO("audio pool parts: the pool [0x%lx, +0x%lx) is attached in %u parts of %u MiB "
                 "as the game fills it; %u pool entries in an update",
                 (unsigned long)base, (unsigned long)len, g_aud_big.n,
                 (unsigned)(AUD_PART >> 20), count);
    }
    if (g_commit(base, part_hi(0))) {
        return false; /* the caller maps and sends it whole, or it fails as before */
    }
    g_aud_big.slot[0] = (uint16_t)k;
    if (g_aud_big.st[0] == PART_NONE) {
        g_aud_big.st[0] = PART_ASKED;
        g_aud_big.bytes += part_hi(0);
    }
    g_aud_big.sec = sec;
    g_aud_big.own_size = len;
    o2n_wr32(e + 8, (uint32_t)part_hi(0));
    o2n_wr32(e + 12, 0);
    return true;
}

/* DIAGNOSTIC: what the console's audio service answers: [0] seconds in which
   the DSP made fewer than 97 of 100 of its 5 ms frames, [1] frames missing in
   them, [2] updates more than 40 ms after the one before, [3] the longest such
   time, [4] voices dropped, [5] times a voice stood still and went on, [6] the
   longest of those in ms, [7] frames of the last second. */
uint32_t g_o2n_aud_dsp[8];
static void aud_out_spy(const uint8_t *out, uint64_t size)
{
    static uint64_t last, sec, f0, logs;
    static struct { uint64_t n, t; uint32_t moves; } v[128];
    uint64_t t, hz;
    __asm__ volatile("mrs %0, cntpct_el0" : "=r"(t));
    __asm__ volatile("mrs %0, cntfrq_el0" : "=r"(hz));
    const uint64_t voices = AUD_UPDATE_HEADER + (uint64_t)o2n_rd32(out + 8);
    const uint64_t info = voices + o2n_rd32(out + 12) + o2n_rd32(out + 20) + o2n_rd32(out + 28) +
                          o2n_rd32(out + 32) + o2n_rd32(out + 4);
    if (info + 8 > size || o2n_rd32(out + 40) < 8) {
        if (!logs++) {
            O2N_INFO("audio dsp: no frame count in the answer (%lu bytes, %u)", (unsigned long)size,
                     o2n_rd32(out + 40));
        }
        return;
    }
    const uint64_t frames = o2n_rd64(out + info);
    const uint32_t gap = last ? (uint32_t)((t - last) * 1000 / hz) : 0;
    last = t;
    if (gap > 40) {
        g_o2n_aud_dsp[2]++;
        if (gap > g_o2n_aud_dsp[3]) {
            g_o2n_aud_dsp[3] = gap;
        }
        if (logs < 300) {
            logs++;
            O2N_INFO("audio dsp: %u ms without an update from the game (frame %u)", gap,
                     g_o2n_gfx.frames);
        }
    }
    if (!sec) {
        sec = t;
        f0 = frames;
    } else if (t - sec >= hz) {
        const uint32_t want = (uint32_t)((t - sec) * 200 / hz), got = (uint32_t)(frames - f0);
        g_o2n_aud_dsp[7] = got;
        if (got * 100 < want * 97) {
            g_o2n_aud_dsp[0]++;
            g_o2n_aud_dsp[1] += want - got;
            if (logs < 300) {
                logs++;
                O2N_INFO("audio dsp: %u of %u frames made in the last %lu ms (frame %u)", got, want,
                         (unsigned long)((t - sec) * 1000 / hz), g_o2n_gfx.frames);
            }
        }
        sec = t;
        f0 = frames;
    }
    for (uint32_t i = 0; i < o2n_rd32(out + 12) / 16 && i < 128; i++) {
        const uint8_t *e = out + voices + i * 16;
        const uint64_t n = o2n_rd64(e);
        g_o2n_aud_dsp[4] += o2n_rd32(e + 12) != 0;
        if (n < v[i].n) {
            v[i].moves = 0;
        } else if (n > v[i].n) {
            const uint32_t still = v[i].t ? (uint32_t)((t - v[i].t) * 1000 / hz) : 0;
            if (still > 25 + gap && v[i].moves > 100) {
                g_o2n_aud_dsp[5]++;
                if (still > g_o2n_aud_dsp[6]) {
                    g_o2n_aud_dsp[6] = still;
                }
                if (logs < 300) {
                    logs++;
                    O2N_INFO("audio dsp: voice %u stood still for %u ms and went on (frame %u)", i,
                             still, g_o2n_gfx.frames);
                }
            }
            v[i].moves++;
            v[i].t = t;
        }
        v[i].n = n;
    }
}

/* The update came back: out is its first output buffer (a 0x40-byte header
   of section sizes, then the pools' states, 0x10 bytes each). */
static void aud_parts_reply(const O2nIpcCall *c, uint32_t result)
{
    uint8_t *out = (uint8_t *)(uintptr_t)c->aud_out;
    if (!result && out && c->aud_out_size > 0x400 && g_writable &&
        g_writable(c->aud_out, c->aud_out_size)) {
        aud_out_spy(out, c->aud_out_size);
    }
    if (!g_aud_big.len || c->handle != g_aud_big.handle) {
        return;
    }
    /* The game's update buffer as the game wrote it. */
    if (g_aud_big.sec) {
        if (g_aud_big.own_size && g_aud_big.slot[0] != 0xffff) {
            uint8_t *e = g_aud_big.sec + g_aud_big.slot[0] * AUD_POOL_BYTES;
            o2n_wr32(e + 8, (uint32_t)g_aud_big.own_size);
            o2n_wr32(e + 12, (uint32_t)(g_aud_big.own_size >> 32));
        }
        for (uint32_t g = 1; g < g_aud_big.n; g++) {
            if (g_aud_big.st[g] == PART_ASKED || g_aud_big.st[g] == PART_LEFT) {
                aud_entry_put(g_aud_big.sec + g_aud_big.slot[g] * AUD_POOL_BYTES, 0, 0, 0);
            }
        }
        g_aud_big.sec = NULL;
        g_aud_big.own_size = 0;
    }
    const uint64_t states = AUD_UPDATE_HEADER + (uint64_t)g_aud_big.entries * AUD_STATUS_BYTES;
    const bool ok = !result && out && c->aud_out_size >= states && g_writable &&
                    g_writable(c->aud_out, c->aud_out_size);
    if (g_aud_big.leaving) {
        /* Gone with this update: the game's next attach starts anew. */
        for (uint32_t g = 1; ok && g < g_aud_big.n; g++) {
            if (g_aud_big.st[g] == PART_LEFT) {
                o2n_wr32(out + AUD_UPDATE_HEADER + g_aud_big.slot[g] * AUD_STATUS_BYTES, 0);
            }
        }
        O2N_INFO("audio pool parts: the game detached the pool (%u parts were attached)",
                 g_aud_big.on);
        o2n_memset(&g_aud_big, 0, sizeof(g_aud_big));
        return;
    }
    bool news = false;
    for (uint32_t g = 0; g < g_aud_big.n; g++) {
        if (g_aud_big.st[g] != PART_ASKED) {
            continue;
        }
        uint8_t *s = out + AUD_UPDATE_HEADER + g_aud_big.slot[g] * AUD_STATUS_BYTES;
        const uint32_t state = ok ? o2n_rd32(s) : 0;
        if (state == AUD_POOL_ATTACHED) {
            g_aud_big.st[g] = PART_ON;
            g_aud_big.on++;
            news = true;
        } else {
            g_aud_big.st[g] = PART_NONE;
            g_aud_big.bytes -= part_hi(g) - part_lo(g);
            O2N_ERR("audio pool parts: part %u was not attached (state %u, result 0x%x)", g,
                    state, result);
            if (++g_aud_big.tries[g] >= AUD_PART_TRIES && g) {
                g_aud_big.st[g] = PART_FAILED;
                g_aud_big.failed++;
            }
        }
        if (ok && g) {
            o2n_wr32(s, 0);
        }
    }
    if (news) {
        O2N_INFO("audio pool parts: %u of %u attached (%u asked, %u failed), %lu of %lu MiB",
                 g_aud_big.on, g_aud_big.n, g_aud_big.asked, g_aud_big.failed,
                 (unsigned long)(g_aud_big.bytes >> 20), (unsigned long)(g_aud_big.len >> 20));
    }
    if (!ok) {
        return;
    }
    /* The voices' errors: after the pools, voices, effects, sinks and the
       performance section, ten of 0x10 bytes and their count. */
    const uint64_t at = AUD_UPDATE_HEADER + (uint64_t)o2n_rd32(out + 8) + o2n_rd32(out + 12) +
                        o2n_rd32(out + 20) + o2n_rd32(out + 28) + o2n_rd32(out + 32);
    if (o2n_rd32(out + 4) < AUD_ERRORS * 0x10 + 4 || at + AUD_ERRORS * 0x10 + 4 > c->aud_out_size) {
        return;
    }
    const uint32_t n = o2n_rd32(out + at + AUD_ERRORS * 0x10);
    if (!n || n > AUD_ERRORS) {
        return;
    }
    g_aud_big.errors += n;
    if (g_aud_big.errors_logged < 24) {
        g_aud_big.errors_logged++;
        O2N_ERR("audio pool parts: the service reports %u errors: 0x%x at 0x%lx (pool +0x%lx)", n,
                o2n_rd32(out + at), (unsigned long)o2n_rd64(out + at + 8),
                (unsigned long)(o2n_rd64(out + at + 8) - g_aud_big.base));
    }
}

typedef struct {
    int skip;
    uint64_t addr, size;
} AudOut;

static void aud_first_out(void *ctx, uint64_t addr, uint64_t size)
{
    AudOut *o = ctx;
    if (o->skip-- <= 0 && !o->size) {
        o->addr = addr;
        o->size = size;
    }
}

/* Where the reply to the update in msg goes, before msg is sent. */
static void aud_note_out(O2nIpcCall *c, const void *msg, size_t cap)
{
    AudOut none = {1000, 0, 0};
    int in = walk_buffers(msg, cap, true, aud_first_out, &none);
    AudOut o = {in, 0, 0};
    if (in >= 0 && walk_buffers(msg, cap, false, aud_first_out, &o) >= 0 && o.size) {
        c->aud_out = o.addr;
        c->aud_out_size = o.size;
    }
}
