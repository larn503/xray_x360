#include "stdafx.h"
#pragma hdrstop
#ifdef _XBOX
#include "TextureDescrManager.h"

shared_str CTextureDescrMngr::GetBumpName(const shared_str& name) const
{
    map_TD::const_iterator found = m_texture_details.find(name);
    if (found != m_texture_details.end() && found->second.m_spec)
        return found->second.m_spec->m_bump_name;
    return "";
}

float CTextureDescrMngr::GetMaterial(const shared_str& name) const
{
    map_TD::const_iterator found = m_texture_details.find(name);
    if (found != m_texture_details.end() && found->second.m_spec)
        return found->second.m_spec->m_material;
    return 1.0f;
}
#endif
