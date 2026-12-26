/*
 * o2n-local: cold buffers (gpu_cold_buffers). Part of nvn_dk.c (included after
 * nvn_cold.inc).
 *
 * A game loads each model into a memory pool of its own that the CPU and the
 * GPU both use, and keeps hundreds of them loaded: the ones a frame draws are a
 * quarter of it. A GPU memory block over such a pool keeps all of its memory
 * for good (nvn_cold.inc says why).
 *
 * Such a pool gets a place in one large sparse GPU range instead of blocks, and
 * its buffers get their addresses there. It is mapped in pieces of PG_PIECE
 * bytes: a piece when the replay reaches a command that names an address in it
 * (a vertex or index buffer, a uniform or storage buffer, a copy), out again
 * once no command has for a moment and memory is short. While a piece is out,
 * its memory is as any other of the game's own: passes keep it compressed and
 * put it on the SD card (reclaim.c, zram_own_cold), and any CPU thread that
 * touches it gets it back.
 *
 * What the GPU reads there without a command that names it reads zero while its
 * piece is out: a title whose shaders follow addresses in buffers (raw global
 * memory) gets none of this.
 *
 * As for cold pools, a pool that ends inside a GPU page gets a copy of its last
 * bytes while they are mapped. The CPU may write there: the copy gets it when the
 * game says so (nvnMemoryPoolFlushMappedRange), or at the next look (the Switch 2's
 * driver needs no such call, so a game may leave it out). What the GPU writes
 * there goes back once it is done. Only the addresses of buffers lie in the range
 * (nvnBufferGetAddress): events and descriptors keep blocks over the memory itself.
 *
 * Service thread only, but for what says so.
 */
#define PG_SPAN (2ull << 30)
#define PG_PIECE (512ull << 10)
#define PG_GRANS ((uint32_t)(PG_SPAN / O2N_COLD_PAGE))
#define PG_UNITS 1024u
#define PG_MIN (128ull << 10)
#define PG_MAX (62ull << 20) /* 124 pieces and the last page */
#define PG_LOOK 15u          /* presents from one look to the next */
#define PG_SYNCS 8u          /* last pages compared at a look, besides new ones */
#define PG_NEW_MS 2000u      /* a last page mapped this short a time ago is new */
#define PG_ALL (~0ull >> 2)  /* a size nobody knows: to the pool's end */

typedef struct {
    uint32_t slot;       /* its pool (0: free) */
    uint32_t first, len; /* its pages in the range */
    uint32_t n;          /* pieces; with tail the last one is the pool's last page */
    uint64_t whole;      /* bytes in whole pages */
    bool tail;
    uint64_t on[2];      /* a bit a piece: mapped or about to be (the supervisor reads it) */
    void **map;
    uint32_t *used; /* ms */
    uint8_t *tail_buf;
    uint32_t tail_ms;
    bool wrote; /* a command that writes named the last page */
    uint64_t retry_at;
} PgUnit;

static DkMemBlock g_raw_mb; /* raw global memory (below) */

/* Live: [0] on, ms unused after which a piece goes [1], and [3] with less than
   [4] MiB free; [2] MiB free above which all stay. */
uint32_t g_o2n_pg_set[5] = {0, 5000, 640, 2500, 160};
/* Read live: units, KiB in them, KiB mapped, pieces mapped so far, taken out,
   failed, us mapping, the longest us, rounds, uses of an address no unit has,
   rounds given up, parts of last pages written again, last pages the GPU wrote. */
uint64_t g_o2n_pg_stat[13];
enum { PG_N, PG_KIB, PG_HOT, PG_MAPS, PG_OUTS, PG_FAILS, PG_US, PG_MAX_US, PG_ROUNDS, PG_STALE,
       PG_VAIN, PG_TAILS, PG_WROTE };

static struct {
    uint64_t base; /* of the range; ~0 / 2: none */
    bool tried;
    uint16_t own[PG_GRANS]; /* a page's unit + 1 */
    uint32_t next;          /* where to look for room */
    PgUnit unit[PG_UNITS];
    uint32_t top; /* units used so far */
    uint32_t ms;            /* time the game presents in; longer gaps count little */
    uint32_t presents, look, vain, sync;
    bool wrote;
    uint64_t at;
    uint64_t failed_at;
    uint64_t vb[NVN_MAX_QUEUES][16][2];
    uint64_t tail_used[(O2N_PG_TAILS + 63) / 64];
} g_pgs = {.base = ~0ull >> 1};

#define PG_ADD(i, v) __atomic_add_fetch(&g_o2n_pg_stat[i], (uint64_t)(v), __ATOMIC_RELAXED)

void o2n_nvn_set_cold_buffers(bool on)
{
    g_o2n_pg_set[0] = on;
}

/* --- the copy of a pool's last page: as cold_tail_get, in a part of its own ---- */

static uint8_t *pg_tail_get(uint32_t tries, uint32_t *rc)
{
    const uint64_t side = g_o2n_gate.lazy_side;
    *rc = k_fail;
    for (uint32_t i = 0; side && i < O2N_PG_TAILS; i++) {
        if (g_pgs.tail_used[i / 64] >> (i % 64) & 1) {
            continue;
        }
        const uint64_t a = side + O2N_PG_TAILS_OFF + i * O2N_COLD_PAGE;
        uint32_t t = 0;
        while ((*rc = o2n_commit_svc_map(a, O2N_COLD_PAGE)) && o2n_commit_rc_waits(*rc) &&
               t < tries) {
            t += o2n_commit_oom_wait(&g_o2n_commit);
        }
        if (*rc) {
            return NULL;
        }
        g_pgs.tail_used[i / 64] |= 1ull << (i % 64);
        return (uint8_t *)(uintptr_t)a;
    }
    return NULL;
}

static void pg_tail_put(uint8_t *p)
{
    const uint64_t a = (uint64_t)(uintptr_t)p;
    const uint32_t i = (uint32_t)((a - g_o2n_gate.lazy_side - O2N_PG_TAILS_OFF) / O2N_COLD_PAGE);
    const uint32_t rc = o2n_commit_svc_unmap(a, O2N_COLD_PAGE);
    if (rc) {
        ONCE("NVN: cold buffers: a page of the runtime's own at 0x%lx does not go (0x%x); it "
             "stays taken",
             (unsigned long)a, rc);
        return;
    }
    g_pgs.tail_used[i / 64] &= ~(1ull << (i % 64));
}

/* --- units --------------------------------------------------------------------- */

/* Whether pool h could have a unit: memory the game maps itself, cached for the
   CPU and the GPU, that no block covers and no texture lies in yet. */
static bool pg_takes(const NvnPoolHost *h)
{
    const uint64_t a = (uint64_t)(uintptr_t)h->cpu, off = a - g_o2n_gb.base;
    return __atomic_load_n(&g_o2n_pg_set[0], __ATOMIC_RELAXED) &&
           (__atomic_load_n(&g_nvn_cold_test, __ATOMIC_ACQUIRE) & 1) && g_gpu_pools_on &&
           o2n_zown_kept_on() && !g_raw_mb && h->used &&
           h->flags == (NVN_POOL_CPU_CACHED | NVN_POOL_GPU_CACHED) && a &&
           !((a | h->size) & 0xFFF) && h->size >= PG_MIN && h->size <= PG_MAX &&
           off < g_o2n_gb.size && h->size <= g_o2n_gb.size - off &&
           !o2n_commit_inside(&g_o2n_commit, a) && idle_unused(h) &&
           h->late_in != __atomic_load_n(&h->serial, __ATOMIC_ACQUIRE) + 1;
}

static bool pg_window(void)
{
    if (!g_pgs.tried) {
        g_pgs.tried = true;
        const uint64_t at = make_device(g_nvn.origin, g_nvn.depth) ? 0 : o2n_nvn_cold_range(PG_SPAN);
        if (at) {
            g_pgs.base = at;
            O2N_INFO("NVN: cold buffers: models' memory pools are mapped for the GPU a piece of "
                     "%lu KiB at a time, while commands use it (gpu_cold_buffers), at 0x%lx",
                     (unsigned long)(PG_PIECE >> 10), (unsigned long)at);
        }
    }
    return g_pgs.base != ~0ull >> 1;
}

/* len free pages in a row, or ~0. A page stays free on both sides of a unit's
   (what reads past a buffer's end reads zero, not a neighbour). */
static uint32_t pg_room(uint32_t len)
{
    for (uint32_t pass = 0; pass < 2; pass++) {
        uint32_t run = 0, i = pass ? 1 : g_pgs.next;
        for (; i < PG_GRANS - 1; i++) {
            run = g_pgs.own[i] ? 0 : run + 1;
            if (run == len + 1) {
                return i - len;
            }
        }
    }
    return ~0u;
}

/* The address of a buffer at + off of the pool in slot (1-based): in its unit,
   made if it can have one. 0: it gets blocks. */
static uint64_t pg_addr(uint32_t slot, uint64_t off)
{
    if (!slot || slot > NVN_MAX_POOLS) {
        return 0;
    }
    NvnPoolHost *h = &g_nvn.pools[slot - 1];
    if (h->pg) {
        return off < h->size ? h->pg_gpu + off : 0;
    }
    if (off >= h->size || !pg_takes(h) || !pg_window()) {
        return 0;
    }
    uint32_t k = 0;
    while (k < g_pgs.top && g_pgs.unit[k].slot) {
        k++;
    }
    const uint32_t len = (uint32_t)((h->size + O2N_COLD_PAGE - 1) / O2N_COLD_PAGE);
    const uint32_t first = k < PG_UNITS ? pg_room(len) : ~0u;
    if (first == ~0u) {
        ONCE("NVN: cold buffers: no room for another pool; it gets GPU memory blocks");
        return 0;
    }
    PgUnit *u = &g_pgs.unit[k];
    const uint64_t whole = h->size & ~(O2N_COLD_PAGE - 1);
    const bool tail = whole != h->size;
    const uint32_t n = (uint32_t)((whole + PG_PIECE - 1) / PG_PIECE) + tail;
    void **map = calloc(n, sizeof(*map));
    uint32_t *used = calloc(n, sizeof(*used));
    if (!map || !used) {
        free(map);
        free(used);
        return 0;
    }
    __atomic_store_n(&u->on[0], 0, __ATOMIC_SEQ_CST);
    __atomic_store_n(&u->on[1], 0, __ATOMIC_SEQ_CST);
    u->first = first;
    u->len = len;
    u->n = n;
    u->whole = whole;
    u->tail = tail;
    u->map = map;
    u->used = used;
    u->tail_buf = NULL;
    u->wrote = false;
    u->retry_at = 0;
    u->slot = slot;
    g_pgs.top = k + 1 > g_pgs.top ? k + 1 : g_pgs.top;
    for (uint32_t i = 0; i < len; i++) {
        g_pgs.own[first + i] = (uint16_t)(k + 1);
    }
    g_pgs.next = first + len;
    const uint64_t gpu = g_pgs.base + first * O2N_COLD_PAGE;
    o2n_nvn_space_note(O2N_SPACE_XGENERIC, slot, gpu, len * O2N_COLD_PAGE);
    o2n_nvn_gpu_span_add(slot, gpu, h->size, 0);
    PG_ADD(PG_N, 1);
    PG_ADD(PG_KIB, h->size >> 10);
    __atomic_store_n(&h->pg, k + 1, __ATOMIC_SEQ_CST);
    __atomic_store_n(&h->pg_gpu, gpu, __ATOMIC_RELEASE);
    return gpu + off;
}

/* The bytes of piece p in its pool. */
static uint64_t pg_part(const PgUnit *u, const NvnPoolHost *h, uint32_t p, uint64_t *lo)
{
    if (u->tail && p == u->n - 1) {
        *lo = u->whole;
        return h->size - u->whole;
    }
    *lo = p * PG_PIECE;
    return u->whole - *lo < PG_PIECE ? u->whole - *lo : PG_PIECE;
}

static uint32_t pg_piece_at(const PgUnit *u, uint64_t off)
{
    return off >= u->whole ? u->n - 1 : (uint32_t)(off / PG_PIECE);
}

/* The last page's copy: units of it the CPU changed in the pool's memory since
   go into it (which: at + off, n bytes). */
static void pg_tail_sync(PgUnit *u, const NvnPoolHost *h, uint64_t off, uint64_t n)
{
    const uint8_t *cpu = h->cpu + u->whole;
    uint8_t *b = u->tail_buf;
    const uint64_t size = h->size - u->whole;
    const uint64_t lo = off > u->whole ? (off - u->whole) & ~(uint64_t)(COLD_UNIT - 1) : 0;
    const uint64_t hi = n < h->size - off ? off + n - u->whole : size;
    for (uint64_t i = lo; i < hi; i += COLD_UNIT) {
        const uint64_t sum = cold_sum(cpu + i);
        if (sum != cold_sums(b)[i / COLD_UNIT]) {
            memcpy(b + i, cpu + i, COLD_UNIT);
            armDCacheFlush(b + i, COLD_UNIT);
            cold_sums(b)[i / COLD_UNIT] = sum;
            PG_ADD(PG_TAILS, 1);
        }
    }
}

/* What the GPU wrote into the copies goes into the pools' memory, and counts as
   what was there. The queues are done. */
static void pg_tails_back(void)
{
    g_pgs.wrote = false;
    for (uint32_t k = 0; k < g_pgs.top; k++) {
        PgUnit *u = &g_pgs.unit[k];
        if (!u->slot || !u->wrote) {
            continue;
        }
        u->wrote = false;
        if (u->tail_buf) {
            const NvnPoolHost *h = &g_nvn.pools[u->slot - 1];
            const uint64_t n = h->size - u->whole;
            cold_tail_back(u->slot, u->tail_buf, h->cpu + u->whole, n);
            for (uint64_t i = 0; i < n; i += COLD_UNIT) {
                cold_sums(u->tail_buf)[i / COLD_UNIT] = cold_sum(u->tail_buf + i);
            }
            PG_ADD(PG_WROTE, 1);
        }
    }
}

/* Piece p gets its mapping. */
static bool pg_map(PgUnit *u, uint32_t p)
{
    NvnPoolHost *h = &g_nvn.pools[u->slot - 1];
    const u64 t0 = armGetSystemTick();
    if (u->retry_at && t0 < u->retry_at) {
        return false;
    }
    u->retry_at = 0;
    /* Said before a chunk's state is read: no pass packs this memory now. */
    __atomic_fetch_or(&u->on[p / 64], 1ull << (p % 64), __ATOMIC_SEQ_CST);
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    const bool wait =
        !g_pgs.failed_at || armTicksToNs(t0 - g_pgs.failed_at) >= COLD_FAILED_NS;
    const uint32_t tries = wait ? COLD_TRIES : 1;
    uint64_t lo;
    const uint64_t n = pg_part(u, h, p, &lo);
    const uint64_t gpu = g_pgs.base + u->first * O2N_COLD_PAGE + lo;
    uint64_t size = n;
    uint8_t *cpu = h->cpu + lo;
    uint32_t rc = cold_back(h, lo, n, tries);
    const bool tail = u->tail && p == u->n - 1;
    if (!rc && tail) {
        uint8_t *b = pg_tail_get(tries, &rc);
        if (b) {
            __atomic_store_n(&h->pg_tail, 1, __ATOMIC_SEQ_CST); /* flushes come here from now on */
            cold_tail_fill(b, cpu, n);
            cpu = u->tail_buf = b;
            size = O2N_COLD_PAGE;
            u->tail_ms = g_pgs.ms;
        }
    }
    if (!rc) {
        u->map[p] = o2n_nvn_page_map(cpu, size, gpu,
                                     tail || (pool_dk_flags(h) & DkMemBlockFlags_CpuAccessMask) ==
                                                 DkMemBlockFlags_CpuCached,
                                     &rc);
    }
    const u64 t1 = armGetSystemTick();
    const uint64_t us = armTicksToNs(t1 - t0) / 1000;
    PG_ADD(PG_US, us);
    if (us > g_o2n_pg_stat[PG_MAX_US]) {
        g_o2n_pg_stat[PG_MAX_US] = us;
    }
    if (rc) {
        if (u->tail_buf && tail) {
            __atomic_store_n(&h->pg_tail, 0, __ATOMIC_SEQ_CST);
            pg_tail_put(u->tail_buf);
            u->tail_buf = NULL;
        }
        __atomic_fetch_and(&u->on[p / 64], ~(1ull << (p % 64)), __ATOMIC_SEQ_CST);
        u->retry_at = t1 + armNsToTicks(COLD_RETRY_NS);
        g_pgs.failed_at = t1;
        g_pgs.look = 0;
        const uint64_t f = PG_ADD(PG_FAILS, 1);
        if (f <= 16 || !(f & (f - 1))) {
            O2N_ERR("NVN: memory pool %u (0x%lx bytes at %p): 0x%lx bytes at + 0x%lx are needed "
                    "again and could not be mapped (step %u, 0x%x, %lu us): they read zero until "
                    "they can (%lu times so far)",
                    u->slot, (unsigned long)h->size, (void *)h->cpu, (unsigned long)n,
                    (unsigned long)lo, g_o2n_cold_step, rc, (unsigned long)us, (unsigned long)f);
        }
        return false;
    }
    PG_ADD(PG_MAPS, 1);
    PG_ADD(PG_HOT, size >> 10);
    /* The GPU's caches may hold what these addresses read before. */
    if (g_cold.q) {
        dkCmdBufBarrier(g_cold.q->cb, DkBarrier_None,
                        DkInvalidateFlags_Image | DkInvalidateFlags_Shader);
    }
    return true;
}

/* Piece p's mapping goes. No work of the GPU uses it any more. */
static void pg_unmap(PgUnit *u, uint32_t p)
{
    NvnPoolHost *h = &g_nvn.pools[u->slot - 1];
    uint64_t lo;
    const uint64_t n = pg_part(u, h, p, &lo);
    if (!u->map[p]) {
        return;
    }
    o2n_nvn_cold_unmap(u->map[p], g_pgs.base + u->first * O2N_COLD_PAGE + lo);
    u->map[p] = NULL;
    PG_ADD(PG_OUTS, 1);
    if (u->tail && p == u->n - 1) {
        PG_ADD(PG_HOT, -(O2N_COLD_PAGE >> 10));
        __atomic_store_n(&h->pg_tail, 0, __ATOMIC_SEQ_CST);
        cold_tail_back(u->slot, u->tail_buf, h->cpu + lo, n);
        pg_tail_put(u->tail_buf);
        u->tail_buf = NULL;
    } else {
        PG_ADD(PG_HOT, -(n >> 10));
        /* What packs it reads it through the CPU's caches: no line from before
           a GPU write may be left there. */
        armDCacheFlush(h->cpu + lo, n);
    }
    __atomic_fetch_and(&u->on[p / 64], ~(1ull << (p % 64)), __ATOMIC_SEQ_CST);
}

/* A pool goes (after its last use by the game's commands). */
static void pg_destroy(NvnPoolHost *h)
{
    if (!h->pg) {
        return;
    }
    PgUnit *u = &g_pgs.unit[h->pg - 1];
    __atomic_store_n(&h->pg_gpu, 0, __ATOMIC_RELEASE);
    for (uint32_t p = 0; p < u->n; p++) {
        pg_unmap(u, p);
    }
    __atomic_store_n(&h->pg, 0, __ATOMIC_SEQ_CST);
    o2n_nvn_gone_note(u->slot, g_pgs.base + u->first * O2N_COLD_PAGE, u->len * O2N_COLD_PAGE);
    for (uint32_t i = 0; i < u->len; i++) {
        g_pgs.own[u->first + i] = 0;
    }
    if (u->first < g_pgs.next) {
        g_pgs.next = u->first ? u->first : 1;
    }
    PG_ADD(PG_N, -1);
    PG_ADD(PG_KIB, -(h->size >> 10));
    free(u->map);
    free(u->used);
    u->map = NULL;
    u->used = NULL;
    u->slot = 0;
}

/* Any thread (reclaim passes): whether the GPU may read [addr, hi) of pool h, or
   is about to. */
static bool pg_held(const NvnPoolHost *h, uint32_t pg, uint64_t addr, uint64_t hi)
{
    const PgUnit *u = &g_pgs.unit[pg - 1];
    const uint64_t base = (uint64_t)(uintptr_t)h->cpu;
    const uint64_t lo = addr > base ? addr - base : 0;
    const uint64_t to = hi - base < h->size ? hi - base : h->size;
    if (lo >= to) {
        return false;
    }
    const uint32_t p1 = pg_piece_at(u, to - 1);
    for (uint32_t p = pg_piece_at(u, lo); p <= p1 && p < 128; p++) {
        if (__atomic_load_n(&u->on[p / 64], __ATOMIC_SEQ_CST) >> (p % 64) & 1) {
            return true;
        }
    }
    return false;
}

/* The game wrote n bytes at + off of a pool whose last page has a copy. */
static uint32_t pg_written(uint32_t slot, uint64_t off, uint64_t n)
{
    const NvnPoolHost *h = slot && slot <= NVN_MAX_POOLS ? &g_nvn.pools[slot - 1] : NULL;
    PgUnit *u = h && h->pg ? &g_pgs.unit[h->pg - 1] : NULL;
    if (u && u->tail_buf && n && off < h->size && (n >= h->size - off || off + n > u->whole)) {
        pg_tail_sync(u, h, off, n);
    }
    return 0;
}

/* --- uses ---------------------------------------------------------------------- */

enum { PG_READ, PG_WRITE, PG_MARK };
static __attribute__((noinline)) void pg_touch(uint64_t off, uint64_t size, uint32_t how)
{
    const uint32_t id = g_pgs.own[off / O2N_COLD_PAGE];
    if (!id) {
        PG_ADD(PG_STALE, how != PG_MARK);
        return;
    }
    PgUnit *u = &g_pgs.unit[id - 1];
    const NvnPoolHost *h = &g_nvn.pools[u->slot - 1];
    const uint64_t lo = off - u->first * O2N_COLD_PAGE;
    if (lo >= h->size) {
        return;
    }
    const uint64_t hi = size && size < h->size - lo ? lo + size : size ? h->size : lo + 1;
    const uint32_t p1 = pg_piece_at(u, hi - 1);
    for (uint32_t p = pg_piece_at(u, lo); p <= p1; p++) {
        u->used[p] = g_pgs.ms;
        if (!u->map[p] && how != PG_MARK) {
            (void)pg_map(u, p);
        }
    }
    if (how == PG_WRITE && u->tail && p1 == u->n - 1) {
        u->wrote = g_pgs.wrote = true;
    }
}

/* A command that reads names [addr, addr + size); pg_wrote: one that writes. */
static inline void pg_use(uint64_t addr, uint64_t size)
{
    const uint64_t off = addr - g_pgs.base;
    if (off < PG_SPAN) {
        pg_touch(off, size, PG_READ);
    }
}

static inline void pg_wrote(uint64_t addr, uint64_t size)
{
    const uint64_t off = addr - g_pgs.base;
    if (off < PG_SPAN) {
        pg_touch(off, size, PG_WRITE);
    }
}

/* The bytes of region r of a copy between a buffer and a texture, at most. */
static uint64_t pg_region(const NvnCopyRegion *r, int64_t row, int64_t image)
{
    const uint64_t w = r->width > 0 ? (uint64_t)r->width : 1, h = r->height > 0 ? (uint64_t)r->height : 1;
    const uint64_t d = r->depth > 0 ? (uint64_t)r->depth : 1;
    uint64_t n = 16 * w * h * d;
    const uint64_t a = row > 0 ? (uint64_t)row * h * d : 0, b = image > 0 ? (uint64_t)image * d : 0;
    n = a > n ? a : n;
    return b > n ? b : n;
}

static inline void pg_vbuf(const NvnQueueHost *q, uint32_t slot, uint64_t addr, uint64_t size)
{
    uint64_t *v = g_pgs.vb[q - g_nvn.queues][slot & 15];
    v[0] = addr;
    v[1] = size;
    pg_use(addr, size);
}

/* What a queue has bound: the next draw may read it without a new bind. */
static void pg_marks(void)
{
    for (uint32_t i = 0; i < NVN_MAX_QUEUES; i++) {
        if (!g_nvn.queues[i].q) {
            continue;
        }
        const NvnReplayState *rs = &g_nvn.queues[i].rs;
        for (uint32_t k = 0; k < 16; k++) {
            const uint64_t *v = g_pgs.vb[i][k];
            if (v[0] - g_pgs.base < PG_SPAN) {
                pg_touch(v[0] - g_pgs.base, v[1], PG_MARK);
            }
            for (uint32_t s = 0; s < NVN_STAGES; s++) {
                if (rs->ubo[s][k][0] - g_pgs.base < PG_SPAN) {
                    pg_touch(rs->ubo[s][k][0] - g_pgs.base, rs->ubo[s][k][1], PG_MARK);
                }
                if (rs->ssbo[s][k][0] - g_pgs.base < PG_SPAN) {
                    pg_touch(rs->ssbo[s][k][0] - g_pgs.base, rs->ssbo[s][k][1], PG_MARK);
                }
            }
        }
    }
}

/* At each present: pieces no command has named for a while go, when memory is
   short. */
static void pg_tick(void)
{
    if (!g_o2n_pg_stat[PG_N]) {
        return;
    }
    const u64 now = armGetSystemTick();
    const uint64_t gone = armTicksToNs(now - g_pgs.at) / 1000000ull;
    g_pgs.at = now;
    g_pgs.ms += gone < 200 ? (uint32_t)gone : 200;
    if (g_pgs.wrote && cold_queues_done()) {
        pg_tails_back();
    }
    if (++g_pgs.presents < g_pgs.look) {
        return;
    }
    g_pgs.look = g_pgs.presents + PG_LOOK;
    for (uint32_t i = 0, k = g_pgs.sync, n = 0; i < g_pgs.top; i++) {
        PgUnit *u = &g_pgs.unit[k = k + 1 < g_pgs.top ? k + 1 : 0];
        const bool fresh = g_pgs.ms - u->tail_ms < PG_NEW_MS;
        if (u->slot && u->tail_buf && !u->wrote && (fresh || n < PG_SYNCS)) {
            pg_tail_sync(u, &g_nvn.pools[u->slot - 1], u->whole, ~0ull >> 1);
            n++;
            g_pgs.sync = n <= PG_SYNCS ? k : g_pgs.sync;
        }
    }
    u64 used = 0, total = 0;
    svcGetInfo(&used, InfoType_UsedMemorySize, CUR_PROCESS_HANDLE, 0);
    svcGetInfo(&total, InfoType_TotalMemorySize, CUR_PROCESS_HANDLE, 0);
    const uint64_t left = total > used ? total - used : 0;
    if (left >= (uint64_t)g_o2n_pg_set[2] << 20) {
        return;
    }
    const bool tight = left < (uint64_t)g_o2n_pg_set[4] << 20;
    const uint32_t age = g_o2n_cold_patient[0] ? (uint32_t)cold_patient_ms(left)
                                               : g_o2n_pg_set[tight ? 3 : 1];
    pg_marks();
    uint32_t due = 0;
    for (uint32_t k = 0; k < g_pgs.top; k++) {
        const PgUnit *u = &g_pgs.unit[k];
        for (uint32_t p = 0; u->slot && p < u->n; p++) {
            due += u->map[p] && g_pgs.ms - u->used[p] >= age;
        }
    }
    if (due < (tight ? 4u : 16u)) {
        return;
    }
    if (!cold_queues_done()) {
        PG_ADD(PG_VAIN, 1);
        g_pgs.vain += g_pgs.vain < 5;
        g_pgs.look = g_pgs.presents + (PG_LOOK << g_pgs.vain);
        return;
    }
    g_pgs.vain = 0;
    PG_ADD(PG_ROUNDS, 1);
    for (uint32_t k = 0; k < g_pgs.top; k++) {
        PgUnit *u = &g_pgs.unit[k];
        for (uint32_t p = 0; u->slot && p < u->n; p++) {
            if (!u->map[p] || g_pgs.ms - u->used[p] < age) {
                continue;
            }
            if (armTicksToNs(armGetSystemTick() - now) >= COLD_ROUND_NS + COLD_QUEUES_NS / 4) {
                g_pgs.look = g_pgs.presents + 3; /* the rest soon */
                return;
            }
            pg_unmap(u, p);
        }
    }
}

/* Any thread: relaxed reads. */
void o2n_nvn_pg_log_status(void)
{
    static uint64_t told;
    const uint64_t *v = g_o2n_pg_stat;
    if (!v[PG_MAPS] || v[PG_MAPS] + v[PG_OUTS] == told) {
        return;
    }
    told = v[PG_MAPS] + v[PG_OUTS];
    O2N_INFO_LONG("NVN: cold buffers: %lu pools (%lu MiB), %lu MiB mapped for the GPU now; %lu "
                  "pieces mapped (%lu us on average, %lu us at most), %lu taken out in %lu rounds "
                  "(%lu given up); %lu times no memory; %lu uses of an address no pool has; %lu "
                  "parts of last pages written again, %lu last pages written by the GPU",
                  (unsigned long)v[PG_N], (unsigned long)(v[PG_KIB] >> 10),
                  (unsigned long)(v[PG_HOT] >> 10), (unsigned long)v[PG_MAPS],
                  (unsigned long)(v[PG_US] / v[PG_MAPS]), (unsigned long)v[PG_MAX_US],
                  (unsigned long)v[PG_OUTS], (unsigned long)v[PG_ROUNDS],
                  (unsigned long)v[PG_VAIN], (unsigned long)v[PG_FAILS],
                  (unsigned long)v[PG_STALE], (unsigned long)v[PG_TAILS],
                  (unsigned long)v[PG_WROTE]);
}
