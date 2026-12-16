//---------------------------------------------------------------------------
#include 	"stdafx.h"
#pragma hdrstop

#ifdef _XBOX
#include "../xbox360/runtime/render/atp-visual-load.h"
#include "../xbox360/runtime/render/atp-motion-load.h"

#include "../xbox360/runtime/simulation/spawn-resources.h"
#endif
#include 	"SkeletonMotions.h"
#ifdef _XBOX
#include "skeleton_motion_stream_xbox.h"
#include "../xbox360/runtime/session/packed-motion-rotation.h"
#include "../xbox360/runtime/session/rotation-blocks.h"
#endif
#include 	"SkeletonAnimated.h"
#include	"fmesh.h"
#include	"motion.h"

shared_str	s_bones_array_const;
motions_container*	g_pMotionsContainer	= 0;

u16 find_bone_id(vecBones* bones, shared_str nm)
{
	for (u16 i=0; i<(u16)bones->size(); i++)
		if (bones->at(i)->name==nm) return i;
	return BI_NONE;
}

//-----------------------------------------------------------------------
BOOL motions_value::load		(LPCSTR N, IReader *data, vecBones* bones)
{
#ifdef _XBOX
    atp_visual::Scope visual_cost(atp_visual::MotionBank);
#endif

#ifdef _XBOX
    atp_motion::Scope preflight_cost(atp_motion::Preflight);
    using namespace packed_motion_rotation;
    const bool blocked=GetFileAttributesA("game:\\rotation_blocks.flag")!=DWORD(-1);
    LARGE_INTEGER bank_start={};
    if(xr_packed_motion_measure) QueryPerformanceCounter(&bank_start);
    XrSkeletonMotions::ExternalBank external;
    LPCSTR motion_error="unset";
    if(!data)R_ASSERT3(external.open(N,data,motion_error),"Open external OMF",motion_error);
    R_ASSERT2(bones && !bones->empty() && bones->size()<64,"Native motion model bones");
    LPCSTR native_bones[63];
    for(u32 i=0;i<bones->size();++i){R_ASSERT2(bones->at(i),"Native motion bone pointer");native_bones[i]=*bones->at(i)->name;}

    Msg("~ OMF preflight begin: %s",N);
    if(external.streaming()){
        R_ASSERT3(external.prepare(native_bones,u32(bones->size()),motion_error),"Native OMF index",motion_error);
    }else{
        R_ASSERT3(XrSkeletonMotions::preflight(*data,native_bones,u32(bones->size()),motion_error),"Native OMF data",motion_error);
    }
#endif
	m_id						= N;
#ifdef _XBOX
    Msg("~ OMF identity ready: %s",N);
    preflight_cost.finish();
    atp_motion::Scope definition_cost(atp_motion::Definitions);
#endif

	bool bRes					= true;
	// Load definitions
	U16Vec rm_bones				(bones->size(),BI_NONE);
#ifdef _XBOX
    IReader* MP=external.streaming()?external.params_reader():data->open_chunk(OGF_S_SMPARAMS);
#else
	IReader* MP 				= data->open_chunk(OGF_S_SMPARAMS);
#endif

	if (MP)
	{
#ifdef _XBOX
		u16 vers 				= XrSkeletonMotions::read16(*MP);
#else
		u16 vers 				= MP->r_u16();
#endif
		u16 part_bone_cnt		= 0;
		string128 				buf;
		R_ASSERT3				(vers<=xrOGF_SMParamsVersion,"Invalid OGF/OMF version:",N);
		
		// partitions
		u16						part_count;
#ifdef _XBOX
		part_count 				= XrSkeletonMotions::read16(*MP);
#else
		part_count 				= MP->r_u16();
#endif

		for (u16 part_i=0; part_i<part_count; part_i++)
		{
			CPartDef& PART		= m_partition[part_i];
#ifdef _XBOX
            Msg("~ OMF partition %u begin",unsigned(part_i));
#endif
			MP->r_stringZ		(buf,sizeof(buf));
#ifdef _XBOX
            Msg("~ OMF partition name read: %s",buf);
#endif
			PART.Name			= _strlwr(buf);
#ifdef _XBOX
            Msg("~ OMF partition name interned");
#endif
#ifdef _XBOX
			PART.bones.resize	(XrSkeletonMotions::read16(*MP));
#else
			PART.bones.resize	(MP->r_u16());
#endif

			for (xr_vector<u32>::iterator b_it=PART.bones.begin(); b_it<PART.bones.end(); b_it++)
			{
				MP->r_stringZ	(buf,sizeof(buf));
#ifdef _XBOX
				u16 m_idx 		= u16			(XrSkeletonMotions::read32(*MP));
#else
				u16 m_idx 		= u16			(MP->r_u32());
#endif
				*b_it			= find_bone_id	(bones,buf); 
#ifdef _EDITOR
				if (*b_it==BI_NONE){
					bRes		= false;
					Msg			("!Can't find bone: '%s'",buf);
				}
#else
				VERIFY3			(*b_it!=BI_NONE,"Can't find bone:",buf);
#endif
				if (bRes)		rm_bones[m_idx] = u16(*b_it);
			}
			part_bone_cnt		= u16(part_bone_cnt + (u16)PART.bones.size());
		}

#ifdef _EDITOR
		if (part_bone_cnt!=(u16)bones->size()){
			bRes = false;
			Msg("!Different bone count [Object: '%d' <-> Motions: '%d']",bones->size(),part_bone_cnt);
		}
#else
		VERIFY3(part_bone_cnt==(u16)bones->size(),"Different bone count '%s'",N);
#endif
		if (bRes)
		{
			// motion defs (cycle&fx)
#ifdef _XBOX
			u16 mot_count			= XrSkeletonMotions::read16(*MP);
#else
			u16 mot_count			= MP->r_u16();
#endif
            m_mdefs.resize			(mot_count);
#ifdef _XBOX
            Msg("~ OMF definitions allocated: %u",unsigned(mot_count));
#endif

			for (u16 mot_i=0; mot_i<mot_count; mot_i++)
			{
				MP->r_stringZ		(buf,sizeof(buf));
				shared_str nm		= _strlwr		(buf);
#ifdef _XBOX
                u32 dwFlags=XrSkeletonMotions::read32(*MP);
#else
				u32 dwFlags			= MP->r_u32		();
#endif
				CMotionDef&	D		= m_mdefs[mot_i];
                D.Load				(MP,dwFlags,vers);
#ifdef _XBOX
                if(!mot_i)Msg("~ OMF first definition decoded");
#endif
//.             m_mdefs.push_back	(D);
				
				if (dwFlags&esmFX)	
					m_fx.insert		(mk_pair(nm,mot_i));
				else				
					m_cycle.insert	(mk_pair(nm,mot_i));

                m_motion_map.insert	(mk_pair(nm,mot_i));
			}
		}
		MP->close();
	}else
	{
		Debug.fatal	(DEBUG_INFO,"Old skinned model version unsupported! (%s)",N);
	}
	if (!bRes)	return false;

#ifdef _XBOX
    Msg("~ OMF definitions ready");
    definition_cost.finish();
#endif
	// Load animation
    u32 dwCNT=0;
#ifdef _XBOX
    IReader* MS=NULL;
    if(external.streaming()){
        dwCNT=external.count();
    }else{
        MS=data->open_chunk(OGF_S_MOTIONS);
        if(!MS)return false;
        R_ASSERT2(MS->find_chunk(0)==4,"Native motion count chunk");
        dwCNT=XrSkeletonMotions::read32(*MS);
    }
    Msg("~ OMF motion count: %u",unsigned(dwCNT));
#else
	IReader* MS=data->open_chunk(OGF_S_MOTIONS);
	if(!MS)return false;
	MS->r_chunk_safe	(0,&dwCNT,sizeof(dwCNT));
#endif
    VERIFY		(dwCNT<0x3FFF); // MotionID 2 bit - slot, 14 bit - motion index

	// set per bone motion size
	for (u32 i=0; i<bones->size(); i++)
		m_motions[bones->at(i)->name].resize(dwCNT);

#ifdef _XBOX
    // The remap and per-bone vectors stay fixed for the whole bank.
    MotionVec* file_bone_motions[63];
    for(u32 bone=0;bone<bones->size();++bone){
        const u16 target=rm_bones[bone];
        R_ASSERT2(target<bones->size(),"Invalid Xbox motion bone remap");
        file_bone_motions[bone]=&m_motions[bones->at(target)->name];
    }
    xr_vector<CKeyQR> native_rotations;
    xr_vector<u32> compact_rotations;
    u32 compact_rows=0,compact_keys=0,verified_keys=0;
    u32 rotation_buffer_allocations=0;
    IReader record(NULL,0);
    u32 recordDigest=0,largestRecord=0;
    const bool trace_actor_keys=strstr(Core.Params,"-preview_load_memory") &&
        !xr_strcmp(N,"actors\\stalker_animation.omf");
#endif
	// load motions
	for (u16 m_idx=0; m_idx<(u16)dwCNT; m_idx++){
#ifdef _XBOX
        if(trace_actor_keys && (m_idx==0 || m_idx==64 || m_idx%256==0))
            Msg("OMF_KEYS actor_keys_%u",unsigned(m_idx));
#endif
		string128			mname;
#ifdef _XBOX
        atp_motion::Scope record_cost(atp_motion::Records);
        if(external.streaming()){
            R_ASSERT3(external.read_record(m_idx,record,motion_error),"Native OMF keys",motion_error);
            MS=&record;
            if(trace_actor_keys){
                const u32 bytes=u32(record.length());
                if(bytes>largestRecord)largestRecord=bytes;
                recordDigest=recordDigest*16777619u ^ crc32(record.pointer(),bytes);
            }
        }else
#endif
        {
            R_ASSERT(MS->find_chunk(m_idx+1));
        }
#ifdef _XBOX
        record_cost.finish();
#endif
		MS->r_stringZ		(mname,sizeof(mname));
#ifdef _DEBUG        
		// sanity check
		xr_strlwr			(mname);
        accel_map::iterator I= m_motion_map.find(mname); 
        VERIFY3				(I!=m_motion_map.end(),"Can't find motion:",mname);
        VERIFY3				(I->second==m_idx,"Invalid motion index:",mname);
#endif
#ifdef _XBOX
		u32 dwLen			= XrSkeletonMotions::read32(*MS);
#else
		u32 dwLen			= MS->r_u32();
#endif
		for (u32 i=0; i<bones->size(); i++){
#ifdef _XBOX
            CMotion& M=(*file_bone_motions[i])[m_idx];
#else
            u16 bone_id		= rm_bones[i];
			VERIFY2			(bone_id!=BI_NONE,"Invalid remap index.");
			CMotion&		M	= m_motions[bones->at(bone_id)->name][m_idx];
#endif
            M.set_count			(dwLen);
			M.set_flags			(MS->r_u8());
#ifdef _XBOX
            if(!m_idx&&!i)Msg("~ OMF first bone flags ready");
#endif
            
#ifdef _XBOX
            atp_motion::Scope rotation_decode(atp_motion::RotationDecode);
            const u32 rotation_count=M.test_flag(flRKeyAbsent)?1:dwLen;
            const u32 rotation_crc=M.test_flag(flRKeyAbsent)?crc32(MS->pointer(),8):XrSkeletonMotions::read32(*MS);
            const u8* rotation_data=static_cast<const u8*>(MS->pointer());
            if(native_rotations.size()<rotation_count){
                if(native_rotations.capacity()<rotation_count)++rotation_buffer_allocations;
                native_rotations.resize(rotation_count);
            }
            for(u32 key=0;key<rotation_count;++key){
                CKeyQR& q=native_rotations[key];q.x=XrSkeletonMotions::rotation_word(rotation_data,key,0);
                q.y=XrSkeletonMotions::rotation_word(rotation_data,key,1);q.z=XrSkeletonMotions::rotation_word(rotation_data,key,2);
                q.w=XrSkeletonMotions::rotation_word(rotation_data,key,3);
            }
            rotation_decode.finish();
            {
                atp_motion::Scope rotation_pool(atp_motion::RotationPool);
                if(xr_packed_motion_enabled && (blocked ? rotation_blocks::encode(&native_rotations[0],rotation_count,compact_rotations) : encode(&native_rotations[0],rotation_count,compact_rotations))){
                    const u32 bytes=u32(compact_rotations.size())*sizeof(u32);
                    const u32 packed_crc=crc32(&compact_rotations[0],bytes);
                    if(packed_crc){
                        if(xr_packed_motion_verify){
                            for(u32 key=0;key<rotation_count;++key){
                                const CKeyQR actual=rotation_blocks::decode(&compact_rotations[0],key);
                                R_ASSERT2(!memcmp(&actual,&native_rotations[key],sizeof(actual)),"Compact rotation key differs");
                            }
                            verified_keys+=rotation_count;
                        }
                        ++compact_rows;
                        compact_keys+=rotation_count;
                        M._keysR.create(packed_crc,bytes/sizeof(CKeyQR),reinterpret_cast<CKeyQR*>(&compact_rotations[0]));
                    }else M._keysR.create(rotation_crc,rotation_count,&native_rotations[0]);
                }else M._keysR.create(rotation_crc,rotation_count,&native_rotations[0]);
            }
            MS->advance(rotation_count*8);
#else
            if (M.test_flag(flRKeyAbsent))	{
                CKeyQR* r 		= (CKeyQR*)MS->pointer();
				u32 crc_q		= crc32(r,sizeof(CKeyQR));
				M._keysR.create	(crc_q,1,r);
                MS->advance		(1 * sizeof(CKeyQR));
            }else{
                u32 crc_q		= MS->r_u32	();
                M._keysR.create	(crc_q,dwLen,(CKeyQR*)MS->pointer());
                MS->advance		(dwLen * sizeof(CKeyQR));
            }
#endif
            if (M.test_flag(flTKeyPresent))	{
#ifdef _XBOX
                u32 crc_t=XrSkeletonMotions::read32(*MS);
#else
                u32 crc_t		= MS->r_u32	();
#endif
#ifdef _XBOX
                {
                    atp_motion::Scope translation_pool(atp_motion::TranslationPool);
                    M._keysT.create(crc_t,dwLen,(CKeyQT*)MS->pointer());
                }
#else
                M._keysT.create	(crc_t,dwLen,(CKeyQT*)MS->pointer());
#endif
                MS->advance		(dwLen * sizeof(CKeyQT));
#ifdef _XBOX
                XrSkeletonMotions::read_vector(*MS,M._sizeT);
#else
                MS->r_fvector3	(M._sizeT);
#endif
#ifdef _XBOX
                XrSkeletonMotions::read_vector(*MS,M._initT);
#else
                MS->r_fvector3	(M._initT);
#endif
            }else{
#ifdef _XBOX
                XrSkeletonMotions::read_vector(*MS,M._initT);
#else
                MS->r_fvector3	(M._initT);
#endif
            }
		}
	}
//	Msg("Motions %d/%d %4d/%4d/%d, %s",p_cnt,m_cnt, m_load,m_total,m_r,N);
#ifdef _XBOX
    if(xr_packed_motion_measure){
        LARGE_INTEGER finish,frequency;
        QueryPerformanceCounter(&finish);
        QueryPerformanceFrequency(&frequency);
        Msg("CORDON_PACKED_BANK name=%s rows=%u keys=%u verified=%u ticks=%I64u hz=%I64u",
            N,compact_rows,compact_keys,verified_keys,finish.QuadPart-bank_start.QuadPart,frequency.QuadPart);
    }
    if(!external.streaming())MS->close();
    else if(trace_actor_keys)
        Msg("OMF_STREAMED records=%u largest=%u digest=%08x",dwCNT,largestRecord,recordDigest);
    if(trace_actor_keys){
        Msg("OMF_ROTATION_BUFFER rows=%u allocations=%u capacity_bytes=%u",
            dwCNT*u32(bones->size()),rotation_buffer_allocations,u32(native_rotations.capacity())*sizeof(CKeyQR));
        Msg("OMF_KEYS actor_keys_done");
    }
#else
    MS->close();
#endif

	return bRes;
}

MotionVec* motions_value::bone_motions(shared_str bone_name)
{
	BoneMotionMapIt it			= m_motions.find(bone_name); VERIFY(it!=m_motions.end());
	return &it->second;
}
//-----------------------------------
motions_container::motions_container()
{
}
extern shared_str s_bones_array_const;
motions_container::~motions_container()
{
//	clean	(false);
//	clean	(true);
//	dump	();
	VERIFY	(container.empty());
	s_bones_array_const = 0;
}

bool motions_container::has(shared_str key)
{
	return (container.find(key)!=container.end());
}

motions_value* motions_container::dock(shared_str key, IReader *data, vecBones* bones)
{
	motions_value*	result		= 0	;
	SharedMotionsMapIt	I		= container.find	(key);
	if (I!=container.end())		result = I->second;
	if (0==result)				{
#ifdef _XBOX
    spawn_resources::Scope resource_scope(spawn_resources::MotionLoad);
#endif
		// loading motions
#ifndef _XBOX
		VERIFY					(data);
#endif
		result					= xr_new<motions_value>();
		result->m_dwReference	= 0;
		BOOL bres				= result->load	(key.c_str(),data,bones);
		if (bres)				container.insert(mk_pair(key,result));
		else					xr_delete		(result);
	}
	return result;
}
void motions_container::clean(bool force_destroy)
{
	SharedMotionsMapIt it	= container.begin();
	SharedMotionsMapIt _E	= container.end();
	if (force_destroy){
		for (; it!=_E; it++){
			motions_value*	sv = it->second;
			xr_delete		(sv);
		}
		container.clear		();
	}else{
		for (; it!=_E; )	{
			motions_value*	sv = it->second;
			if (0==sv->m_dwReference)	
			{
				SharedMotionsMapIt	i_current	= it;
				SharedMotionsMapIt	i_next		= ++it;
				xr_delete			(sv);
				container.erase		(i_current);
				it					= i_next;
			} else {
				it++;
			}
		}
	}
}
#ifdef _XBOX
extern "C" LPCSTR xr_motion_residency_point;
#endif
void motions_container::dump()
{
#ifdef _XBOX
    if (xr_motion_residency_point) {
        #include "../xbox360/runtime/render/motion-residency-dump.inc"
        return;
    }
#endif
	SharedMotionsMapIt it	= container.begin();
	SharedMotionsMapIt _E	= container.end();
	Log	("--- motion container --- begin:");
	u32 sz					= sizeof(*this);
	for (u32 k=0; it!=_E; k++,it++){
		sz					+= it->second->mem_usage();
		Msg("#%3d: [%3d/%5d Kb] - %s",k,it->second->m_dwReference,it->second->mem_usage()/1024,it->first.c_str());
	}
	Msg ("--- items: %d, mem usage: %d Kb ",container.size(),sz/1024);
	Log	("--- motion container --- end.");
}

//////////////////////////////////////////////////////////////////////////
// High level control
void CMotionDef::Load(IReader* MP, u32 fl, u16 version)
{
#ifdef _XBOX
    R_ASSERT2(version==3,"Native motion definition version");
#endif
	// params
#ifdef _XBOX
	bone_or_part= XrSkeletonMotions::read16(*MP); // bCycle?part_id:bone_id;
#else
	bone_or_part= MP->r_u16(); // bCycle?part_id:bone_id;
#endif
#ifdef _XBOX
	motion		= XrSkeletonMotions::read16(*MP); // motion_id
#else
	motion		= MP->r_u16(); // motion_id
#endif
#ifdef _XBOX
	speed		= Quantize(XrSkeletonMotions::read_float(*MP));
#else
	speed		= Quantize(MP->r_float());
#endif
#ifdef _XBOX
	power		= Quantize(XrSkeletonMotions::read_float(*MP));
#else
	power		= Quantize(MP->r_float());
#endif
#ifdef _XBOX
	accrue		= Quantize(XrSkeletonMotions::read_float(*MP));
#else
	accrue		= Quantize(MP->r_float());
#endif
#ifdef _XBOX
	falloff		= Quantize(XrSkeletonMotions::read_float(*MP));
#else
	falloff		= Quantize(MP->r_float());
#endif
	flags		= (u16)fl;
	if (!(flags&esmFX) && (falloff>=accrue)) falloff = u16(accrue-1);

	if(version>=4)
	{
#ifdef _XBOX
		u32	cnt				= XrSkeletonMotions::read32(*MP);
#else
		u32	cnt				= MP->r_u32();
#endif
        if(cnt>0)
        {
            marks.resize		(cnt);

            for(u32 i=0; i<cnt; ++i)
                marks[i].Load	(MP);
        }
	}
}

bool CMotionDef::StopAtEnd()
{
	return !!(flags&esmStopAtEnd);
}

bool motion_marks::pick_mark(const float& t) const
{
	C_ITERATOR	it		= intervals.begin();
	C_ITERATOR	it_e	= intervals.end();

	for( ;it!=it_e; ++it)
	{
		if( (*it).first<=t && (*it).second>=t )
			return true;
		
		if((*it).first>t)
			break;
	}
	return false;
}

void motion_marks::Load(IReader* R)
{
	xr_string 			tmp;
	R->r_string			(tmp);
    name				= tmp.c_str();
	u32 cnt				= R->r_u32();
	intervals.resize	(cnt);
	for(u32 i=0; i<cnt; ++i)
	{
		interval& item		= intervals[i];
		item.first			= R->r_float();
		item.second			= R->r_float();
	}
}
#ifdef _EDITOR
void motion_marks::Save(IWriter* W)
{
	W->w_string			(name.c_str());
	u32 cnt				= intervals.size();
    W->w_u32			(cnt);
	for(u32 i=0; i<cnt; ++i)
	{
		interval& item		= intervals[i];
		W->w_float			(item.first);
		W->w_float			(item.second);
	}
}
#endif
