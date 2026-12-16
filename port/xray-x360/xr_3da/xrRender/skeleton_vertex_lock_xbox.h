#pragma once
#ifdef _XBOX

// XDK supports whole VB locks; the engine's base/count are vertex units.
template<class Vertex>
inline HRESULT xr_skeleton_lock_vertices_xbox(IDirect3DVertexBuffer9* buffer,
    unsigned base,unsigned count,Vertex** vertices)
{
    if(!vertices)return E_POINTER;
    *vertices=NULL;
    if(!buffer || !count)return E_INVALIDARG;
    D3DVERTEXBUFFER_DESC desc;
    HRESULT result=buffer->GetDesc(&desc);
    if(FAILED(result))return result;
    const unsigned capacity=desc.Size/sizeof(Vertex);
    if(base>capacity || count>capacity-base)return E_INVALIDARG;
    void* mapped=NULL;
    result=buffer->Lock(0,0,&mapped,D3DLOCK_READONLY);
    if(FAILED(result))return result;
    if(!mapped){buffer->Unlock();return E_FAIL;}
    *vertices=static_cast<Vertex*>(mapped)+base;
    return S_OK;
}
#endif
