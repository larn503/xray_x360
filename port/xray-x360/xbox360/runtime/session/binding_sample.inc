namespace {
struct StreamBindingSample {
    u64 draws, sampled, changes, noSource, nonZeroOffset, queryTicks;
    u32 sampler;
    bool enabled;
};
static StreamBindingSample bindingSample;
}

extern "C" void xr_begin_cordon_bind_sample(bool enabled)
{
    ZeroMemory(&bindingSample,sizeof(bindingSample));
    bindingSample.sampler=360;
    bindingSample.enabled=enabled;
}

extern "C" void xr_end_cordon_bind_sample(u64* out)
{
    out[0]=bindingSample.draws; out[1]=bindingSample.sampled; out[2]=bindingSample.changes;
    out[3]=bindingSample.noSource; out[4]=bindingSample.nonZeroOffset; out[5]=bindingSample.queryTicks;
    bindingSample.enabled=false;
}

static void sample_binding(const SGeometry& binding)
{
    if (!bindingSample.enabled) return;
    ++bindingSample.draws;
    bindingSample.sampler=bindingSample.sampler*1664525u+1013904223u;
    if (bindingSample.sampler >> 28) return;

    const u64 started=stamp();
    IDirect3DVertexBuffer9* bound=NULL;
    UINT offset=0, stride=0;
    HW.pDevice->GetStreamSource(0,&bound,&offset,&stride);
    ++bindingSample.sampled;
    bindingSample.noSource+=bound==NULL;
    bindingSample.nonZeroOffset+=offset!=0;
    bindingSample.changes+=bound!=binding.vb || stride!=binding.vb_stride;
    // The linked SDK getter calls D3DResource_AddRef when it returns a non-null buffer.
    if (bound) bound->Release();
    bindingSample.queryTicks+=stamp()-started;
}
