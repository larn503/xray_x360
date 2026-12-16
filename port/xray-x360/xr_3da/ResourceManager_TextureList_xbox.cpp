#include "stdafx.h"
#pragma hdrstop
#ifdef _XBOX
#include "ResourceManager.h"

static bool texture_stage_less_xbox(const std::pair<u32, ref_texture>& left,
    const std::pair<u32, ref_texture>& right)
{
    return left.first < right.first;
}

STextureList* CResourceManager::_CreateTextureList(STextureList& source)
{
    std::sort(source.begin(), source.end(), texture_stage_less_xbox);
    for (u32 index = 0; index < lst_textures.size(); ++index) {
        STextureList* existing = lst_textures[index];
        if (source.equal(*existing)) return existing;
    }
    STextureList* list = xr_new<STextureList>(source);
    list->dwFlags |= xr_resource_flagged::RF_REGISTERED;
    lst_textures.push_back(list);
    return list;
}

void CResourceManager::_DeleteTextureList(const STextureList* list)
{
    if (!(list->dwFlags & xr_resource_flagged::RF_REGISTERED)) return;
    for (xr_vector<STextureList*>::iterator it = lst_textures.begin();
        it != lst_textures.end(); ++it) {
        if (*it == list) {
            lst_textures.erase(it);
            return;
        }
    }
    Msg("! ERROR: Failed to find compiled list of textures");
}
#endif
