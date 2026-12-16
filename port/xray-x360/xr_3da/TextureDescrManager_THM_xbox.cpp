#include "stdafx.h"
#pragma hdrstop
#ifdef _XBOX
#include "TextureDescrManager.h"
#include "../xrCore/xr_le_reader.h"

extern float r__dtex_range;
void fix_texture_thm_name(LPSTR name);

#include "detail_scaler_xbox.h"

void CTextureDescrMngr::LoadTHM()
{
    FS_FileSet files;
    FS.file_list(files, "$game_textures$", FS_ListFiles, "*.thm");
    Msg("count of .thm files=%d", files.size());
    for (FS_FileSetIt it = files.begin(); it != files.end(); ++it) {
        string_path path;
        FS.update_path(path, "$game_textures$", it->name.c_str());
        IReader* reader = FS.r_open(path);
        if (!reader) continue;

        // The original manager consumes THM_CHUNK_TYPE before Load(). Its
        // payload is a little-endian u32 on disk even though IReader is native.
        const u32 type_size = reader->find_chunk(THM_CHUNK_TYPE);
        const u32 thumbnail_type = type_size == 4 ?
            xr_read_le32(static_cast<const u8*>(reader->pointer())) : 0;
        (void)thumbnail_type;
        STextureParams params;
        const bool valid = type_size == 4 && params.LoadXbox(*reader);
        FS.r_close(reader);
        if (!valid) {
            Msg("skipping invalid .thm chunk layout");
            continue;
        }

        string_path name;
        strcpy_s(name, it->name.c_str());
        fix_texture_thm_name(name);
        // Preserve the original manager's format comparison and override
        // ordering. This is intentionally the same condition as Windows.
        if (STextureParams::ttImage == params.fmt ||
            STextureParams::ttTerrain == params.fmt ||
            STextureParams::ttNormalMap == params.fmt) {
            texture_desc& desc = m_texture_details[name];
            if (params.detail_name.size() &&
                params.flags.is_any(STextureParams::flDiffuseDetail |
                    STextureParams::flBumpDetail)) {
                if (desc.m_assoc) {xr_detail_scaler_xbox::destroy(desc.m_assoc->cs);xr_delete(desc.m_assoc);}
                desc.m_assoc = xr_new<texture_assoc>();
                desc.m_assoc->detail_name = params.detail_name;
                desc.m_assoc->cs = xr_new<xr_detail_scaler_xbox>(params.detail_scale);
                desc.m_assoc->usage = 0;
                if (params.flags.is(STextureParams::flDiffuseDetail))
                    desc.m_assoc->usage |= 1 << 0;
                if (params.flags.is(STextureParams::flBumpDetail))
                    desc.m_assoc->usage |= 1 << 1;
            }
            if (desc.m_spec) xr_delete(desc.m_spec);
            desc.m_spec = xr_new<texture_spec>();
            desc.m_spec->m_material = params.material + params.material_weight;
            if (params.bump_mode == STextureParams::tbmUse)
                desc.m_spec->m_bump_name = params.bump_name;
        }
    }
}

void CTextureDescrMngr::Load()
{
    LoadLTX();
    LoadTHM();
}
#endif
