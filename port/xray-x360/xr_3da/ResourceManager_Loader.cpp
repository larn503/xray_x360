#include "stdafx.h"
#pragma hdrstop

#include "ResourceManager.h"
#include "blenders\blender.h"
#ifdef _XBOX
#include "shader_library_le.h"
#include "blenders/blender_description_le.h"
#endif


#ifndef XR_R1_STATIC_SCENE
// The bounded target registers native C++ materials explicitly. Legacy
// shaders.xr/Lua device creation remains with the full renderer target.
void	CResourceManager::OnDeviceDestroy(BOOL )
{
	if (Device.b_is_Ready)				return;
#ifdef _XBOX
    ClearLegacyPrograms_xbox();
#endif
	m_textures_description.UnLoad		();
//.	xr_delete			(m_description);

	// Matrices
	for (map_Matrix::iterator m=m_matrices.begin(); m!=m_matrices.end(); m++)	{
		R_ASSERT		(1==m->second->dwReference);
		xr_delete		(m->second);
	}
	m_matrices.clear	();
    
	// Constants
	for (map_Constant::iterator c=m_constants.begin(); c!=m_constants.end(); c++)
	{
		R_ASSERT		(1==c->second->dwReference);
		xr_delete		(c->second);
	}
	m_constants.clear	();

   	// Release blenders
	for (map_BlenderIt b=m_blenders.begin(); b!=m_blenders.end(); b++)
	{
		xr_free				((char*&)b->first);
		IBlender::Destroy	(b->second);
	}
	m_blenders.clear	();

	// destroy TD
	for (map_TDIt _t=m_td.begin(); _t!=m_td.end(); _t++)
	{
		xr_free		((char*&)_t->first);
		xr_free		((char*&)_t->second.T);
		xr_delete	(_t->second.cs);
	}
	m_td.clear		();

	// scripting
#ifndef _EDITOR
	LS_Unload				();
#endif
}

void	CResourceManager::OnDeviceCreate	(IReader* F)
{
	if (!Device.b_is_Ready) return;
#ifdef _XBOX
    xr_shader_library_info checked;
    const char* reason=NULL;
    if(!xr_preflight_shader_library_le(F,&checked,&reason)) {
        Msg("! Invalid native shader library: %s",reason?reason:"unknown");
        FATAL("Invalid native shader library");return;
    }
    Msg("* Native shader preflight: constants=%u matrices=%u blenders=%u properties=%u editor=%u",
        checked.constants,checked.matrices,checked.blenders,checked.properties,checked.editor_names);
#endif

	string256	name;

#ifndef _EDITOR
	// scripting
	LS_Load					();
#endif
	IReader*	fs			= 0;
	// Load constants
 	fs	 		  			= F->open_chunk	(0);
	if (fs){
		while (!fs->eof())	{
			fs->r_stringZ	(name,sizeof(name));
			CConstant*	C	= _CreateConstant	(name);
			C->Load			(fs);
		}
		fs->close			();
	}

	// Load matrices
    fs						= F->open_chunk(1);
	if (fs){
		while (!fs->eof())	{
			fs->r_stringZ	(name,sizeof(name));
			CMatrix*	M	= _CreateMatrix	(name);
			M->Load			(fs);
		}
		fs->close			();
	}

	// Load blenders
    fs						= F->open_chunk	(2);
	if (fs){
		IReader*	chunk	= NULL;
		int			chunk_id= 0;

		while ((chunk=fs->open_chunk(chunk_id))!=NULL){
			CBlender_DESC	desc;
#ifdef _XBOX
            xr_blender_description_fields fields;
            if(!xr_read_blender_description_le(*chunk,&fields)) {
                chunk->close();fs->close();FATAL("Invalid native shader description");return;
            }
            desc.CLS=(CLASS_ID(fields.class_high)<<32)|fields.class_low;
            CopyMemory(desc.cName,fields.name,sizeof(desc.cName));
            CopyMemory(desc.cComputer,fields.computer,sizeof(desc.cComputer));
            desc.cTime=fields.timestamp;desc.version=fields.version;
#else
			chunk->r		(&desc,sizeof(desc));
#endif
			IBlender*		B = IBlender::Create(desc.CLS);
			if	(0==B)
			{
#ifdef _XBOX
                chunk->close();fs->close();FATAL("Native R1 factory rejected a preflighted shader class");return;
#endif
				Msg				("! Renderer doesn't support blender '%s'",desc.cName);
			}
			else
			{
				if	(B->getDescription().version != desc.version)
				{
					Msg			("! Version conflict in shader '%s'",desc.cName);
				}

				chunk->seek		(0);
				B->Load			(*chunk,desc.version);
#ifdef _XBOX
                if(!chunk->eof()) {
                    IBlender::Destroy(B);chunk->close();fs->close();
                    FATAL("Native shader Load left trailing data");return;
                }
#endif

				std::pair<map_BlenderIt, bool> I =  m_blenders.insert	(mk_pair(xr_strdup(desc.cName),B));
				R_ASSERT2		(I.second,"shader.xr - found duplicate name!!!");
			}
			chunk->close	();
			chunk_id		+= 1;
		}
		fs->close();
	}

	m_textures_description.Load				();
/*
	// Load detail textures association
	string256		fname;		
	FS.update_path	(fname,"$game_textures$","textures.ltx");
	LPCSTR	Iname	= fname;
	if (FS.exist(Iname))
	{
		xr_delete		(m_description);
		m_description	= xr_new<CInifile>	(Iname);
		CInifile&	ini	= *m_description;
		if (ini.section_exist("association"))
		{
			CInifile::Sect& 	data = ini.r_section("association");
			for (CInifile::SectIt I=data.begin(); I!=data.end(); I++)	
			{
				texture_detail			D;
				string256				T;
				float					s;

				CInifile::Item& item	= *I;
				sscanf					(*item.second,"%[^,],%f",T,&s);

				//
				D.T				= xr_strdup				(T);
				D.cs			= xr_new<cl_dt_scaler>	(s);
				LPSTR N			= xr_strdup				(*item.first);
				m_td.insert		(mk_pair(N,D));
			}
		}
	}
*/
}

void	CResourceManager::OnDeviceCreate	(LPCSTR shName)
{
#ifdef _EDITOR
	if (!FS.exist(shName)) return;
#endif

	// Check if file is compressed already
	string32	ID			= "shENGINE";
	string32	id;
	IReader*	F			= FS.r_open(shName);
#ifdef _XBOX
    if(!F){FATAL("Native shader library is missing");return;}
    if(F->length()<8){FS.r_close(F);FATAL("Native shader library is too short");return;}
#endif
	R_ASSERT2	(F,shName);
	F->r		(&id,8);
	if (0==strncmp(id,ID,8))
	{
#ifdef _XBOX
        FS.r_close(F);
#endif
		FATAL				("Unsupported blender library. Compressed?");
#ifdef _XBOX
        return;
#endif
	}
	OnDeviceCreate			(F);
	FS.r_close				(F);
}

#endif

void CResourceManager::StoreNecessaryTextures()
{
	if (!m_necessary.empty())
		return;
	
	map_TextureIt it			= m_textures.begin();
	map_TextureIt it_e			= m_textures.end();

	for (;it!=it_e;++it)
	{
		LPCSTR texture_name		= it->first;
		if(strstr(texture_name,"\\levels\\"))	continue;
		if(!strchr(texture_name,'\\'))			continue;

		ref_texture				T;
		T.create				(texture_name);
		m_necessary.push_back	(T);
		
	}
}

void CResourceManager::DestroyNecessaryTextures()
{
	m_necessary.clear			();
}
