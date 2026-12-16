// Included inside index_residency after the level's source and bank declarations.
namespace visible_indices {
static GroupReads group;
static const R_dsgraph::_NormalItem* items;
static u32 count;
static bool measuring;
static IndexWindowCost direct,planned;
static u32 initial[3], accepted, attempts, hits, mismatches;
static u64 baseTotals[3],actualTotals[3];

static void finish() {
    if (measuring) {
        u32 end[3];
        IndexWindowCost state;
        if (!geometry_index_snapshot(stream,&state,end)) ++mismatches;
        else {
            const u32 expected[]={planned.reads,planned.seeks,planned.bytes};
            const u32 ordinary[]={direct.reads,direct.seeks,direct.bytes};
            for (u32 i=0;i<3;++i) {
                const u32 measured=end[i]-initial[i];
                if (measured!=expected[i]) ++mismatches;
                actualTotals[i]+=measured; baseTotals[i]+=ordinary[i];
                if(i==1){groupWork[2]+=ordinary[i];groupWork[3]+=measured;}
                if(i==2){groupWork[10]+=ordinary[i];groupWork[11]+=measured;}
            }
        }
    }
    measuring=false; items=NULL; count=0; group.reset();
}

static void stage(IDirect3DIndexBuffer9* current,u32 first,u32 n) {
    GroupTimer timer(groupWork[5]);
    const R_dsgraph::_NormalItem* visible=items;
    items=NULL;
    if (!geometry_index_snapshot(stream,&direct,initial)) return;
    bool reached=false;
    u32 budget=GroupReads::capacity();
    IndexWindowCost ordinary=direct;
    for (u32 i=0;i<count;++i) {
        IRender_Visual* visual=visible[i].pVisual;
        // Normal visuals pass these exact index bounds to xr_set_level_geometry_xbox.
        if (visual->Type!=MT_NORMAL && !(preview_batch_reads() && visual->Type==MT_PROGRESSIVE)) continue;
        Fvisual* mesh=static_cast<Fvisual*>(visual);
        if (!mesh->rm_geom) continue;
        IDirect3DIndexBuffer9* ib=mesh->rm_geom->ib;
        const u32 begin=mesh->iBase,length=mesh->iCount;
        if (!reached) {
            if (ib!=current || begin!=first || length!=n) continue;
            reached=true;
        }
        const u32 id=find(ib);
        if (id==sources.size()) continue;
        const Source& source=sources[id];
        if (source.resident) continue;
        if (!length || begin>source.count || length>source.count-begin) continue;
        const LocationMap::const_iterator entry=locations.find(std::make_pair(id,begin));
        if (entry!=locations.end()) {
            const Location& loc=entry->second;
            if (loc.count>=length && (loc.bank==bankLimit ||
                (loc.bank<active && banks[loc.bank].generation==loc.generation))) continue;
        }
        const u32 pos=source.position+2*begin, bytes=2*length;
        u32 unused=0;
        if (smallRanges.locate(pos,bytes,unused)) continue;
        if (bytes>budget || group.count==GroupReads::maxItems) break;
        group.add(pos,bytes); ordinary.demand(pos,bytes); budget-=bytes;
    }
    if (group.count<2) return;
    ++attempts;
    // Sort only the read list. A draw still requests its own range in original order.
    std::sort(group.wanted,group.wanted+group.count);
    const bool batch=preview_batch_reads();
    const u32 gaps[]={GroupReads::maxGap,0,8192,16384,32768};
    planned=ordinary;
    GroupReads::Range runs[GroupReads::maxItems];
    for(u32 g=0;g<(batch?5u:1u);++g) {
        IndexWindowCost trial=direct;
        u32 used=0,n=0,i=0;
        while(i<group.count) {
            const u32 begin=group.wanted[i].first;
            u32 end=group.wanted[i++].end;
            while(i<group.count) {
                const GroupReads::Range& next=group.wanted[i];
                if(next.first>end && next.first-end>gaps[g])break;
                const u32 last=_max(end,next.end);
                if(last-begin>GroupReads::capacity()-used)break;
                end=last;++i;
            }
            if(end-begin>GroupReads::capacity()-used){n=0;break;}
            GroupReads::Range& r=runs[n++];
            r.first=begin;r.end=end;r.offset=used;used+=end-begin;
            trial.demand(begin,end-begin);
        }
        if(!n)continue;
        if(batch ? !trial.betterBatch(planned,ordinary) :
            (trial.seeks>=ordinary.seeks || trial.bytes>ordinary.bytes || trial.reads>ordinary.reads))continue;
        planned=trial;group.readyCount=n;
        CopyMemory(group.ready,runs,n*sizeof(GroupReads::Range));
    }
    if (!group.readyCount){group.reset();return;}
    ++accepted;measuring=true;timer.stop();
    for (u32 j=0;j<group.readyCount;++j) {
        const GroupReads::Range& range=group.ready[j];
        stream->seek(range.first);stream->r(group.bytes+range.offset,range.end-range.first);
    }
}

static const BYTE* read(IDirect3DIndexBuffer9* ib,u32 first,u32 n,u32 pos) {
    if (items) stage(ib,first,n);
    if (!measuring) return NULL;
    direct.demand(pos,2*n);
    const BYTE* bytes=group.lookup(pos,2*n);
    if (bytes) ++hits;
    else planned.demand(pos,2*n);
    return bytes;
}
}
extern "C" void xr_index_group_begin(const R_dsgraph::_NormalItem* items,u32 n) {
    visible_indices::items=preview_index_groups() ? items : NULL;
    visible_indices::count=n;
}
extern "C" void xr_index_group_end() { visible_indices::finish(); }
