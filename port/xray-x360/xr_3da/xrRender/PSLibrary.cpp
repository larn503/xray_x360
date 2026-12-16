//----------------------------------------------------
// file: PSLibrary.cpp
//----------------------------------------------------
#include "stdafx.h"
#ifdef _XBOX
#include "../../xrCore/xr_lifetime_storage_xbox.h"
#endif
#pragma hdrstop
#ifdef _XBOX
#include "particle_definition_reader.h"
#endif

#include "PSLibrary.h"
#include "ParticleEffect.h"

#define _game_data_			"$game_data$"

bool ped_sort_pred	(const PS::CPEDef* a, 	const PS::CPEDef* b)	{	return xr_strcmp(a->Name(),b->Name())<0;}
bool pgd_sort_pred	(const PS::CPGDef* a, 	const PS::CPGDef* b)	{	return xr_strcmp(a->m_Name,b->m_Name)<0;}

bool ped_find_pred	(const PS::CPEDef* a, 	LPCSTR b)				{	return xr_strcmp(a->Name(),b)<0;}
bool pgd_find_pred	(const PS::CPGDef* a, 	LPCSTR b)				{	return xr_strcmp(a->m_Name,b)<0;}
//----------------------------------------------------
void CPSLibrary::OnCreate()
{
	string_path fn;
    FS.update_path(fn,_game_data_,PSLIB_FILENAME);
	if (FS.exist(fn)){
#ifdef _XBOX
        R_ASSERT3(Load(fn), "Required native particle library failed", fn);
#else
    	if (!Load(fn)) Msg("PS Library: Unsupported version.");
#endif
    }else{
#ifdef _XBOX
        R_ASSERT3(false, "Required native particle library missing", fn);
#else
    	Msg("Can't find file: '%s'",fn);
#endif
    }
	for (PS::PEDIt e_it = m_PEDs.begin(); e_it!=m_PEDs.end(); e_it++)
    	(*e_it)->CreateShader();
}
 
void CPSLibrary::OnDestroy()
{
#ifdef _XBOX
    PS::PEDIt e_it;
    for (e_it = m_PEDs.begin(); e_it!=m_PEDs.end(); e_it++)
#else
	for (PS::PEDIt e_it = m_PEDs.begin(); e_it!=m_PEDs.end(); e_it++)
#endif
    	(*e_it)->DestroyShader();

	for (e_it = m_PEDs.begin(); e_it!=m_PEDs.end(); e_it++)
		xr_delete	(*e_it);
	m_PEDs.clear	();

	for (PS::PGDIt g_it = m_PGDs.begin(); g_it!=m_PGDs.end(); g_it++)
		xr_delete	(*g_it);
	m_PGDs.clear	();
#ifdef _XBOX
    xr_release_storage_xbox(m_PEDs);xr_release_storage_xbox(m_PGDs);
    Msg("XBOX_PARTICLE_STORAGE_RELEASE containers=2");
#endif
}
//----------------------------------------------------
PS::PEDIt CPSLibrary::FindPEDIt(LPCSTR Name)
{
	if (!Name) return m_PEDs.end();
#ifdef _EDITOR
	for (PS::PEDIt it=m_PEDs.begin(); it!=m_PEDs.end(); it++)
    	if (0==xr_strcmp((*it)->Name(),Name)) return it;
	return m_PEDs.end();
#else
	PS::PEDIt I = std::lower_bound(m_PEDs.begin(),m_PEDs.end(),Name,ped_find_pred);
	if (I==m_PEDs.end() || (0!=xr_strcmp((*I)->m_Name,Name)))	return m_PEDs.end();
	else														return I;
#endif
}

PS::CPEDef* CPSLibrary::FindPED(LPCSTR Name)
{
	PS::PEDIt it = FindPEDIt(Name);
    return (it==m_PEDs.end())?0:*it;
}

PS::PGDIt CPSLibrary::FindPGDIt(LPCSTR Name)
{
	if (!Name) return m_PGDs.end();
#ifdef _EDITOR
	for (PS::PGDIt it=m_PGDs.begin(); it!=m_PGDs.end(); it++)
    	if (0==xr_strcmp((*it)->m_Name,Name)) return it;
	return m_PGDs.end();
#else
	PS::PGDIt I = std::lower_bound(m_PGDs.begin(),m_PGDs.end(),Name,pgd_find_pred);
	if (I==m_PGDs.end() || (0!=xr_strcmp((*I)->m_Name,Name)))	return m_PGDs.end();
	else														return I;
#endif
}

PS::CPGDef* CPSLibrary::FindPGD(LPCSTR Name)
{
	PS::PGDIt it = FindPGDIt(Name);
    return (it==m_PGDs.end())?0:*it;
}

void CPSLibrary::RenamePED(PS::CPEDef* src, LPCSTR new_name)
{
	R_ASSERT(src&&new_name&&new_name[0]);
	src->SetName(new_name);
}

void CPSLibrary::RenamePGD(PS::CPGDef* src, LPCSTR new_name)
{
	R_ASSERT(src&&new_name&&new_name[0]);
	src->SetName(new_name);
}

void CPSLibrary::Remove(const char* nm)
{
	PS::PEDIt it = FindPEDIt(nm);
	if (it!=m_PEDs.end()){
		(*it)->DestroyShader();
		xr_delete		(*it);
		m_PEDs.erase	(it);
	}else{
		PS::PGDIt it = FindPGDIt(nm);
		if (it!=m_PGDs.end()){
			xr_delete	(*it);
			m_PGDs.erase(it);
		}
	}
}
//----------------------------------------------------

bool CPSLibrary::Load(const char* nm)
{
#ifdef _XBOX
    IReader* F = FS.r_open(nm);
    if (!F) { Msg("! Native particle library open failed: %s", nm); return false; }
    XrParticleDefinitions::Library view; LPCSTR error = "unset";
    if (!XrParticleDefinitions::reader(*F, view, error, XrParticleDefinitions::library)) {
        Msg("! Native particle library rejected: %s (%s)", error, nm);
        FS.r_close(F); return false;
    }
    CPSLibrary acquired;
    bool valid = true;
    // Full file was checked before acquiring actual shared strings/definitions.
    for (u32 section = 0; section < 2 && valid; ++section) {
        const XrParticleDefinitions::Span bytes = section ? view.groups : view.effects;
        u32 at = 0;
        while (at < bytes.bytes) {
            u32 id; XrParticleDefinitions::Span object;
            R_ASSERT3(XrParticleDefinitions::detail::header(bytes, at, id, object, error),
                "Particle library immutable input changed", error);
            IReader child((void*)object.data, object.bytes);
            if (!section) {
                PS::CPEDef* def = xr_new<PS::CPEDef>();
                if (def->Load(child)) acquired.m_PEDs.push_back(def);
                else { xr_delete(def); valid = false; break; }
            } else {
                PS::CPGDef* def = xr_new<PS::CPGDef>();
                if (def->Load(child)) acquired.m_PGDs.push_back(def);
                else { xr_delete(def); valid = false; break; }
            }
        }
    }
    FS.r_close(F);
    std::sort(acquired.m_PEDs.begin(), acquired.m_PEDs.end(), ped_sort_pred);
    std::sort(acquired.m_PGDs.begin(), acquired.m_PGDs.end(), pgd_sort_pred);
    for (u32 i = 1; i < acquired.m_PEDs.size(); ++i)
        if (!xr_strcmp(acquired.m_PEDs[i-1]->Name(), acquired.m_PEDs[i]->Name())) valid = false;
    for (u32 i = 1; i < acquired.m_PGDs.size(); ++i)
        if (!xr_strcmp(acquired.m_PGDs[i-1]->m_Name, acquired.m_PGDs[i]->m_Name)) valid = false;
    if (!valid) {
        Msg("! Native particle library definition/duplicate-name failure: %s", nm);
        acquired.OnDestroy(); return false;
    }
    OnDestroy();
    m_PEDs.swap(acquired.m_PEDs); m_PGDs.swap(acquired.m_PGDs);
    return true;
#else
	IReader*	F			= FS.r_open(nm);
	bool bRes 				= true;
    R_ASSERT(F->find_chunk(PS_CHUNK_VERSION));
    u16 ver					= F->r_u16();
    if (ver!=PS_VERSION) return false;
    // second generation
    IReader* OBJ;
    OBJ			 			= F->open_chunk(PS_CHUNK_SECONDGEN);
    if (OBJ){
        IReader* O   		= OBJ->open_chunk(0);
        for (int count=1; O; count++) {
            PS::CPEDef*	def	= xr_new<PS::CPEDef>();
            if (def->Load(*O)) m_PEDs.push_back(def);
            else{ bRes = false; xr_delete(def); }
            O->close();
            if (!bRes)	break;
            O 			= OBJ->open_chunk(count);
        }
        OBJ->close();
    }
    // second generation
    OBJ 					= F->open_chunk(PS_CHUNK_THIRDGEN);
    if (OBJ){
        IReader* O   		= OBJ->open_chunk(0);
        for (int count=1; O; count++) {
            PS::CPGDef*	def	= xr_new<PS::CPGDef>();
            if (def->Load(*O)) m_PGDs.push_back(def);
            else{ bRes = false; xr_delete(def); }
            O->close();
            if (!bRes) break;
            O 			= OBJ->open_chunk(count);
        }
        OBJ->close();
    }

    // final
	FS.r_close			(F);

	std::sort			(m_PEDs.begin(),m_PEDs.end(),ped_sort_pred);
	std::sort			(m_PGDs.begin(),m_PGDs.end(),pgd_sort_pred);
   
    return bRes;
#endif
}
//----------------------------------------------------
void CPSLibrary::Reload()
{
	OnDestroy();
    OnCreate();
	Msg( "PS Library was succesfully reloaded." );
}
//----------------------------------------------------

