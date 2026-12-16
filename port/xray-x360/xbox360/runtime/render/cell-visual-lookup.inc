// Included in the XCEL loader after visual_ids. The table is built with the
// level's registrations and released when that exact level is unloaded.
using namespace cell_visual_lookup;

struct VisualLookupEntry {
    const IRender_Visual* visual;
    u32 id;
};

static std::vector<VisualLookupEntry> visual_lookup;
static Stats visual_lookup_stats;
static Mode visual_lookup_mode;
static bool time_lookups = true;

static void begin_visual_lookup()
{
    if (visual_lookup_mode < Use) return;
    u32 count = 0;
    for (u32 id=0; id+1<visual_starts.size(); ++id)
        count += visual_starts[id] != visual_starts[id+1];
    // Larger custom levels keep their original tree rather than an unbounded table.
    if (!count || count>32768) return;
    u32 capacity = 2;
    while (capacity < count*2) capacity *= 2;
    visual_lookup.resize(capacity);
    visual_lookup_stats.capacity = capacity;
}

static u32 visual_bucket(const IRender_Visual* visual)
{
    const u32 key = u32(reinterpret_cast<ULONG_PTR>(visual)) >> 4;
    return ((key ^ (key>>15))*0x9e3779b1u) & (visual_lookup_stats.capacity-1);
}

static void insert_visual_lookup(const IRender_Visual* visual,u32 id)
{
    if (visual_lookup.empty() || visual_lookup_mode==Verify)
        visual_ids.insert(std::make_pair(visual,id));
    if (visual_lookup.empty()) {
        if (visual_lookup_mode) visual_lookup_stats.entries = visual_ids.size();
        return;
    }
    const u32 mask = visual_lookup_stats.capacity-1;
    for (u32 at=visual_bucket(visual);; at=(at+1)&mask) {
        VisualLookupEntry& entry = visual_lookup[at];
        if (entry.visual==visual) return;
        if (!entry.visual) {
            entry.visual=visual;
            entry.id=id;
            ++visual_lookup_stats.entries;
            return;
        }
    }
}

static u32 find_visual_in_tree(const IRender_Visual* visual)
{
    const std::map<const IRender_Visual*,u32>::const_iterator it = visual_ids.find(visual);
    return it == visual_ids.end() ? absent : it->second;
}

static u32 find_visual_lookup(const IRender_Visual* visual)
{
    if (visual_lookup_mode==Off) return find_visual_in_tree(visual);
    LARGE_INTEGER start = {}, end = {};
    const bool timed = time_lookups;
    if (timed) QueryPerformanceCounter(&start);
    u32 id = absent, probes = 0;
    if (visual_lookup.empty()) {
        id=find_visual_in_tree(visual);
    } else {
        const u32 mask = visual_lookup_stats.capacity-1;
        for (u32 at=visual_bucket(visual);; at=(at+1)&mask) {
            const VisualLookupEntry& entry = visual_lookup[at];
            ++probes;
            if (!entry.visual) break;
            if (entry.visual==visual) { id=entry.id; break; }
        }
    }
    if (timed) QueryPerformanceCounter(&end);
    if (visual_lookup_mode==Verify && probes) {
        const u32 expected = find_visual_in_tree(visual);
        ++visual_lookup_stats.compared;
        if (id!=expected) {
            ++visual_lookup_stats.mismatches;
            FATAL("XCEL visual index differs from the original lookup");
            id=expected;
        }
    }
    ++visual_lookup_stats.calls;
    visual_lookup_stats.dense += probes!=0;
    visual_lookup_stats.missing += id==absent;
    visual_lookup_stats.probes += probes;
    if (timed) visual_lookup_stats.ticks += end.QuadPart-start.QuadPart;
    return id;
}

static void close_visual_lookup()
{
    std::vector<VisualLookupEntry>().swap(visual_lookup);
    visual_lookup_stats.capacity = 0;
    visual_lookup_stats.entries = 0;
}
