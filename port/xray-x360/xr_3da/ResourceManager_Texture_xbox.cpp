#include "stdafx.h"
#pragma hdrstop
#ifdef _XBOX
#include "ResourceManager.h"
#include "device.h"
#include "texture_format_discovery.h"

void fix_texture_name(LPSTR name);

// Static UI widgets obtain their surface through the normal first bind.
// Keep fonts, the HUD, loading screens and timed formats on the original path.
bool xr_is_world_material(LPCSTR);
bool xr_alife_draw_material(LPCSTR name)
{
    if (!strstr(Core.Params,"-session_alife_new")) return false;
    if (xr_is_world_material(name) || !_strnicmp(name,"lmap#",5)) return true;
    const char* slash=strpbrk(name,"\\/");
    if (!slash) return false;
    const char* const groups[]={"terrain","wpn","artifact","human","detail","monsters"};
    const size_t length=slash-name;
    for(unsigned i=0;i<sizeof(groups)/sizeof(groups[0]);++i)
        if(strlen(groups[i])==length && !_strnicmp(name,groups[i],length)) return true;
    return false;
}

bool xr_pfx_demand_enabled() {
    static const bool enabled=GetFileAttributesA("game:\\cordon_pfx_eager.flag")==DWORD(-1);
    return enabled;
}
bool xr_preview_ui_on_first_bind(LPCSTR name)
{
    if (!strstr(Core.Params,"-session_preview_cycle") && !strstr(Core.Params,"-session_alife_new")) return false;
    const char* slash=strpbrk(name,"\\/");
    if (xr_alife_draw_material(name)) {
        string_path resolved;
        return xr_texture_format::discover(FS,name,resolved)==xr_texture_format::regular;
    }
    if (!slash) return false;
    const size_t group=slash-name;
    const bool ui=group==2 && !_strnicmp(name,"ui",2);
    const bool map=group==3 && (!_strnicmp(name,"map",3) || !_strnicmp(name,"pda",3));
    const bool pfx=xr_pfx_demand_enabled() && group==3 && !_strnicmp(name,"pfx",3) && strstr(Core.Params,"-session_alife_new");
    if (!ui && !map && !pfx) return false;
    LPCSTR leaf=slash+1;
    if (ui && (!_strnicmp(leaf,"ui_font",7) || !_strnicmp(leaf,"ui_hud",6) ||
        !_strnicmp(leaf,"ui_load",7))) return false;
    string_path resolved;
    return xr_texture_format::discover(FS,name,resolved)==xr_texture_format::regular;
}

CTexture* CResourceManager::_CreateTexture(LPCSTR name)
{
    R_ASSERT(name && name[0]);
    if (0 == xr_strcmp(name, "null")) return NULL;

    string_path normalized;
    strcpy_s(normalized, name);
    fix_texture_name(normalized);

    map_TextureIt existing = m_textures.find(normalized);
    if (existing != m_textures.end()) return existing->second;

    CTexture* texture = xr_new<CTexture>();
    texture->dwFlags |= xr_resource_flagged::RF_REGISTERED;
    m_textures.insert(mk_pair(texture->set_name(normalized), texture));
    texture->Preload();
    if (Device.b_is_Ready && !bDeferredLoad && !xr_preview_ui_on_first_bind(normalized)) texture->Load();
    return texture;
}

void CResourceManager::_DeleteTexture(const CTexture* texture)
{
    if (!(texture->dwFlags & xr_resource_flagged::RF_REGISTERED)) return;
    map_Texture::iterator existing = m_textures.find(*texture->cName);
    if (existing != m_textures.end()) {
        m_textures.erase(existing);
        return;
    }
    Msg("! ERROR: Failed to find texture surface '%s'", *texture->cName);
}
#endif
