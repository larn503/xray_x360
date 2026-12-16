// One GPU allocation per original index buffer. Source identity, base indices
// and LE index format stay the same for the entire level lifetime.
static bool retainIndices;
static u32 retainedBytes, stagedBytes, missingBytes, retainedDraws, failedSources;
static void create_resident(Source& s) {
    if (!retainIndices) return;
    if (FAILED(HW.pDevice->CreateIndexBuffer(2*s.count,D3DUSAGE_WRITEONLY,D3DFMT_LE_INDEX16,
            D3DPOOL_MANAGED,&s.resident,0))) {++failedSources;return;}
    void* memory=NULL;
    if (FAILED(s.resident->Lock(0,0,&memory,0))) {
        s.resident->Release();s.resident=NULL;++failedSources;return;
    }
    s.mapping=static_cast<BYTE*>(memory);
}
static void stage_page(const Source& s,u32 local,const BYTE* payload,u32 bytes) {
    if(!s.mapping) return;
    Page& p=pages[s.firstPage+local];
    if(p.staged) return;
    CopyMemory(s.mapping+local*pageBytes,payload,bytes);
    p.staged=true;stagedBytes+=bytes;
}
static void finish_residents() {
    if (!retainIndices || pages.empty()) return;
    const u32 saved=stream->tell();
    for(u32 i=0;i<sources.size();++i) {
        Source& s=sources[i];
        if(!s.mapping) continue;
        for(u32 offset=0;offset<2*s.count;offset+=pageBytes) {
            if(pages[s.firstPage+offset/pageBytes].staged) continue;
            const u32 bytes=_min(pageBytes,2*s.count-offset);
            stream->seek(s.position+offset);stream->r(s.mapping+offset,bytes);
            missingBytes+=bytes;
        }
        s.mapping=NULL;
        if(FAILED(s.resident->Unlock())) {s.resident->Release();s.resident=NULL;++failedSources;}
        else retainedBytes+=2*s.count;
    }
    stream->seek(saved);
}
static void close_residents() {
    Msg("R1_FULL_INDICES enabled=%u sources=%u bytes=%u staged=%u missing=%u draws=%u fallback=%u",
        retainIndices,sources.size(),retainedBytes,stagedBytes,missingBytes,retainedDraws,failedSources);
    for(u32 i=0;i<sources.size();++i) {
        IDirect3DIndexBuffer9* buffer=sources[i].resident;
        if(buffer){buffer->BlockUntilNotBusy();buffer->Release();}
    }
    retainIndices=false;retainedBytes=stagedBytes=missingBytes=retainedDraws=failedSources=0;
}
