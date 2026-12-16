// Recently reused native pages may outlive their GPU bank. The renderer
// owns this cache, and admits a page only after a second real upload request.
enum { historyWays = 4, historySets = 64, historySlots = historyWays*historySets };
struct HistorySlot {
    u32 offset, lastUse;
};
static HistorySlot historySlotsBySet[historySlots];
static BYTE historySeen[(maxPages+7)/8];
static BYTE* historyMemory;
static u32 historyTick;
static u64 historyHits, historyKept;

static void history_open()
{
    if (!strstr(Core.Params, "-r1_prepared_bank_history"))
        return;
    historyMemory = static_cast<BYTE*>(VirtualAlloc(NULL, historySlots*slotBytes,
        MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    if (!historyMemory)
        Msg("R1_PREPARED_HISTORY_RAM_FAILURE stage=allocate");
}

static void history_close()
{
    if (!historyMemory)
        return;
    Msg("R1_PREPARED_HISTORY_RAM bytes=%u hits=%I64u admissions=%I64u",
        unsigned(historySlots*slotBytes), historyHits, historyKept);
    VirtualFree(historyMemory, 0, MEM_RELEASE);
    historyMemory = NULL;
    historyTick = 0;
    historyHits = historyKept = 0;
    memset(historySlotsBySet, 0, sizeof(historySlotsBySet));
    memset(historySeen, 0, sizeof(historySeen));
}

static u32 history_set(u32 offset)
{
    return ((offset-payloadStart)/slotBytes % historySets)*historyWays;
}

static HistorySlot* history_find(u32 offset)
{
    if (!historyMemory)
        return NULL;
    const u32 start = history_set(offset);
    for (u32 i = start; i < start+historyWays; ++i)
        if (historySlotsBySet[i].offset == offset)
            return &historySlotsBySet[i];
    return NULL;
}

static const BYTE* history_read(u32 offset)
{
    HistorySlot* entry = history_find(offset);
    if (!entry)
        return NULL;
    entry->lastUse = ++historyTick;
    ++historyHits;
    return historyMemory + (entry-historySlotsBySet)*slotBytes;
}

static void history_remember(u32 index, const BYTE* data)
{
    if (!historyMemory)
        return;
    const u32 offset = directory[index].offset;
    if (history_find(offset))
        return;
    BYTE& seen = historySeen[index/8];
    const BYTE bit = BYTE(1u << (index%8));
    if (!(seen & bit)) {
        seen |= bit;
        return;
    }
    const u32 start = history_set(offset);
    u32 victim = start;
    for (u32 i = start+1; i < start+historyWays; ++i)
        if (historySlotsBySet[i].lastUse < historySlotsBySet[victim].lastUse)
            victim = i;
    CopyMemory(historyMemory+victim*slotBytes, data, slotBytes);
    historySlotsBySet[victim].offset = offset;
    historySlotsBySet[victim].lastUse = ++historyTick;
    ++historyKept;
}
