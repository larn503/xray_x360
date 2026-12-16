// The hot queue contains pages that have been requested at least twice.
// Only the PCM cache owner touches the queues. All links live in cache_line.
namespace pcm_reuse {
struct Queue {
    cache_line* head;
    cache_line* tail;

    void remove(cache_line* line)
    {
        if (line->prev) line->prev->next=line->next; else head=line->next;
        if (line->next) line->next->prev=line->prev; else tail=line->prev;
    }
    void push(cache_line* line)
    {
        line->prev=0;
        line->next=head;
        if (head) head->prev=line; else tail=line;
        head=line;
    }
};
struct Policy {
    Queue recent, hot;
    u32 count,limit;
    // The owner allocates one byte per line immediately after this header.
    u8* membership() { return reinterpret_cast<u8*>(this+1); }

    void reset(cache_line* first, u32 lines)
    {
        recent.head=first; recent.tail=first+lines-1;
        hot.head=hot.tail=0;
        count=0; limit=lines/2;
        ZeroMemory(membership(),lines);
    }
    void hit(cache_line* line)
    {
        if (membership()[line->id]) {
            if (hot.head!=line) { hot.remove(line); hot.push(line); }
            return;
        }
        recent.remove(line);
        hot.push(line);
        membership()[line->id]=1;
        if (++count>limit) {
            cache_line* demoted=hot.tail;
            hot.remove(demoted);
            recent.push(demoted);
            membership()[demoted->id]=0;
            --count;
        }
    }
    cache_line* resident_victim() const
    {
        cache_line* line=recent.tail;
        while (line && !line->data) line=line->prev;
        if (!line) line=hot.tail;
        return line;
    }
    void reuse(cache_line* line)
    {
        if (membership()[line->id]) {
            hot.remove(line); membership()[line->id]=0; --count;
        } else {
            recent.remove(line);
        }
        recent.push(line);
    }
};
}
