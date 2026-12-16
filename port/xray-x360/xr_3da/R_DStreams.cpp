#include "stdafx.h"
#pragma hdrstop

#include "ResourceManager.h"
#include "R_DStreams.h"

//////////////////////////////////////////////////////////////////////
// Construction/Destruction
//////////////////////////////////////////////////////////////////////

int		rsDVB_Size			= 512+1024;
int		rsDIB_Size			= 512;

#ifdef _XBOX
#include "../xbox360/runtime/spatial/spatial_stream_wait.h"
namespace {
u64 stream_totals[spatial_stream::Count];
const u32 default_vertex_kib = 1536;
const u32 default_index_kib = 512;

void wait_for_stream(spatial_stream::Counter wraps, spatial_stream::Counter wait)
{
    LARGE_INTEGER before, after;
    QueryPerformanceCounter(&before);
    HW.pDevice->BlockOnFence(HW.pDevice->InsertFence());
    QueryPerformanceCounter(&after);
    ++stream_totals[wraps];
    stream_totals[wait] += after.QuadPart - before.QuadPart;
}
}
extern "C" void xr_spatial_stream_capacity(bool larger)
{
    rsDVB_Size = larger ? 2 * default_vertex_kib : default_vertex_kib;
    rsDIB_Size = larger ? 2 * default_index_kib : default_index_kib;
}
extern "C" void xr_spatial_stream_sample(u64* out)
{
    CopyMemory(out,stream_totals,sizeof(stream_totals));
}
#endif
void _VertexStream::Create	()
{
	Device.Resources->Evict		();

	mSize					= rsDVB_Size*1024;
#ifdef _XBOX
    HRESULT result = HW.pDevice->CreateVertexBuffer(mSize,D3DUSAGE_WRITEONLY,0,D3DPOOL_DEFAULT,&pVB,NULL);
    if (FAILED(result) && mSize > default_vertex_kib * 1024) {
        _RELEASE(pVB);
        mSize = default_vertex_kib * 1024;
        result = HW.pDevice->CreateVertexBuffer(mSize,D3DUSAGE_WRITEONLY,0,D3DPOOL_DEFAULT,&pVB,NULL);
    }
    R_CHK(result);
#else
	R_CHK					(HW.pDevice->CreateVertexBuffer( mSize, D3DUSAGE_WRITEONLY|D3DUSAGE_DYNAMIC, 0, D3DPOOL_DEFAULT, &pVB, NULL));
#endif
	R_ASSERT				(pVB);

	mPosition				= 0;
	mDiscardID				= 0;

	Msg("* DVB created: %dK", mSize/1024);
}

void _VertexStream::Destroy	()
{
	_RELEASE				(pVB);
	_clear					();
}

void* _VertexStream::Lock	( u32 vl_Count, u32 Stride, u32& vOffset )
{
#ifdef DEBUG
	PGO					(Msg("PGO:VB_LOCK:%d",vl_Count));
	VERIFY				(0==dbg_lock);
	dbg_lock			++;
#endif

	// Ensure there is enough space in the VB for this data
	u32	bytes_need		= vl_Count*Stride;
	R_ASSERT			((bytes_need<=mSize) && vl_Count);

	// Vertex-local info
	u32 vl_mSize		= mSize/Stride;
	u32 vl_mPosition	= mPosition/Stride + 1;

	// Check if there is need to flush and perform lock
	BYTE* pData			= 0;
	if ((vl_Count+vl_mPosition) >= vl_mSize)
	{
		// FLUSH-LOCK
		mPosition			= 0;
		vOffset				= 0;
		mDiscardID			++;

#ifdef _XBOX
		// XDK has no D3DLOCK_DISCARD. Wait until prior draws have finished
		// using this storage before writing its first bytes again.
        wait_for_stream(spatial_stream::VertexWraps,spatial_stream::VertexWait);
#endif
#ifdef _XBOX
        pVB->Lock(0,0,(void**)&pData,LOCKFLAGS_FLUSH);
#else
		pVB->Lock			( mPosition, bytes_need, (void**)&pData, LOCKFLAGS_FLUSH);
#endif
	} else {
		// APPEND-LOCK
		mPosition			= vl_mPosition*Stride;
		vOffset				= vl_mPosition;

#ifdef _XBOX
        // XDK Lock returns the allocation base even for a nonzero offset.
        // Map the whole allocation and select the checked CPU write span.
        pVB->Lock(0,0,(void**)&pData,LOCKFLAGS_APPEND);
        R_ASSERT(mPosition<=mSize && bytes_need<=mSize-mPosition);
        if (pData) pData+=mPosition;
#else
		pVB->Lock			( mPosition, bytes_need, (void**)&pData, LOCKFLAGS_APPEND);
#endif
	}
	VERIFY				( pData );
#if defined(_XBOX) && defined(XR_R1_STATIC_SCENE)
    if (Device.dwFrame%60==59)
        Msg("R1_ORIGINAL_STREAM_LOCK frame=%u offset=%u bytes=%u pointer=%p",Device.dwFrame,mPosition,bytes_need,pData);
#endif

	return LPVOID		( pData );
}

void	_VertexStream::Unlock		( u32 Count, u32 Stride)
{
#ifdef DEBUG
	PGO					(Msg("PGO:VB_UNLOCK:%d",Count));
	VERIFY				(1==dbg_lock);
	dbg_lock			--;
#endif
	mPosition			+=	Count*Stride;

	VERIFY				(pVB);
	pVB->Unlock			();
}

void	_VertexStream::reset_begin	()
{
	old_pVB				= pVB;
	Destroy				();
}
void	_VertexStream::reset_end	()
{
	Create				();
	//old_pVB				= NULL;
}

//////////////////////////////////////////////////////////////////////////
void	_IndexStream::Create	()
{
	Device.Resources->Evict		();

	mSize					= rsDIB_Size*1024;
#ifdef _XBOX
    HRESULT result = HW.pDevice->CreateIndexBuffer(mSize,D3DUSAGE_WRITEONLY,D3DFMT_INDEX16,D3DPOOL_DEFAULT,&pIB,NULL);
    if (FAILED(result) && mSize > default_index_kib * 1024) {
        _RELEASE(pIB);
        mSize = default_index_kib * 1024;
        result = HW.pDevice->CreateIndexBuffer(mSize,D3DUSAGE_WRITEONLY,D3DFMT_INDEX16,D3DPOOL_DEFAULT,&pIB,NULL);
    }
    R_CHK(result);
#else
	R_CHK					(HW.pDevice->CreateIndexBuffer( mSize, D3DUSAGE_WRITEONLY|D3DUSAGE_DYNAMIC, D3DFMT_INDEX16, D3DPOOL_DEFAULT, &pIB, NULL));
#endif
	R_ASSERT				(pIB);

	mPosition				= 0;
	mDiscardID				= 0;

	Msg("* DIB created: %dK", mSize/1024);
}

void	_IndexStream::Destroy()
{
	_RELEASE				(pIB);
	_clear					();
}

u16*	_IndexStream::Lock	( u32 Count, u32& vOffset )
{
	PGO						(Msg("PGO:IB_LOCK:%d",Count));
	vOffset					= 0;
	BYTE* pLockedData		= 0;

	// Ensure there is enough space in the VB for this data
	R_ASSERT				((2*Count<=mSize) && Count);

	// If either user forced us to flush,
	// or there is not enough space for the index data,
	// then flush the buffer contents
	u32 dwFlags = LOCKFLAGS_APPEND;
	if ( 2*( Count + mPosition ) >= mSize )
	{
		mPosition	= 0;						// clear position
		dwFlags		= LOCKFLAGS_FLUSH;			// discard it's contens
		mDiscardID	++;
	}
#ifdef _XBOX
	if (dwFlags == LOCKFLAGS_FLUSH)
        wait_for_stream(spatial_stream::IndexWraps,spatial_stream::IndexWait);
#endif
#ifdef _XBOX
    R_ASSERT(mPosition<=mSize/2 && Count<=mSize/2-mPosition);
    pIB->Lock(0,0,(void**)&pLockedData,dwFlags);
    if (pLockedData) pLockedData+=mPosition*2;
#else
	pIB->Lock				( mPosition * 2, Count * 2, (void**) &pLockedData, dwFlags);
#endif
	VERIFY					(pLockedData);

	vOffset					=	mPosition;

	return					LPWORD(pLockedData);
}

void	_IndexStream::Unlock(u32 RealCount)
{
	PGO						(Msg("PGO:IB_UNLOCK:%d",RealCount));
	mPosition				+=	RealCount;
	VERIFY					(pIB);
	pIB->Unlock				();
}

void	_IndexStream::reset_begin	()
{
	old_pIB				= pIB;
	Destroy				();
}
void	_IndexStream::reset_end	()
{
	Create				();
	//old_pIB				= NULL;
}
