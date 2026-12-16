/* One engine script VM owns the outstanding level request. Lua still owns its
** GC threshold and collector state. A yield only occurs after luaC_step. */
static struct {
  global_State *owner;
  lu_mem initial_bytes;
  unsigned age;
  LevelGcSliceStats stats;
} level_slice;

static void begin_explicit_step(global_State *g, int data) {
  lu_mem a = (cast(lu_mem, data) << 10);
  g->GCthreshold = a <= g->totalbytes ? g->totalbytes - a : 0;
}

static void replace_level_request(global_State *g) {
  if (g != level_slice.owner) return;
  level_slice.owner = NULL;
  ++level_slice.stats.replaced;
}

void xr_lua_gc_slice_closed(lua_State *L) {
  if (G(L) != level_slice.owner) return;
  level_slice.owner = NULL;
  ++level_slice.stats.closed;
}

void xr_lua_gc_slice_snapshot(LevelGcSliceStats *out) {
  *out = level_slice.stats;
  out->pending = level_slice.owner != NULL;
}

int xr_lua_gc_slice_reset(void) {
  if (level_slice.owner) return 0;
  memset(&level_slice.stats, 0, sizeof(level_slice.stats));
  return 1;
}

int xr_lua_gc_sliced(lua_State *L, int data, unsigned __int64 budget, unsigned max_steps) {
  unsigned steps = 0, multiplier = 1;
  unsigned __int64 deadline = 0;
  int complete = 0;
  global_State *g;
  lua_lock(L);
  g = G(L);
  ++level_slice.stats.calls;
  if (level_slice.owner && level_slice.owner != g) {
    ++level_slice.stats.foreign;
    lua_unlock(L);
    return lua_gc(L, LUA_GCSTEP, data);
  }
  if (level_slice.owner) {
    ++level_slice.stats.resumed;
  } else {
    level_slice.owner = g;
    level_slice.initial_bytes = g->totalbytes;
    level_slice.age = 0;
    begin_explicit_step(g, data);
    ++level_slice.stats.started;
  }
  if (budget) {
    if (level_slice.age >= 8) multiplier = 3;
    else if (level_slice.age >= 4) multiplier = 2;
    deadline = xr_lua_gc_slice_clock() + budget * multiplier;
  }
  while (level_slice.owner == g && g->GCthreshold <= g->totalbytes) {
    luaC_step(L);
    ++steps;
    if (g->GCthreshold > g->totalbytes || level_slice.owner != g) break;
    if (max_steps && steps == max_steps) break;
    if (deadline && (steps & 7u) == 0 && xr_lua_gc_slice_clock() >= deadline) {
      const int grown = g->totalbytes > level_slice.initial_bytes &&
          g->totalbytes - level_slice.initial_bytes >= 2u * 1024u * 1024u;
      if (!grown && !xr_lua_gc_slice_low_memory()) break;
      ++level_slice.stats.pressure;
      deadline = 0;
    }
  }
  level_slice.stats.inner_steps += steps;
  if (level_slice.owner == g) {
    if (g->GCthreshold > g->totalbytes) {
      level_slice.owner = NULL;
      ++level_slice.stats.completed;
      complete = g->gcstate == GCSpause;
    } else {
      ++level_slice.stats.yielded;
      ++level_slice.age;
      if (level_slice.age > level_slice.stats.peak_age)
        level_slice.stats.peak_age = level_slice.age;
    }
  }
  lua_unlock(L);
  return complete;
}
