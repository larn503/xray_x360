#ifndef XR_R1_STATIC_SCENE_ASSETS_XBOX_H
#define XR_R1_STATIC_SCENE_ASSETS_XBOX_H

#if defined(_XBOX) && defined(XR_R1_STATIC_SCENE)
#include "../Shader.h"
class IRender_Visual;
class CPortal;
class CSector;

// Explicit asset owner for the bounded native static-scene target. It holds
// real engine shaders/visuals and level.geom buffers; no IRender_interface
// implementation or placeholder methods are involved.
class xrR1StaticAssets {
public:
    typedef svector<D3DVERTEXELEMENT9, MAXD3DDECLLENGTH + 1> declaration;
    xr_vector<declaration> DCL;
    xr_vector<IDirect3DVertexBuffer9*> VB;
    xr_vector<IDirect3DIndexBuffer9*> IB;
    xr_vector<ref_shader> Shaders;
    xr_vector<IRender_Visual*> Visuals; // borrowed; the scene owns each node once
    xr_vector<CPortal*> Portals; // borrowed; original-scene owner deletes them
    xr_vector<CSector*> Sectors;

    CPortal* getPortal(unsigned id) { R_ASSERT(id<Portals.size() && Portals[id]);return Portals[id]; }
    CSector* getSector(unsigned id) { R_ASSERT(id<Sectors.size() && Sectors[id]);return Sectors[id]; }

    IRender_Visual* getVisual(unsigned id) {
        R_ASSERT(id<Visuals.size() && Visuals[id]);return Visuals[id];
    }

    IDirect3DVertexBuffer9* getVB(unsigned int id) {
        R_ASSERT(id < VB.size()); return VB[id];
    }
    IDirect3DIndexBuffer9* getIB(unsigned int id) {
        R_ASSERT(id < IB.size()); return IB[id];
    }
    D3DVERTEXELEMENT9* getVB_Format(unsigned int id) {
        R_ASSERT(id < DCL.size()); return DCL[id].begin();
    }
    ref_shader getShader(unsigned int id) {
        R_ASSERT(id < Shaders.size() && Shaders[id]); return Shaders[id];
    }
};

xrR1StaticAssets& xr_r1_static_assets();
void xr_r1_bind_static_assets(xrR1StaticAssets* assets);

#endif
#endif
