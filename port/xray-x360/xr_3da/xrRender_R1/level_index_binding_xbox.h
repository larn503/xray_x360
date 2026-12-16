#pragma once

// A null callback leaves standalone R1 and independently owned meshes resident.
struct xr_level_index_binding {
    u32 (*count)(IDirect3DIndexBuffer9*);
    const BYTE* (*read)(IDirect3DIndexBuffer9*,u32,u32,xr_vector<BYTE>&);
    bool (*resolve)(IDirect3DIndexBuffer9*&,u32,u32,u32&,u32&);
};
__declspec(selectany) xr_level_index_binding xr_level_indices_xbox = {0,0,0};

class xr_level_index_view {
    IDirect3DIndexBuffer9* locked;
    xr_vector<BYTE> scratch;
public:
    xr_level_index_view() : locked(0) {}
    ~xr_level_index_view() { if (locked) locked->Unlock(); }
    const BYTE* open(IDirect3DIndexBuffer9* ib, u32 first, u32 count)
    {
        if (xr_level_indices_xbox.count && xr_level_indices_xbox.count(ib))
            return xr_level_indices_xbox.read(ib,first,count,scratch);
        void* base = 0;
        if (FAILED(ib->Lock(0,0,&base,D3DLOCK_READONLY))) return 0;
        locked = ib;
        return base ? static_cast<const BYTE*>(base) + first*2 : 0;
    }
    bool close()
    {
        if (!locked) return true;
        const HRESULT result = locked->Unlock();
        locked = 0;
        return SUCCEEDED(result);
    }
};
