#ifdef _XBOX
#include "../../../port/xray-x360/xrSound/stdafx.h"
#else
#include "stdafx.h"
#endif
#pragma hdrstop

#ifdef _XBOX
#include "../../../port/xray-x360/xrSound/SoundRender_Cache.h"
#include "../xbox360/runtime/session/pcm_reuse_queue.h"
#else
#include ".\soundrender_cache.h"
#endif

#ifdef _XBOX
namespace {
const u32 pcm_group_lines = 32;

// The LRU still indexes every configured line. Only groups used by a decoder
// need physical backing. The first line owns each allocation.
bool ensure_pcm_group(cache_line* lines, u32 count, u32 stride, u32 id)
{
    if (lines[id].data) return true;
    const u32 first = id - id % pcm_group_lines;
    const u32 length = _min(pcm_group_lines, count - first);
    u8* bytes = static_cast<u8*>(VirtualAlloc(NULL, length * stride,
        MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    if (!bytes) return false;
    for (u32 i = 0; i < length; ++i)
        lines[first + i].data = bytes + i * stride;
    return true;
}

u32 release_pcm_group(cache_line* lines, u32 length, u32 stride)
{
    if (!lines[0].data) return 0;
    if (!VirtualFree(lines[0].data, 0, MEM_RELEASE))
        FATAL("Xbox PCM group release failed");
    for (u32 i = 0; i < length; ++i)
        lines[i].data = NULL;
    return length * stride;
}

u32 release_pcm_groups(cache_line* lines, u32 count, u32 stride)
{
    u32 bytes = 0;
    for (u32 first = 0; first < count; first += pcm_group_lines)
        bytes += release_pcm_group(lines + first, _min(pcm_group_lines, count - first), stride);
    return bytes;
}
}
#endif

CSoundRender_Cache::CSoundRender_Cache	()
{
	data		= NULL;
	c_storage	= NULL;
	c_begin		= NULL;
	c_end		= NULL;
	_total		= 0;
	_line		= 0;
	_count		= 0;
}

CSoundRender_Cache::~CSoundRender_Cache	()
{
}


void	CSoundRender_Cache::move2top	(cache_line* line)
{
	VERIFY						(line);
	if (line==c_begin)			return;			// already at top

	// track end
	if (line==c_end)			c_end = c_end->prev;

	// cut 
	cache_line*		prev		= line->prev;
	cache_line*		next		= line->next;
	if (prev)		prev->next	= next;
	if (next)		next->prev	= prev;

	// register at top
	line->prev					= NULL;
	line->next					= c_begin;

	// track begin
	c_begin->prev				= line;
	c_begin						= line;

	// internal verify
	VERIFY						(c_begin->prev	== NULL);
	VERIFY						(c_end->next	== NULL);
}

BOOL	CSoundRender_Cache::request		(cache_cat& cat, u32 id)
{
	// 1. check if cached version available
	id				%= cat.size;
//.	R_ASSERT		(id<cat.size);
	u16&	cptr	= cat.table[id];
	if (CAT_FREE != cptr)	{
		// cache line exists - change it's priority and return
		_stat_hit		++;
		cache_line*	L	=	c_storage + cptr;
#ifdef _XBOX
        if (data) reinterpret_cast<pcm_reuse::Policy*>(data)->hit(L);
        else
        move2top(L);
#else
		move2top		(L);
#endif
		return			FALSE;
	}

	// 2. purge oldest item + move it to top
	_stat_miss		++;
#ifdef _XBOX
    pcm_reuse::Policy* policy=reinterpret_cast<pcm_reuse::Policy*>(data);
    cache_line* victim = policy ? policy->recent.tail : c_end;
    if (!ensure_pcm_group(c_storage, _count, _line, victim->id)) {
        // Keep decoding from the least recently used resident line under pressure.
        if (policy) victim=policy->resident_victim();
        else while (victim && !victim->data) victim = victim->prev;
        if (!victim) FATAL("Xbox PCM cache has no usable line");
    }
    if (policy) policy->reuse(victim);
    else move2top(victim);
    if (victim->loopback) *victim->loopback=CAT_FREE;
    cptr=victim->id;
    victim->loopback=&cptr;
#else
	move2top	(c_end);
	if (c_begin->loopback)	{
		*c_begin->loopback		= CAT_FREE;
		c_begin->loopback		= NULL;
	}
#endif

#ifdef _XBOX
    // 4. fill with data
#else
	// 3. associate
	cptr				= c_begin->id;
	c_begin->loopback	= &cptr;

	// 4. fill with data
#endif
	return			TRUE;
}

void	CSoundRender_Cache::initialize	(u32 _total_kb_approx, u32 bytes_per_line)
{
#ifdef _XBOX
	_line = bytes_per_line;
    // Keep the PCM backing within the configured Xbox memory budget.
    R_ASSERT(_line && _total_kb_approx <= u32(-1)/1024);
    bool protected_pages=false;
    string_path profile_path;
    if (FS.exist(profile_path,"$game_config$","xbox360_sound_cache.ltx")) {
        CInifile profile(profile_path);
        if (profile.line_exist("pcm","budget_mib") && profile.line_exist("pcm","protect_reused")) {
            const int mib=profile.r_s32("pcm","budget_mib");
            if (mib>=4 && mib<=32) {
                _total_kb_approx=u32(mib)*1024;
                protected_pages=profile.r_bool("pcm","protect_reused")!=FALSE;
            } else Msg("! Xbox sound profile budget outside 4..32 MiB");
        } else Msg("! Xbox sound profile requires budget_mib and protect_reused");
    }
    _count = (_total_kb_approx*1024)/_line;
    R_ASSERT(_count >= 2);
    if (protected_pages) {
        data=xr_alloc<u8>(sizeof(pcm_reuse::Policy)+_count);
        Msg("PCM_POLICY segmented protected=%u lines=%u",_count/2,_count);
    }
#else
	// use twice the requisted memory (to avoid bad configs)
	_total_kb_approx	*=	2;

	// calc
	_line		= bytes_per_line;
	_count		= ((_total_kb_approx*1024)/bytes_per_line + 1);
#endif
	_total		= _count*_line;
	R_ASSERT	(_count<CAT_FREE);
	Msg			("* sound : cache: %d kb, %d lines, %d bpl",_total/1024,_count,_line);

	// alloc structs
#ifndef _XBOX
	data		= xr_alloc<u8>			(_total);
#endif
	c_storage	= xr_alloc<cache_line>	(_count);
	
	// format
	format		();
}

void	CSoundRender_Cache::disconnect	()
{
	// disconnect from CATs
	for (u32 it=0; it<_count; it++)
	{
		cache_line*		L	= c_storage+it;
		if (L->loopback)	{
			*L->loopback		= CAT_FREE;
			L->loopback			= NULL;
		}
	}
}

void	CSoundRender_Cache::format		()
{
	// format structs
	for (u32 it=0; it<_count; it++)
	{
		cache_line*		L	= c_storage+it;
		L->prev				= (0==it)				? NULL : c_storage+it-1;
		L->next				= ((_count-1) == it)	? NULL : c_storage+it+1;
#ifdef _XBOX
        L->data = NULL;
#else
		L->data				= data + it*_line;
#endif
		L->loopback			= NULL;
		L->id				= u16	(it);
	}

	// start-end
	c_begin		= c_storage + 0;
	c_end		= c_storage + _count - 1;
#ifdef _XBOX
    if (data) reinterpret_cast<pcm_reuse::Policy*>(data)->reset(c_storage,_count);
#endif
}

void	CSoundRender_Cache::purge		()
{
	disconnect	();		// disconnect from CATs
#ifdef _XBOX
    const u32 released = release_pcm_groups(c_storage, _count, _line);
    Msg("XBOX_PCM_CACHE_RELEASE payload=%u capacity=%u", released, _total);
#endif
	format		();		// format
}

void	CSoundRender_Cache::destroy		()
{
#ifdef _XBOX
    u32 occupied = 0;
    for (u32 i=0;i<_count;++i)
        if (c_storage[i].loopback) ++occupied;
    Msg("XBOX_SOUND_CACHE_CLOSE bytes=%u lines=%u occupied=%u interval_hits=%u interval_misses=%u",
        _total,_count,occupied,_stat_hit,_stat_miss);
#endif
	disconnect	();
#ifdef _XBOX
    release_pcm_groups(c_storage, _count, _line);
    if (data) xr_free(data);
#else
	xr_free		(data);
#endif
	xr_free		(c_storage);
	c_begin		= NULL;
	c_end		= NULL;
	_total		= 0;
	_line		= 0;
	_count		= 0;
}

void	CSoundRender_Cache::cat_create	(cache_cat& cat, u32 bytes)
{
	cat.size			=	bytes / _line;
	if	(bytes%_line)	cat.size += 1;
	u32 allocsize		=	(cat.size&1)?cat.size+1:cat.size;
	cat.table			=	xr_alloc<u16>(allocsize);
	Memory.mem_fill32	(cat.table,0xffffffff,allocsize/2);
}

void	CSoundRender_Cache::cat_destroy	(cache_cat& cat)
{
#ifdef _XBOX
    u32 removed=0, released=0;
    for (u32 i=0; i<cat.size; ++i) {
        const u16 id=cat.table[i];
        if (id==CAT_FREE) continue;
        R_ASSERT(c_storage && id<_count && c_storage[id].loopback==cat.table+i);
        c_storage[id].loopback = NULL;
        cat.table[i] = CAT_FREE;
        ++removed;

        const u32 first=id-id%pcm_group_lines;
        const u32 length=_min(pcm_group_lines,_count-first);
        u32 line=0;
        while (line<length && !c_storage[first+line].loopback) ++line;
        if (line==length)
            released+=release_pcm_group(c_storage+first,length,_line);
        else
            Memory.mem_fill(c_storage[id].data,0,_line);
    }
    if (removed && strstr(Core.Params, "-xbox_movie_memory_audit"))
        Msg("XBOX_PCM_SOURCE_DROP pages=%u payload=%u released_groups_bytes=%u", removed, removed*_line, released);
#endif
	xr_free				(cat.table);
	cat.size			= 0;
}
