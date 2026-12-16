#include "stdafx.h"
#pragma hdrstop

#include "xrMemory_align.h"
#include "xrMemory_pure.h"

#ifdef _XBOX
#if defined(_XBOX) && defined(XRCORE_STATIC)
#include <malloc.h>
#include "xrMemory_native_stats.h"
#ifdef XR_NATIVE_CORE_LIFETIME_AUDIT
#include "xrMemory_native_lifetime_audit.h"
#endif

extern "C" void xr_page_change(void*,DWORD,void*,DWORD);
extern "C" void xr_page_copy_masks();
namespace {
    struct SizeBin { u64 bytes; DWORD count; };
    SizeBin core_sizes[32];
    static DWORD size_bin(DWORD bytes) {
        DWORD i=0;
        while(bytes>1){++i;bytes>>=1;}
        return i;
    }
    volatile LONG xr_native_core_lock = 0;
    xr_native_core_stats xr_native_core_state = {0};
    void xr_native_core_change(size_t old_bytes,size_t new_bytes,void* before,void* after)
    {
        while(InterlockedCompareExchange(&xr_native_core_lock,1,0))Sleep(0);
        if(before) { SizeBin& b=core_sizes[size_bin(old_bytes)]; --b.count; b.bytes-=old_bytes; }
        if(after) { SizeBin& b=core_sizes[size_bin(new_bytes)]; ++b.count; b.bytes+=new_bytes; }
        xr_native_core_apply(xr_native_core_state,old_bytes,new_bytes,before!=NULL,after!=NULL);
        xr_page_change(before,old_bytes,after,new_bytes);
        InterlockedExchange(&xr_native_core_lock,0);
    }
}
extern "C" bool xr_cordon_core_sites(DWORD step,DWORD frame) {
    static bool started;
    SizeBin counters[32];
    while(InterlockedCompareExchange(&xr_native_core_lock,1,0))Sleep(0);
    u64 live=xr_native_core_state.live_bytes,count=xr_native_core_state.live_blocks;
    memcpy(counters,core_sizes,sizeof(counters));
    InterlockedExchange(&xr_native_core_lock,0);
    // One bounded, durable write, even if the next frame never returns.
    char row[1536];
    int n=sprintf_s(row,sizeof(row),"HIST step=%u frame=%u bytes=%I64u blocks=%I64u",step,frame,live,count);
    u64 sum=0,blocks=0;
    for(unsigned i=0;i<32;++i) {
        if(n<0 || unsigned(n)>=sizeof(row)) return false;
        int next=sprintf_s(row+n,sizeof(row)-n," %u,%I64u",counters[i].count,counters[i].bytes);
        if(next<0)return false;
        n+=next;sum+=counters[i].bytes;blocks+=counters[i].count;
    }
    if(sum!=live || blocks!=count || n+1>=sizeof(row))return false;
    row[n++]='\n';
    HANDLE f=CreateFileA("game:\\session_core_bins.log",GENERIC_WRITE,FILE_SHARE_READ,NULL,
                         started?OPEN_EXISTING:CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
    if(f==INVALID_HANDLE_VALUE)return false;
    DWORD written=0;
    bool ok=SetFilePointer(f,0,NULL,FILE_END)!=INVALID_SET_FILE_POINTER &&
            WriteFile(f,row,n,&written,NULL) && written==DWORD(n) && FlushFileBuffers(f);
    if(!CloseHandle(f))ok=false;
    started=true;
    return ok;
}
extern "C" void xr_page_snapshot(u64* live) {
    while (InterlockedCompareExchange(&xr_native_core_lock,1,0)) Sleep(0);
    *live=xr_native_core_state.live_bytes;
    xr_page_copy_masks();
    InterlockedExchange(&xr_native_core_lock,0);
}
void xr_native_core_memory_snapshot(xr_native_core_stats& out,bool reset_peaks)
{
    while(InterlockedCompareExchange(&xr_native_core_lock,1,0))Sleep(0);
    if(reset_peaks){xr_native_core_state.peak_bytes=xr_native_core_state.live_bytes;xr_native_core_state.peak_blocks=xr_native_core_state.live_blocks;}
    out=xr_native_core_state;
    InterlockedExchange(&xr_native_core_lock,0);
}
#ifdef XR_CDB_PRIVATE_MEMORY_AUDIT
extern "C" void xr_private_memory_snapshot(u64* live,u64* high,u32* errors,bool reset_high)
{
    xr_native_core_stats out;xr_native_core_memory_snapshot(out,reset_high);
    *live=out.live_bytes;*high=out.peak_bytes;*errors=out.errors;
}
#endif
u32 xrMemory::mem_usage(u32* pBlocksUsed,u32* pBlocksFree)
{
    if(pBlocksFree){Msg("CORE_MEMORY_INVALID free_block_count_unavailable");FATAL("native Core cannot enumerate free CRT blocks");return 0;}
    static volatile LONG scope_printed=0;
    if(InterlockedCompareExchange(&scope_printed,1,0)==0)
        Msg("CORE_MEMORY_SCOPE engine_owned_xrMemory_msize excludes_direct_CRT_private_Lua_SDK_GPU");
    xr_native_core_stats out;xr_native_core_memory_snapshot(out);
    if(out.errors||out.live_bytes>0xffffffffull||(pBlocksUsed&&out.live_blocks>0xffffffffull/1024)){
        Msg("CORE_MEMORY_INVALID snapshot errors=%u bytes=%I64u blocks=%I64u",out.errors,out.live_bytes,out.live_blocks);
        FATAL("invalid native Core memory accounting");return 0;
    }
    if(pBlocksUsed)*pBlocksUsed=u32(out.live_blocks*1024);
    return u32(out.live_bytes);
}
#endif
#else
#if defined(_XBOX) && defined(XRCORE_STATIC)
#include <malloc.h>
#include "xrMemory_native_stats.h"
#ifdef XR_NATIVE_CORE_LIFETIME_AUDIT
#include "xrMemory_native_lifetime_audit.h"
#endif

namespace {
    volatile LONG xr_native_core_lock = 0;
    xr_native_core_stats xr_native_core_state = {0};
    void xr_native_core_change(size_t old_bytes,size_t new_bytes,bool had_before,bool has_after)
    {
        while(InterlockedCompareExchange(&xr_native_core_lock,1,0))Sleep(0);
        xr_native_core_apply(xr_native_core_state,old_bytes,new_bytes,had_before,has_after);
        InterlockedExchange(&xr_native_core_lock,0);
    }
}
void xr_native_core_memory_snapshot(xr_native_core_stats& out,bool reset_peaks)
{
    while(InterlockedCompareExchange(&xr_native_core_lock,1,0))Sleep(0);
    if(reset_peaks){xr_native_core_state.peak_bytes=xr_native_core_state.live_bytes;xr_native_core_state.peak_blocks=xr_native_core_state.live_blocks;}
    out=xr_native_core_state;
    InterlockedExchange(&xr_native_core_lock,0);
}
#ifdef XR_CDB_PRIVATE_MEMORY_AUDIT
extern "C" void xr_private_memory_snapshot(u64* live,u64* high,u32* errors,bool reset_high)
{
    xr_native_core_stats out;xr_native_core_memory_snapshot(out,reset_high);
    *live=out.live_bytes;*high=out.peak_bytes;*errors=out.errors;
}
#endif
u32 xrMemory::mem_usage(u32* pBlocksUsed,u32* pBlocksFree)
{
    if(pBlocksFree){Msg("CORE_MEMORY_INVALID free_block_count_unavailable");FATAL("native Core cannot enumerate free CRT blocks");return 0;}
    static volatile LONG scope_printed=0;
    if(InterlockedCompareExchange(&scope_printed,1,0)==0)
        Msg("CORE_MEMORY_SCOPE engine_owned_xrMemory_msize excludes_direct_CRT_private_Lua_SDK_GPU");
    xr_native_core_stats out;xr_native_core_memory_snapshot(out);
    if(out.errors||out.live_bytes>0xffffffffull||(pBlocksUsed&&out.live_blocks>0xffffffffull/1024)){
        Msg("CORE_MEMORY_INVALID snapshot errors=%u bytes=%I64u blocks=%I64u",out.errors,out.live_bytes,out.live_blocks);
        FATAL("invalid native Core memory accounting");return 0;
    }
    if(pBlocksUsed)*pBlocksUsed=u32(out.live_blocks*1024);
    return u32(out.live_bytes);
}
#endif
#endif

#ifdef _XBOX
#ifndef	__BORLANDC__

#ifndef DEBUG_MEMORY_MANAGER
#	define	debug_mode 0
#endif // DEBUG_MEMORY_MANAGER

#ifdef DEBUG_MEMORY_MANAGER
	XRCORE_API void*	g_globalCheckAddr = NULL;
#endif // DEBUG_MEMORY_MANAGER

#ifdef DEBUG_MEMORY_MANAGER
	extern void save_stack_trace	();
#endif // DEBUG_MEMORY_MANAGER

MEMPOOL		mem_pools			[mem_pools_count];

// MSVC
ICF	u8*		acc_header			(void* P)	{	u8*		_P		= (u8*)P;	return	_P-1;	}
ICF	u32		get_header			(void* P)	{	return	(u32)*acc_header(P);				}
ICF	u32		get_pool			(size_t size)
{
	u32		pid					= u32(size/mem_pools_ebase);
	if (pid>=mem_pools_count)	return mem_generic;
	else						return pid;
}

#ifdef PURE_ALLOC
bool	g_use_pure_alloc		= false;
#endif // PURE_ALLOC

void*	xrMemory::mem_alloc		(size_t size
#	ifdef DEBUG_MEMORY_NAME
								 , const char* _name
#	endif // DEBUG_MEMORY_NAME
								 )
{
	stat_calls++;

#ifdef PURE_ALLOC
	static bool g_use_pure_alloc_initialized = false;
	if (!g_use_pure_alloc_initialized) {
		g_use_pure_alloc_initialized	= true;
		g_use_pure_alloc				= 
#	ifdef XRCORE_STATIC
			true
#	else // XRCORE_STATIC
			!!strstr(GetCommandLine(),"-pure_alloc")
#	endif // XRCORE_STATIC
			;
	}

	if (g_use_pure_alloc) {
#if defined(_XBOX) && defined(XRCORE_STATIC) && defined(XR_NATIVE_CORE_LIFETIME_AUDIT)
        lifetime_operation audit_operation;
#endif
		void							*result = malloc(size);
#if defined(_XBOX) && defined(XRCORE_STATIC)
		if (result) xr_native_core_change(0, _msize(result), NULL, result);
#ifdef XR_NATIVE_CORE_LIFETIME_AUDIT
        if(result)lifetime_change(NULL,result,u32(_msize(result)),u32(_ReturnAddress()));
#endif
#endif
#ifdef USE_MEMORY_MONITOR
		memory_monitor::monitor_alloc	(result,size,_name);
#endif // USE_MEMORY_MONITOR
		return							(result);
	}
#endif // PURE_ALLOC

#ifdef DEBUG_MEMORY_MANAGER
	if (mem_initialized)		debug_cs.Enter		();
#endif // DEBUG_MEMORY_MANAGER

	u32		_footer				=	debug_mode?4:0;
	void*	_ptr				=	0;

	//
	if (!mem_initialized /*|| debug_mode*/)		
	{
		// generic
		//	Igor: Reserve 1 byte for xrMemory header
		void*	_real			=	xr_aligned_offset_malloc	(1 + size + _footer, 16, 0x1);
		//void*	_real			=	xr_aligned_offset_malloc	(size + _footer, 16, 0x1);
		_ptr					=	(void*)(((u8*)_real)+1);
		*acc_header(_ptr)		=	mem_generic;
	} else {
#ifdef DEBUG_MEMORY_MANAGER
		save_stack_trace		();
#endif // DEBUG
		//	accelerated
		//	Igor: Reserve 1 byte for xrMemory header
		u32	pool				=	get_pool	(1+size+_footer);
		//u32	pool				=	get_pool	(size+_footer);
		if (mem_generic==pool)	
		{
			// generic
			//	Igor: Reserve 1 byte for xrMemory header
			void*	_real		=	xr_aligned_offset_malloc	(1 + size + _footer,16,0x1);
			//void*	_real		=	xr_aligned_offset_malloc	(size + _footer,16,0x1);
			_ptr				=	(void*)(((u8*)_real)+1);
			*acc_header(_ptr)	=	mem_generic;
		} else {
			// pooled
			//	Igor: Reserve 1 byte for xrMemory header
			//	Already reserved when getting pool id
			void*	_real		=	mem_pools[pool].create();
			_ptr				=	(void*)(((u8*)_real)+1);
			*acc_header(_ptr)	=	(u8)pool;
		}
	}

#ifdef DEBUG_MEMORY_MANAGER
	if		(debug_mode)		dbg_register		(_ptr,size,_name);
	if (mem_initialized)		debug_cs.Leave		();
	//if(g_globalCheckAddr==_ptr){
	//	__asm int 3;
	//}
	//if (_name && (0==strcmp(_name,"class ISpatial *")) && (size==376))
	//{
	//	__asm int 3;
	//}
#endif // DEBUG_MEMORY_MANAGER
#ifdef USE_MEMORY_MONITOR
	memory_monitor::monitor_alloc	(_ptr,size,_name);
#endif // USE_MEMORY_MONITOR
	return	_ptr;
}

void	xrMemory::mem_free		(void* P)
{
	stat_calls++;
#ifdef USE_MEMORY_MONITOR
	memory_monitor::monitor_free(P);
#endif // USE_MEMORY_MONITOR

#ifdef PURE_ALLOC
	if (g_use_pure_alloc) {
#if defined(_XBOX) && defined(XRCORE_STATIC)
#if defined(_XBOX) && defined(XRCORE_STATIC) && defined(XR_NATIVE_CORE_LIFETIME_AUDIT)
        lifetime_operation audit_operation;
#endif
		if (P) xr_native_core_change(_msize(P), 0, P, NULL);
#ifdef XR_NATIVE_CORE_LIFETIME_AUDIT
        if(P)lifetime_change(P,NULL,0,0);
#endif
#endif
		free					(P);
		return;
	}
#endif // PURE_ALLOC

#ifdef DEBUG_MEMORY_MANAGER
	if(g_globalCheckAddr==P)
		__asm int 3;
#endif // DEBUG_MEMORY_MANAGER

#ifdef DEBUG_MEMORY_MANAGER
	if (mem_initialized)		debug_cs.Enter		();
#endif // DEBUG_MEMORY_MANAGER
	if		(debug_mode)		dbg_unregister	(P);
	u32	pool					= get_header	(P);
	void* _real					= (void*)(((u8*)P)-1);
	if (mem_generic==pool)		
	{
		// generic
		xr_aligned_free			(_real);
	} else {
		// pooled
		VERIFY2					(pool<mem_pools_count,"Memory corruption");
		mem_pools[pool].destroy	(_real);
	}
#ifdef DEBUG_MEMORY_MANAGER
	if (mem_initialized)		debug_cs.Leave	();
#endif // DEBUG_MEMORY_MANAGER
}

extern BOOL	g_bDbgFillMemory	;

void*	xrMemory::mem_realloc	(void* P, size_t size
#ifdef DEBUG_MEMORY_NAME
								 , const char* _name
#endif // DEBUG_MEMORY_NAME
								 )
{
	stat_calls++;
#ifdef PURE_ALLOC
	if (g_use_pure_alloc) {
#if defined(_XBOX) && defined(XRCORE_STATIC)
#if defined(_XBOX) && defined(XRCORE_STATIC) && defined(XR_NATIVE_CORE_LIFETIME_AUDIT)
        lifetime_operation audit_operation;
#endif
		size_t old_bytes = 0;
		if (P) old_bytes = _msize(P);
#endif
		void							*result = realloc(P,size);
#if defined(_XBOX) && defined(XRCORE_STATIC)
		if (result || !size) xr_native_core_change(old_bytes,
			result ? _msize(result) : 0, P, result);
#ifdef XR_NATIVE_CORE_LIFETIME_AUDIT
        if(result || !size)lifetime_change(P,result,result?u32(_msize(result)):0,u32(_ReturnAddress()));
#endif
#endif
#	ifdef USE_MEMORY_MONITOR
		memory_monitor::monitor_free	(P);
		memory_monitor::monitor_alloc	(result,size,_name);
#	endif // USE_MEMORY_MONITOR
		return							(result);
	}
#endif // PURE_ALLOC
	if (0==P) {
		return mem_alloc	(size
#	ifdef DEBUG_MEMORY_NAME
		,_name
#	endif // DEBUG_MEMORY_NAME
		);
	}

#ifdef DEBUG_MEMORY_MANAGER
	if(g_globalCheckAddr==P)
		__asm int 3;
#endif // DEBUG_MEMORY_MANAGER

#ifdef DEBUG_MEMORY_MANAGER
	if (mem_initialized)		debug_cs.Enter		();
#endif // DEBUG_MEMORY_MANAGER
	u32		p_current			= get_header(P);
	//	Igor: Reserve 1 byte for xrMemory header
	u32		p_new				= get_pool	(1+size+(debug_mode?4:0));
	//u32		p_new				= get_pool	(size+(debug_mode?4:0));
	u32		p_mode				;

	if (mem_generic==p_current)	{
		if (p_new<p_current)		p_mode	= 2	;
		else						p_mode	= 0	;
	} else 							p_mode	= 1	;

	void*	_real				= (void*)(((u8*)P)-1);
	void*	_ptr				= NULL;
	if		(0==p_mode)
	{
		u32		_footer			=	debug_mode?4:0;
#ifdef DEBUG_MEMORY_MANAGER
		if		(debug_mode)	{
			g_bDbgFillMemory	= false;
			dbg_unregister		(P);
			g_bDbgFillMemory	= true;
		}
#endif // DEBUG_MEMORY_MANAGER
		//	Igor: Reserve 1 byte for xrMemory header
		void*	_real2			=	xr_aligned_offset_realloc	(_real,1+size+_footer,16,0x1);
		//void*	_real2			=	xr_aligned_offset_realloc	(_real,size+_footer,16,0x1);
		_ptr					= (void*)(((u8*)_real2)+1);
		*acc_header(_ptr)		= mem_generic;
#ifdef DEBUG_MEMORY_MANAGER
		if		(debug_mode)	dbg_register	(_ptr,size,_name);
#endif // DEBUG_MEMORY_MANAGER
#ifdef USE_MEMORY_MONITOR
		memory_monitor::monitor_free	(P);
		memory_monitor::monitor_alloc	(_ptr,size,_name);
#endif // USE_MEMORY_MONITOR
	} else if (1==p_mode)		{
		// pooled realloc
		R_ASSERT2				(p_current<mem_pools_count,"Memory corruption");
		u32		s_current		= mem_pools[p_current].get_element();
		u32		s_dest			= (u32)size;
		void*	p_old			= P;

		void*	p_new			= mem_alloc(size
#ifdef DEBUG_MEMORY_NAME
			,_name
#endif // DEBUG_MEMORY_NAME
		);
		//	Igor: Reserve 1 byte for xrMemory header
		//	Don't bother in this case?
		mem_copy				(p_new,p_old,_min(s_current-1,s_dest));
		//mem_copy				(p_new,p_old,_min(s_current,s_dest));
		mem_free				(p_old);
		_ptr					= p_new;
	} else if (2==p_mode)		{
		// relocate into another mmgr(pooled) from real
		void*	p_old			= P;
		void*	p_new			= mem_alloc(size
#	ifdef DEBUG_MEMORY_NAME
			,_name
#	endif // DEBUG_MEMORY_NAME
		);
		mem_copy				(p_new,p_old,(u32)size);
		mem_free				(p_old);
		_ptr					= p_new;
	}

#ifdef DEBUG_MEMORY_MANAGER
	if (mem_initialized)		debug_cs.Leave	();

	if(g_globalCheckAddr==_ptr)
		__asm int 3;
#endif // DEBUG_MEMORY_MANAGER

	return	_ptr;
}

#endif // __BORLANDC__
#else
#ifndef	__BORLANDC__

#ifndef DEBUG_MEMORY_MANAGER
#	define	debug_mode 0
#endif // DEBUG_MEMORY_MANAGER

#ifdef DEBUG_MEMORY_MANAGER
	XRCORE_API void*	g_globalCheckAddr = NULL;
#endif // DEBUG_MEMORY_MANAGER

#ifdef DEBUG_MEMORY_MANAGER
	extern void save_stack_trace	();
#endif // DEBUG_MEMORY_MANAGER

MEMPOOL		mem_pools			[mem_pools_count];

// MSVC
ICF	u8*		acc_header			(void* P)	{	u8*		_P		= (u8*)P;	return	_P-1;	}
ICF	u32		get_header			(void* P)	{	return	(u32)*acc_header(P);				}
ICF	u32		get_pool			(size_t size)
{
	u32		pid					= u32(size/mem_pools_ebase);
	if (pid>=mem_pools_count)	return mem_generic;
	else						return pid;
}

#ifdef PURE_ALLOC
bool	g_use_pure_alloc		= false;
#endif // PURE_ALLOC

void*	xrMemory::mem_alloc		(size_t size
#	ifdef DEBUG_MEMORY_NAME
								 , const char* _name
#	endif // DEBUG_MEMORY_NAME
								 )
{
	stat_calls++;

#ifdef PURE_ALLOC
	static bool g_use_pure_alloc_initialized = false;
	if (!g_use_pure_alloc_initialized) {
		g_use_pure_alloc_initialized	= true;
		g_use_pure_alloc				= 
#	ifdef XRCORE_STATIC
			true
#	else // XRCORE_STATIC
			!!strstr(GetCommandLine(),"-pure_alloc")
#	endif // XRCORE_STATIC
			;
	}

	if (g_use_pure_alloc) {
#if defined(_XBOX) && defined(XRCORE_STATIC) && defined(XR_NATIVE_CORE_LIFETIME_AUDIT)
        lifetime_operation audit_operation;
#endif
		void							*result = malloc(size);
#if defined(_XBOX) && defined(XRCORE_STATIC)
		if (result) xr_native_core_change(0, _msize(result), false, true);
#ifdef XR_NATIVE_CORE_LIFETIME_AUDIT
        if(result)lifetime_change(NULL,result,u32(_msize(result)),u32(_ReturnAddress()));
#endif
#endif
#ifdef USE_MEMORY_MONITOR
		memory_monitor::monitor_alloc	(result,size,_name);
#endif // USE_MEMORY_MONITOR
		return							(result);
	}
#endif // PURE_ALLOC

#ifdef DEBUG_MEMORY_MANAGER
	if (mem_initialized)		debug_cs.Enter		();
#endif // DEBUG_MEMORY_MANAGER

	u32		_footer				=	debug_mode?4:0;
	void*	_ptr				=	0;

	//
	if (!mem_initialized /*|| debug_mode*/)		
	{
		// generic
		//	Igor: Reserve 1 byte for xrMemory header
		void*	_real			=	xr_aligned_offset_malloc	(1 + size + _footer, 16, 0x1);
		//void*	_real			=	xr_aligned_offset_malloc	(size + _footer, 16, 0x1);
		_ptr					=	(void*)(((u8*)_real)+1);
		*acc_header(_ptr)		=	mem_generic;
	} else {
#ifdef DEBUG_MEMORY_MANAGER
		save_stack_trace		();
#endif // DEBUG
		//	accelerated
		//	Igor: Reserve 1 byte for xrMemory header
		u32	pool				=	get_pool	(1+size+_footer);
		//u32	pool				=	get_pool	(size+_footer);
		if (mem_generic==pool)	
		{
			// generic
			//	Igor: Reserve 1 byte for xrMemory header
			void*	_real		=	xr_aligned_offset_malloc	(1 + size + _footer,16,0x1);
			//void*	_real		=	xr_aligned_offset_malloc	(size + _footer,16,0x1);
			_ptr				=	(void*)(((u8*)_real)+1);
			*acc_header(_ptr)	=	mem_generic;
		} else {
			// pooled
			//	Igor: Reserve 1 byte for xrMemory header
			//	Already reserved when getting pool id
			void*	_real		=	mem_pools[pool].create();
			_ptr				=	(void*)(((u8*)_real)+1);
			*acc_header(_ptr)	=	(u8)pool;
		}
	}

#ifdef DEBUG_MEMORY_MANAGER
	if		(debug_mode)		dbg_register		(_ptr,size,_name);
	if (mem_initialized)		debug_cs.Leave		();
	//if(g_globalCheckAddr==_ptr){
	//	__asm int 3;
	//}
	//if (_name && (0==strcmp(_name,"class ISpatial *")) && (size==376))
	//{
	//	__asm int 3;
	//}
#endif // DEBUG_MEMORY_MANAGER
#ifdef USE_MEMORY_MONITOR
	memory_monitor::monitor_alloc	(_ptr,size,_name);
#endif // USE_MEMORY_MONITOR
	return	_ptr;
}

void	xrMemory::mem_free		(void* P)
{
	stat_calls++;
#ifdef USE_MEMORY_MONITOR
	memory_monitor::monitor_free(P);
#endif // USE_MEMORY_MONITOR

#ifdef PURE_ALLOC
	if (g_use_pure_alloc) {
#if defined(_XBOX) && defined(XRCORE_STATIC)
#if defined(_XBOX) && defined(XRCORE_STATIC) && defined(XR_NATIVE_CORE_LIFETIME_AUDIT)
        lifetime_operation audit_operation;
#endif
		if (P) xr_native_core_change(_msize(P), 0, true, false);
#ifdef XR_NATIVE_CORE_LIFETIME_AUDIT
        if(P)lifetime_change(P,NULL,0,0);
#endif
#endif
		free					(P);
		return;
	}
#endif // PURE_ALLOC

#ifdef DEBUG_MEMORY_MANAGER
	if(g_globalCheckAddr==P)
		__asm int 3;
#endif // DEBUG_MEMORY_MANAGER

#ifdef DEBUG_MEMORY_MANAGER
	if (mem_initialized)		debug_cs.Enter		();
#endif // DEBUG_MEMORY_MANAGER
	if		(debug_mode)		dbg_unregister	(P);
	u32	pool					= get_header	(P);
	void* _real					= (void*)(((u8*)P)-1);
	if (mem_generic==pool)		
	{
		// generic
		xr_aligned_free			(_real);
	} else {
		// pooled
		VERIFY2					(pool<mem_pools_count,"Memory corruption");
		mem_pools[pool].destroy	(_real);
	}
#ifdef DEBUG_MEMORY_MANAGER
	if (mem_initialized)		debug_cs.Leave	();
#endif // DEBUG_MEMORY_MANAGER
}

extern BOOL	g_bDbgFillMemory	;

void*	xrMemory::mem_realloc	(void* P, size_t size
#ifdef DEBUG_MEMORY_NAME
								 , const char* _name
#endif // DEBUG_MEMORY_NAME
								 )
{
	stat_calls++;
#ifdef PURE_ALLOC
	if (g_use_pure_alloc) {
#if defined(_XBOX) && defined(XRCORE_STATIC)
#if defined(_XBOX) && defined(XRCORE_STATIC) && defined(XR_NATIVE_CORE_LIFETIME_AUDIT)
        lifetime_operation audit_operation;
#endif
		size_t old_bytes = 0;
		if (P) old_bytes = _msize(P);
#endif
		void							*result = realloc(P,size);
#if defined(_XBOX) && defined(XRCORE_STATIC)
		if (result || !size) xr_native_core_change(old_bytes,
			result ? _msize(result) : 0, P != NULL, result != NULL);
#ifdef XR_NATIVE_CORE_LIFETIME_AUDIT
        if(result || !size)lifetime_change(P,result,result?u32(_msize(result)):0,u32(_ReturnAddress()));
#endif
#endif
#	ifdef USE_MEMORY_MONITOR
		memory_monitor::monitor_free	(P);
		memory_monitor::monitor_alloc	(result,size,_name);
#	endif // USE_MEMORY_MONITOR
		return							(result);
	}
#endif // PURE_ALLOC
	if (0==P) {
		return mem_alloc	(size
#	ifdef DEBUG_MEMORY_NAME
		,_name
#	endif // DEBUG_MEMORY_NAME
		);
	}

#ifdef DEBUG_MEMORY_MANAGER
	if(g_globalCheckAddr==P)
		__asm int 3;
#endif // DEBUG_MEMORY_MANAGER

#ifdef DEBUG_MEMORY_MANAGER
	if (mem_initialized)		debug_cs.Enter		();
#endif // DEBUG_MEMORY_MANAGER
	u32		p_current			= get_header(P);
	//	Igor: Reserve 1 byte for xrMemory header
	u32		p_new				= get_pool	(1+size+(debug_mode?4:0));
	//u32		p_new				= get_pool	(size+(debug_mode?4:0));
	u32		p_mode				;

	if (mem_generic==p_current)	{
		if (p_new<p_current)		p_mode	= 2	;
		else						p_mode	= 0	;
	} else 							p_mode	= 1	;

	void*	_real				= (void*)(((u8*)P)-1);
	void*	_ptr				= NULL;
	if		(0==p_mode)
	{
		u32		_footer			=	debug_mode?4:0;
#ifdef DEBUG_MEMORY_MANAGER
		if		(debug_mode)	{
			g_bDbgFillMemory	= false;
			dbg_unregister		(P);
			g_bDbgFillMemory	= true;
		}
#endif // DEBUG_MEMORY_MANAGER
		//	Igor: Reserve 1 byte for xrMemory header
		void*	_real2			=	xr_aligned_offset_realloc	(_real,1+size+_footer,16,0x1);
		//void*	_real2			=	xr_aligned_offset_realloc	(_real,size+_footer,16,0x1);
		_ptr					= (void*)(((u8*)_real2)+1);
		*acc_header(_ptr)		= mem_generic;
#ifdef DEBUG_MEMORY_MANAGER
		if		(debug_mode)	dbg_register	(_ptr,size,_name);
#endif // DEBUG_MEMORY_MANAGER
#ifdef USE_MEMORY_MONITOR
		memory_monitor::monitor_free	(P);
		memory_monitor::monitor_alloc	(_ptr,size,_name);
#endif // USE_MEMORY_MONITOR
	} else if (1==p_mode)		{
		// pooled realloc
		R_ASSERT2				(p_current<mem_pools_count,"Memory corruption");
		u32		s_current		= mem_pools[p_current].get_element();
		u32		s_dest			= (u32)size;
		void*	p_old			= P;

		void*	p_new			= mem_alloc(size
#ifdef DEBUG_MEMORY_NAME
			,_name
#endif // DEBUG_MEMORY_NAME
		);
		//	Igor: Reserve 1 byte for xrMemory header
		//	Don't bother in this case?
		mem_copy				(p_new,p_old,_min(s_current-1,s_dest));
		//mem_copy				(p_new,p_old,_min(s_current,s_dest));
		mem_free				(p_old);
		_ptr					= p_new;
	} else if (2==p_mode)		{
		// relocate into another mmgr(pooled) from real
		void*	p_old			= P;
		void*	p_new			= mem_alloc(size
#	ifdef DEBUG_MEMORY_NAME
			,_name
#	endif // DEBUG_MEMORY_NAME
		);
		mem_copy				(p_new,p_old,(u32)size);
		mem_free				(p_old);
		_ptr					= p_new;
	}

#ifdef DEBUG_MEMORY_MANAGER
	if (mem_initialized)		debug_cs.Leave	();

	if(g_globalCheckAddr==_ptr)
		__asm int 3;
#endif // DEBUG_MEMORY_MANAGER

	return	_ptr;
}

#endif // __BORLANDC__
#endif
