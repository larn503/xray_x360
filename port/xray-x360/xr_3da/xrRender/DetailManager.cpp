// DetailManager.cpp: implementation of the CDetailManager class.
//
//////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#pragma hdrstop

#include "DetailManager.h"
#include "cl_intersect.h"
#ifdef _XBOX
#include "../../xrCore/xr_le_reader.h"
#include "../../xrCore/stream_reader.h"
#endif

#ifdef _EDITOR
#	include "ESceneClassList.h"
#	include "Scene.h"
#	include "SceneObject.h"
#	include "igame_persistent.h"
#	include "environment.h"
#else
#	include "..\igame_persistent.h"
#	include "..\environment.h"
#endif

const float dbgOffset			= 0.f;
const int	dbgItems			= 128;

//--------------------------------------------------- Decompression
static int magic4x4[4][4] =
{
 	{ 0, 14,  3, 13},
	{11,  5,  8,  6},
	{12,  2, 15,  1},
	{ 7,  9,  4, 10}
};

void bwdithermap	(int levels, int magic[16][16])
{
	/* Get size of each step */
    float N = 255.0f / (levels - 1);

	/*
	* Expand 4x4 dither pattern to 16x16.  4x4 leaves obvious patterning,
	* and doesn't give us full intensity range (only 17 sublevels).
	*
	* magicfact is (N - 1)/16 so that we get numbers in the matrix from 0 to
	* N - 1: mod N gives numbers in 0 to N - 1, don't ever want all
	* pixels incremented to the next level (this is reserved for the
	* pixel value with mod N == 0 at the next level).
	*/

    float	magicfact = (N - 1) / 16;
    for ( int i = 0; i < 4; i++ )
		for ( int j = 0; j < 4; j++ )
			for ( int k = 0; k < 4; k++ )
				for ( int l = 0; l < 4; l++ )
					magic[4*k+i][4*l+j] =
					(int)(0.5 + magic4x4[i][j] * magicfact +
					(magic4x4[k][l] / 16.) * magicfact);
}
//--------------------------------------------------- Decompression

void CDetailManager::SSwingValue::lerp(const SSwingValue& A, const SSwingValue& B, float f)
{
	float fi	= 1.f-f;
	amp1		= fi*A.amp1  + f*B.amp1;
	amp2		= fi*A.amp2  + f*B.amp2;
	rot1		= fi*A.rot1  + f*B.rot1;
	rot2		= fi*A.rot2  + f*B.rot2;
	speed		= fi*A.speed + f*B.speed;
}
//---------------------------------------------------

//////////////////////////////////////////////////////////////////////
// Construction/Destruction
//////////////////////////////////////////////////////////////////////

CDetailManager::CDetailManager	()
{
	dtFS 		= 0;
	dtSlots		= 0;
	soft_Geom	= 0;
	hw_Geom		= 0;
	hw_BatchSize= 0;
	hw_VB		= 0;
	hw_IB		= 0;
#ifdef _XBOX
	m_frame_calc = m_frame_rendered = 0;
	slot_stream = NULL;
	row_reads = 0;
#endif
}

CDetailManager::~CDetailManager	()
{

}
/*
*/
#ifdef _XBOX
#ifndef _EDITOR

namespace {
    void read_detail_slot_xbox(const u8* bytes, DetailSlot& slot)
    {
        const u32 low=xr_read_le32(bytes), high=xr_read_le32(bytes+4);
        slot.y_base=low&0xfff;
        slot.y_height=(low>>12)&0xff;
        slot.id0=(low>>20)&0x3f;
        slot.id1=low>>26;
        slot.id2=high&0x3f;
        slot.id3=(high>>6)&0x3f;
        slot.c_dir=(high>>12)&0xf;
        slot.c_hemi=(high>>16)&0xf;
        slot.c_r=(high>>20)&0xf;
        slot.c_g=(high>>24)&0xf;
        slot.c_b=high>>28;
        for (u32 part=0; part<4; ++part) {
            const u16 value=xr_read_le16(bytes+8+2*part);
            slot.palette[part].a0=value&0xf;
            slot.palette[part].a1=(value>>4)&0xf;
            slot.palette[part].a2=(value>>8)&0xf;
            slot.palette[part].a3=value>>12;
        }
    }
}

// Align small reads in both directions so a backward miss does not refill the
// large forward-only archive window. Four rows fit evenly in the cache ring.
struct DetailRowIO {
    u32 start, end, reads, longest_bytes;
    u64 bytes, ticks, longest;

    void refill(u32 offset, u32 file_size, u32 window)
    {
        start = offset;
        end = offset+_min(file_size-offset,window);
        ++reads;
        bytes += end-start;
    }

    void read(u32 offset, u32 count, u32 file_size, u32 window)
    {
        if (offset < start || offset > end)
            refill(offset,file_size,window);
        while (offset+count > end)
            refill(end,file_size,window);
    }
};
static DetailRowIO detail_row_io;

static u64 detail_row_tick()
{
    LARGE_INTEGER time;
    QueryPerformanceCounter(&time);
    return time.QuadPart;
}

static const u32 detail_band_rows = 4;
static const u32 detail_band_max_bytes = 64 * 1024;
static const u32 detail_legacy_window_bytes = 1024 * 1024;

static bool detail_row_band_flag()
{
    return true;
}

static u32 detail_stream_window(u32 row_bytes)
{
    // Staged before starting the game. Detail loads run before render registration.
    static const bool enable_bands = detail_row_band_flag();
    if (enable_bands && row_bytes <= detail_band_max_bytes / detail_band_rows)
        return row_bytes * detail_band_rows;
    return detail_legacy_window_bytes;
}

// Load/initial cache setup runs before registration. Runtime queries are serialized
// by the existing detail manager MT lock. The 49 active rows fit in this ring.
DetailSlot& CDetailManager::streamed_slot(u32 x, u32 z)
{
	C_ASSERT(sizeof(DetailSlot)>=16);
	C_ASSERT(detail_cache_rows%detail_band_rows==0);
	const u32 bucket=z%detail_cache_rows;
	if (row_tags[bucket]!=z) {
		const u32 row_bytes=dtH.size_x*16;
		const u32 window=detail_stream_window(row_bytes);
		const bool bands=window<detail_legacy_window_bytes;
		const u32 first=bands?z-z%detail_band_rows:z;
		const u32 count=bands?_min(detail_band_rows,dtH.size_z-first):1;
		const u32 first_bucket=first%detail_cache_rows;
		const u32 slots=count*dtH.size_x;
		DetailSlot* rows=dtSlots+first_bucket*dtH.size_x;
        const u32 previous_reads = detail_row_io.reads;
        const u64 previous_bytes = detail_row_io.bytes;
        detail_row_io.read(first*row_bytes,count*row_bytes,slot_stream->length(),window);
        const u64 read_start = detail_row_tick();
		slot_stream->seek(first*row_bytes);
		u8* bytes=reinterpret_cast<u8*>(rows);
		slot_stream->r(bytes,count*row_bytes);
        if (detail_row_io.reads != previous_reads) {
            const u64 elapsed = detail_row_tick()-read_start;
            detail_row_io.ticks += elapsed;
            if (elapsed > detail_row_io.longest) {
                detail_row_io.longest = elapsed;
                detail_row_io.longest_bytes = u32(detail_row_io.bytes-previous_bytes);
            }
        }
		// Expand backwards in case the native compiler pads DetailSlot.
		for (u32 i=slots; i; --i) {
			u8 disk_slot[16];
			CopyMemory(disk_slot,bytes+(i-1)*16,16);
			read_detail_slot_xbox(disk_slot,rows[i-1]);
		}
		for (u32 i=0; i<count; ++i)
			row_tags[first_bucket+i]=first+i;
		++row_reads;
	}
	return dtSlots[bucket*dtH.size_x+x];
}

/*
void dump	(CDetailManager::vis_list& lst)
{
	for (int i=0; i<lst.size(); i++)
	{
		Msg("%8x / %8x / %8x",	lst[i]._M_start, lst[i]._M_finish, lst[i]._M_end_of_storage._M_data);
	}
}
*/
void CDetailManager::Load		()
{
	// Open file stream
	if (!FS.exist("$level$","level.details"))
	{
		dtFS	= NULL;
		return;
	}

	string_path			fn;
	FS.update_path		(fn,"$level$","level.details");
	dtFS				= FS.r_open(fn);

	// Header
	R_ASSERT2(dtFS,"Cannot open original Xbox detail database");
	IReader* header=dtFS->open_chunk(0);
	R_ASSERT2(header && header->length()==24,"Invalid Xbox detail database header extent");
	const u8* fields=static_cast<const u8*>(header->pointer());
	dtH.version=xr_read_le32(fields);
	dtH.object_count=xr_read_le32(fields+4);
	dtH.offs_x=s32(xr_read_le32(fields+8));
	dtH.offs_z=s32(xr_read_le32(fields+12));
	dtH.size_x=xr_read_le32(fields+16);
	dtH.size_z=xr_read_le32(fields+20);
	header->close();
	R_ASSERT			(dtH.version == DETAIL_VERSION);
	u32 m_count			= dtH.object_count;

	// Models
	IReader* m_fs		= dtFS->open_chunk(1);
	R_ASSERT2(m_fs && m_count>0 && m_count<=DetailSlot::ID_Empty,
		"Invalid Xbox detail model count or chunk");
	for (u32 m_id = 0; m_id < m_count; m_id++)
	{
		CDetail*		dt	= xr_new<CDetail> ();
		IReader* S			= m_fs->open_chunk(m_id);
		dt->Load			(S);
		objects.push_back	(dt);
		S->close			();
	}
	m_fs->close		();

	// Get pointer to database (slots)
	IReader* m_slots	= dtFS->open_chunk(2);
	const u32 slot_bytes=16;
	const u64 slot_count=u64(dtH.size_x)*dtH.size_z;
	R_ASSERT2(m_slots && m_slots->length()>0 && slot_count>0 &&
		u32(m_slots->length())%slot_bytes==0 && slot_count==u32(m_slots->length())/slot_bytes,
		"Invalid Xbox detail grid extent");
	// Include the filesystem window when deciding whether a cache saves memory.
	const u64 cache_slots=u64(dtH.size_x)*detail_cache_rows;
	if (cache_slots<slot_count && (slot_count-cache_slots)*sizeof(DetailSlot)>=2*1024*1024) {
		CStreamReader* file=FS.rs_open(NULL,fn);
		if (file) {
			slot_stream=file->open_chunk(2,detail_stream_window(dtH.size_x*slot_bytes));
			FS.r_close(file);
		}
		if (slot_stream) {
			R_ASSERT2(slot_stream->length()==m_slots->length(),"Xbox detail stream extent changed");
			FillMemory(row_tags,sizeof(row_tags),0xff);
			row_reads=0;
            ZeroMemory(&detail_row_io,sizeof(detail_row_io));
            detail_row_io.end = _min(slot_stream->length(),detail_stream_window(dtH.size_x*slot_bytes));
		}
	}
	dtSlots=xr_alloc<DetailSlot>(slot_stream?u32(cache_slots):u32(slot_count));
	R_ASSERT2(dtSlots,"Cannot allocate native Xbox detail grid");
	const u8* slot_data=static_cast<const u8*>(m_slots->pointer());
	u32 nonempty=0;
	for (u32 i=0; i<slot_count; ++i) {
		DetailSlot checked;
		DetailSlot& slot=slot_stream?checked:dtSlots[i];
		read_detail_slot_xbox(slot_data+i*slot_bytes,slot);
		bool occupied=false;
		for (u32 part=0; part<4; ++part) {
			const u32 id=slot.r_id(part);
			if (id!=DetailSlot::ID_Empty) {
				R_ASSERT2(id<m_count,"Xbox detail grid references an absent model");
				occupied=true;
			}
		}
		if (occupied)
			++nonempty;
	}
	m_slots->close();
	FS.r_close(dtFS);
	Msg("XBOX_DETAIL_STORAGE mode=%s grid_bytes=%u slot_bytes=%u stream_window=%u",
		slot_stream?"rows":"resident",u32(slot_count)*sizeof(DetailSlot),
		(slot_stream?u32(cache_slots):u32(slot_count))*sizeof(DetailSlot),slot_stream?detail_stream_window(dtH.size_x*slot_bytes):0u);
	Msg("XBOX_DETAIL_GRID_IMPORT models=%u width=%u height=%u slots=%u nonempty=%u",
		m_count,dtH.size_x,dtH.size_z,u32(slot_count),nonempty);

	// Initialize 'vis' and 'cache'
	for (u32 i=0; i<3; ++i)	m_visibles[i].resize(objects.size());
	cache_Initialize	();

	// Make dither matrix
	bwdithermap		(2,dither);

	// Hardware specific optimizations
	if (UseVS())	hw_Load		();
	else			soft_Load	();

	// swing desc
	// normal
	swing_desc[0].amp1	= pSettings->r_float("details","swing_normal_amp1");
	swing_desc[0].amp2	= pSettings->r_float("details","swing_normal_amp2");
	swing_desc[0].rot1	= pSettings->r_float("details","swing_normal_rot1");
	swing_desc[0].rot2	= pSettings->r_float("details","swing_normal_rot2");
	swing_desc[0].speed	= pSettings->r_float("details","swing_normal_speed");
	// fast
	swing_desc[1].amp1	= pSettings->r_float("details","swing_fast_amp1");
	swing_desc[1].amp2	= pSettings->r_float("details","swing_fast_amp2");
	swing_desc[1].rot1	= pSettings->r_float("details","swing_fast_rot1");
	swing_desc[1].rot2	= pSettings->r_float("details","swing_fast_rot2");
	swing_desc[1].speed	= pSettings->r_float("details","swing_fast_speed");
}
#endif
#else
#ifndef _EDITOR


/*
void dump	(CDetailManager::vis_list& lst)
{
	for (int i=0; i<lst.size(); i++)
	{
		Msg("%8x / %8x / %8x",	lst[i]._M_start, lst[i]._M_finish, lst[i]._M_end_of_storage._M_data);
	}
}
*/
void CDetailManager::Load		()
{
	// Open file stream
	if (!FS.exist("$level$","level.details"))
	{
		dtFS	= NULL;
		return;
	}

	string_path			fn;
	FS.update_path		(fn,"$level$","level.details");
	dtFS				= FS.r_open(fn);

	// Header
	dtFS->r_chunk_safe	(0,&dtH,sizeof(dtH));
	R_ASSERT			(dtH.version == DETAIL_VERSION);
	u32 m_count			= dtH.object_count;

	// Models
	IReader* m_fs		= dtFS->open_chunk(1);
	for (u32 m_id = 0; m_id < m_count; m_id++)
	{
		CDetail*		dt	= xr_new<CDetail> ();
		IReader* S			= m_fs->open_chunk(m_id);
		dt->Load			(S);
		objects.push_back	(dt);
		S->close			();
	}
	m_fs->close		();

	// Get pointer to database (slots)
	IReader* m_slots	= dtFS->open_chunk(2);
	dtSlots				= (DetailSlot*)m_slots->pointer();
	m_slots->close		();

	// Initialize 'vis' and 'cache'
	for (u32 i=0; i<3; ++i)	m_visibles[i].resize(objects.size());
	cache_Initialize	();

	// Make dither matrix
	bwdithermap		(2,dither);

	// Hardware specific optimizations
	if (UseVS())	hw_Load		();
	else			soft_Load	();

	// swing desc
	// normal
	swing_desc[0].amp1	= pSettings->r_float("details","swing_normal_amp1");
	swing_desc[0].amp2	= pSettings->r_float("details","swing_normal_amp2");
	swing_desc[0].rot1	= pSettings->r_float("details","swing_normal_rot1");
	swing_desc[0].rot2	= pSettings->r_float("details","swing_normal_rot2");
	swing_desc[0].speed	= pSettings->r_float("details","swing_normal_speed");
	// fast
	swing_desc[1].amp1	= pSettings->r_float("details","swing_fast_amp1");
	swing_desc[1].amp2	= pSettings->r_float("details","swing_fast_amp2");
	swing_desc[1].rot1	= pSettings->r_float("details","swing_fast_rot1");
	swing_desc[1].rot2	= pSettings->r_float("details","swing_fast_rot2");
	swing_desc[1].speed	= pSettings->r_float("details","swing_fast_speed");
}
#endif
#endif
void CDetailManager::Unload		()
{
	if (UseVS())	hw_Unload	();
	else			soft_Unload	();

	for (DetailIt it=objects.begin(); it!=objects.end(); it++){
		(*it)->Unload();
		xr_delete		(*it);
    }
	objects.clear		();
	m_visibles[0].clear	();
	m_visibles[1].clear	();
	m_visibles[2].clear	();
#ifdef _XBOX
	if (slot_stream) {
        LARGE_INTEGER frequency;
        QueryPerformanceFrequency(&frequency);
        Msg("XBOX_DETAIL_ROW_IO reads=%u bytes=%I64u ticks=%I64u worst_ticks=%I64u worst_bytes=%u hz=%I64u",
            detail_row_io.reads,detail_row_io.bytes,detail_row_io.ticks,detail_row_io.longest,
            detail_row_io.longest_bytes,frequency.QuadPart);
		Msg("XBOX_DETAIL_CACHE_CLOSE row_reads=%u row_bytes=%u band_rows=%u",row_reads,dtH.size_x*16,
			detail_stream_window(dtH.size_x*16)<detail_legacy_window_bytes?detail_band_rows:1);
		FS.r_close(slot_stream);
	}
	xr_free(dtSlots);
#else
	FS.r_close			(dtFS);
#endif
}

extern ECORE_API float r_ssaDISCARD;

void CDetailManager::UpdateVisibleM()
{
	Fvector		EYE				= Device.vCameraPosition;
	
	CFrustum	View;
	View.CreateFromMatrix		(Device.mFullTransform, FRUSTUM_P_LRTB + FRUSTUM_P_FAR);

	float fade_limit			= dm_fade;	fade_limit=fade_limit*fade_limit;
	float fade_start			= 1.f;		fade_start=fade_start*fade_start;
	float fade_range			= fade_limit-fade_start;
	float		r_ssaCHEAP		= 16*r_ssaDISCARD;

	// Initialize 'vis' and 'cache'
	// Collect objects for rendering
	Device.Statistic->RenderDUMP_DT_VIS.Begin	();
	for (int _mz=0; _mz<dm_cache1_line; _mz++){
		for (int _mx=0; _mx<dm_cache1_line; _mx++){
			CacheSlot1& MS		= cache_level1[_mz][_mx];
			if (MS.empty)		continue;
			u32 mask			= 0xff;
			u32 res				= View.testSAABB		(MS.vis.sphere.P,MS.vis.sphere.R,MS.vis.box.data(),mask);
			if (fcvNone==res)						 	continue;	// invisible-view frustum
			// test slots
			for (int _i=0; _i<dm_cache1_count*dm_cache1_count; _i++){
				Slot*	PS		= *MS.slots[_i];
				Slot& 	S 		= *PS;

				// if slot empty - continue
				if (S.empty)	continue;

				// if upper test = fcvPartial - test inner slots
				if (fcvPartial==res){
					u32 _mask	= mask;
					u32 _res	= View.testSAABB			(S.vis.sphere.P,S.vis.sphere.R,S.vis.box.data(),_mask);
					if (fcvNone==_res)						continue;	// invisible-view frustum
				}
#ifndef _EDITOR
				if (!RImplementation.HOM.visible(S.vis))	continue;	// invisible-occlusion
#endif
				// Add to visibility structures
				if (Device.dwFrame>S.frame){
					// Calc fade factor	(per slot)
					float	dist_sq		= EYE.distance_to_sqr	(S.vis.sphere.P);
					if		(dist_sq>fade_limit)				continue;
					float	alpha		= (dist_sq<fade_start)?0.f:(dist_sq-fade_start)/fade_range;
					float	alpha_i		= 1.f - alpha;
					float	dist_sq_rcp	= 1.f / dist_sq;

					S.frame			= Device.dwFrame+Random.randI(15,30);
					for (int sp_id=0; sp_id<dm_obj_in_slot; sp_id++){
						SlotPart&			sp	= S.G		[sp_id];
						if (sp.id==DetailSlot::ID_Empty)	continue;

						sp.r_items[0].clear_not_free();
						sp.r_items[1].clear_not_free();
						sp.r_items[2].clear_not_free();

						float				R		= objects	[sp.id]->bv_sphere.R;
						float				Rq_drcp	= R*R*dist_sq_rcp;	// reordered expression for 'ssa' calc

						SlotItem			**siIT=&(*sp.items.begin()), **siEND=&(*sp.items.end());
						for (; siIT!=siEND; siIT++){
							SlotItem& Item			= *(*siIT);
							float   scale			= Item.scale_calculated	= Item.scale*alpha_i;
							float	ssa				= scale*scale*Rq_drcp;
							if (ssa < r_ssaDISCARD) continue;
							u32		vis_id			= 0;
							if (ssa > r_ssaCHEAP)	vis_id = Item.vis_ID;
							
							sp.r_items[vis_id].push_back	(*siIT);

//2							visible[vis_id][sp.id].push_back(&Item);
						}
					}
				}
				for (int sp_id=0; sp_id<dm_obj_in_slot; sp_id++){
					SlotPart&			sp	= S.G		[sp_id];
					if (sp.id==DetailSlot::ID_Empty)	continue;
					if (!sp.r_items[0].empty()) m_visibles[0][sp.id].push_back(&sp.r_items[0]);
					if (!sp.r_items[1].empty()) m_visibles[1][sp.id].push_back(&sp.r_items[1]);
					if (!sp.r_items[2].empty()) m_visibles[2][sp.id].push_back(&sp.r_items[2]);
				}
			}
		}
	}
	Device.Statistic->RenderDUMP_DT_VIS.End	();
}

#ifdef _XBOX
namespace {
    enum DetailCost { Synchronize, Draw, CacheUpdate, Visibility, LockWait, DetailCostCount };
    volatile LONG64 detail_ticks[DetailCostCount];

    LONGLONG detail_tick()
    {
        LARGE_INTEGER time;
        QueryPerformanceCounter(&time);
        return time.QuadPart;
    }

    void add_detail_cost(DetailCost cost, LONGLONG start)
    {
        InterlockedExchangeAdd64(&detail_ticks[cost], detail_tick() - start);
    }
}

extern "C" void xr_r1_detail_cost_snapshot(u64 (&out)[5])
{
    for (unsigned i = 0; i < DetailCostCount; ++i)
        out[i] = InterlockedCompareExchange64(&detail_ticks[i], 0, 0);
}
#endif
void CDetailManager::Render	()
{
#ifndef _EDITOR
#ifdef _XBOX
	if (!dtSlots)					return;
#else
	if (0==dtFS)						return;
#endif
	if (!psDeviceFlags.is(rsDetails))	return;
#endif

	// MT
#ifdef _XBOX
    const LONGLONG sync_start = detail_tick();
#endif
	MT_SYNC					();
#ifdef _XBOX
    add_detail_cost(Synchronize, sync_start);
    const LONGLONG draw_start = detail_tick();
#endif

	Device.Statistic->RenderDUMP_DT_Render.Begin	();

	float factor			= g_pGamePersistent->Environment().wind_strength_factor;
	swing_current.lerp		(swing_desc[0],swing_desc[1],factor);

	RCache.set_CullMode		(CULL_NONE);
	RCache.set_xform_world	(Fidentity);
	if (UseVS())			hw_Render	();
	else					soft_Render	();
	RCache.set_CullMode		(CULL_CCW);
	Device.Statistic->RenderDUMP_DT_Render.End	();
#ifdef _XBOX
    add_detail_cost(Draw, draw_start);
#endif
	m_frame_rendered		= Device.dwFrame;
}

void __stdcall	CDetailManager::MT_CALC		()
{
#ifndef _EDITOR
	if (0==RImplementation.Details)		return;	// possibly deleted
#ifdef _XBOX
	if (!dtSlots)					return;
#else
	if (0==dtFS)						return;
#endif
	if (!psDeviceFlags.is(rsDetails))	return;
#endif    

#ifdef _XBOX
    const LONGLONG lock_start = detail_tick();
#endif
	MT.Enter					();
#ifdef _XBOX
    add_detail_cost(LockWait, lock_start);
#endif
	if (m_frame_calc!=Device.dwFrame)	
		if ((m_frame_rendered+1)==Device.dwFrame) //already rendered
		{
			Fvector		EYE				= Device.vCameraPosition;
			int s_x	= iFloor			(EYE.x/dm_slot_size+.5f);
			int s_z	= iFloor			(EYE.z/dm_slot_size+.5f);

			Device.Statistic->RenderDUMP_DT_Cache.Begin	();
#ifdef _XBOX
            const LONGLONG cache_start = detail_tick();
#endif
			cache_Update				(s_x,s_z,EYE,dm_max_decompress);
#ifdef _XBOX
            add_detail_cost(CacheUpdate, cache_start);
            const LONGLONG visibility_start = detail_tick();
#endif
			Device.Statistic->RenderDUMP_DT_Cache.End	();

			UpdateVisibleM				();
#ifdef _XBOX
            add_detail_cost(Visibility, visibility_start);
#endif
			m_frame_calc				= Device.dwFrame;
		}
	MT.Leave					        ();
}
