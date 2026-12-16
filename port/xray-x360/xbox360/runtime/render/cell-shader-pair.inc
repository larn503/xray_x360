// Only the XCEL fragment loop owns this state. Never retain a device-binding
// assumption across visuals, diagnostic overlays, or generated passes.
namespace cell_shader_pair {
    Mode mode;
    bool measure_calls = true;
    Stats stats;
    static IDirect3DVertexShader9* bound_vs;
    static IDirect3DPixelShader9* bound_ps;

    static void invalidate()
    {
        bound_vs = NULL;
        bound_ps = NULL;
    }

    void begin()
    {
        invalidate();
        ++stats.depth;
        ++stats.scopes;
    }

    void end()
    {
        invalidate();
        --stats.depth;
    }

    static u64 clock()
    {
        LARGE_INTEGER ticks;
        QueryPerformanceCounter(&ticks);
        return ticks.QuadPart;
    }

    static bool bind_both(IDirect3DVertexShader9* vs, IDirect3DPixelShader9* ps)
    {
        return SUCCEEDED(HW.pDevice->SetVertexShader(vs)) && SUCCEEDED(HW.pDevice->SetPixelShader(ps));
    }

    static bool match_device(IDirect3DVertexShader9* expected_vs, IDirect3DPixelShader9* expected_ps)
    {
        IDirect3DVertexShader9* vs = NULL;
        IDirect3DPixelShader9* ps = NULL;
        const bool correct = SUCCEEDED(HW.pDevice->GetVertexShader(&vs)) &&
            SUCCEEDED(HW.pDevice->GetPixelShader(&ps)) && vs==expected_vs && ps==expected_ps;
        _RELEASE(vs);
        _RELEASE(ps);
        return correct;
    }

    static bool bind_native(IDirect3DVertexShader9* vs, IDirect3DPixelShader9* ps)
    {
        if (stats.depth!=1) return bind_both(vs,ps);
        const bool timed = measure_calls;
        const u64 start = timed ? clock() : 0;
        ++stats.native;
        const bool repeated = bound_vs==vs && bound_ps==ps;
        stats.repeated += repeated;
        if (repeated && mode>=Use) {
            if (timed) stats.native_ticks += clock()-start;
            if (mode==Verify) {
                ++stats.checked;
                if (!match_device(vs,ps)) {
                    ++stats.mismatch;
                    invalidate();
                    return bind_both(vs,ps);
                }
            }
            ++stats.skipped;
            return true;
        }
        const bool ok = bind_both(vs,ps);
        if (ok) {
            bound_vs = vs;
            bound_ps = ps;
        } else invalidate();
        if (timed) stats.native_ticks += clock()-start;
        return ok;
    }
}

extern "C" void xr_cell_shader_snapshot(cell_shader_pair::Stats& out)
{
    out = cell_shader_pair::stats;
}
