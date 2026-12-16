// The userdata suffix stays linked in the same order throughout propagation.
// New userdata is prepended. A black or already finalized node cannot become
// eligible before atomic ends. Records never survive that collection's sweep.
enum { userdata_span_min = 8, userdata_span_limit = 256 };
typedef struct UserdataSpan {
    GCObject *first, *last;
    unsigned count;
} UserdataSpan;

static struct {
    global_State *owner;
    GCObject *cursor;
    UserdataSpan pending;
    UserdataSpan spans[userdata_span_limit];
    unsigned count, read;
    UserdataSpanStats stats;
} userdata_span;

extern unsigned __int64 xr_state_gc_stamp(void);

static void forget_userdata_spans(global_State *g) {
    if (userdata_span.owner == g) userdata_span.owner = NULL;
}

static void retain_userdata_span(void) {
    if (userdata_span.pending.count >= userdata_span_min) {
        userdata_span.spans[userdata_span.count++] = userdata_span.pending;
        ++userdata_span.stats.spans;
    }
    userdata_span.pending.count = 0;
}

void xr_userdata_span_prepare(lua_State *L, unsigned budget) {
    global_State *g = G(L);
    unsigned __int64 start, elapsed;
    lua_lock(L);
    if (g->gcstate != GCSpropagate ||
        (userdata_span.owner && userdata_span.owner != g)) {
        lua_unlock(L);
        return;
    }
    start = xr_state_gc_stamp();
    if (!userdata_span.owner) {
        userdata_span.owner = g;
        userdata_span.cursor = g->mainthread->next;
        userdata_span.count = userdata_span.read = userdata_span.pending.count = 0;
    }
    if (userdata_span.cursor && userdata_span.count < userdata_span_limit) {
        ++userdata_span.stats.advances;
        while (budget-- && userdata_span.cursor && userdata_span.count < userdata_span_limit) {
            GCObject *node = userdata_span.cursor;
            userdata_span.cursor = node->gch.next;
            ++userdata_span.stats.inspected;
            if (!iswhite(node) || isfinalized(gco2u(node))) {
                if (!userdata_span.pending.count) userdata_span.pending.first = node;
                userdata_span.pending.last = node;
                ++userdata_span.pending.count;
                ++userdata_span.stats.eligible;
            } else {
                retain_userdata_span();
            }
        }
        if (!userdata_span.cursor && userdata_span.count < userdata_span_limit)
            retain_userdata_span();
    }
    elapsed = xr_state_gc_stamp() - start;
    userdata_span.stats.prepare_ticks += elapsed;
    if (elapsed > userdata_span.stats.peak_prepare) userdata_span.stats.peak_prepare = elapsed;
    lua_unlock(L);
}

static GCObject *skip_userdata_span(GCObject *curr) {
    const UserdataSpan *span;
    if (userdata_span.read == userdata_span.count) return NULL;
    span = &userdata_span.spans[userdata_span.read];
    if (span->first != curr) return NULL;
    ++userdata_span.read;
    userdata_span.stats.skipped += span->count;
    ++userdata_span.stats.used;
    return span->last;
}

void xr_userdata_span_snapshot(UserdataSpanStats *out) {
    *out = userdata_span.stats;
}

void xr_userdata_span_reset_stats(void) {
    memset(&userdata_span.stats, 0, sizeof(userdata_span.stats));
}
