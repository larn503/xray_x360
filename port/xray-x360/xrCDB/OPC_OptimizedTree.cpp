///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
 *	OPCODE - Optimized Collision Detection
 *	Copyright (C) 2001 Pierre Terdiman
 *	Homepage: http://www.codercorner.com/Opcode.htm
 */
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/**
 *	Contains code for optimized trees.
 *	\file		OPC_OptimizedTree.cpp
 *	\author		Pierre Terdiman
 *	\date		March, 20, 2001
 */
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/**
 *	A standard AABB tree.
 *
 *	\class		AABBCollisionTree
 *	\author		Pierre Terdiman
 *	\version	1.2
 *	\date		March, 20, 2001
*/
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/**
 *	A no-leaf AABB tree.
 *
 *	\class		AABBNoLeafTree
 *	\author		Pierre Terdiman
 *	\version	1.2
 *	\date		March, 20, 2001
*/
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/**
 *	A quantized AABB tree.
 *
 *	\class		AABBQuantizedTree
 *	\author		Pierre Terdiman
 *	\version	1.2
 *	\date		March, 20, 2001
*/
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/**
 *	A quantized no-leaf AABB tree.
 *
 *	\class		AABBQuantizedNoLeafTree
 *	\author		Pierre Terdiman
 *	\version	1.2
 *	\date		March, 20, 2001
*/
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// Precompiled Header
#include "stdafx.h"
#pragma hdrstop

using namespace Opcode;
#ifdef _XBOX
#include "OPC_TreeCache_xbox.h"
#include "OPC_PackedTree_xbox.h"
#endif

//! Compilation flag:
//! - true to fix quantized boxes (i.e. make sure they enclose the original ones)
//! - false to see the effects of quantization errors (faster, but wrong results in some cases)
static bool gFixQuantized = true;

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/**
 *	Builds an implicit tree from a standard one. An implicit tree is a complete tree (2*N-1 nodes) whose negative
 *	box pointers and primitive pointers have been made implicit, hence packing 3 pointers in one.
 *
 *	Layout for implicit trees:
 *	Node:
 *			- box
 *			- data (32-bits value)
 *
 *	if data's LSB = 1 =>	remaining bits are a primitive pointer
 *	else					remaining bits are a P-node pointer, and N = P + 1
 *
 *	\relates	AABBCollisionNode
 *	\fn			_BuildCollisionTree(AABBCollisionNode* linear, const udword boxid, udword& curid, const AABBTreeNode* curnode)
 *	\param		linear		[in] base address of destination nodes
 *	\param		boxid		[in] index of destination node
 *	\param		curid		[in] current running index
 *	\param		curnode		[in] current node from input tree
 */
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
static void _BuildCollisionTree(AABBCollisionNode* linear, const udword boxid, udword& curid, const AABBTreeNode* curnode)
{
	// Current node from input tree is "curnode". Must be flattened into "linear[boxid]".

	// Store the AABB
	curnode->GetAABB()->GetCenter(linear[boxid].mAABB.mCenter);
	curnode->GetAABB()->GetExtents(linear[boxid].mAABB.mExtents);
	// Store remaining info
	if(curnode->IsLeaf())
	{
		// The input tree must be complete => i.e. one primitive/leaf
		ASSERT(curnode->GetNbPrimitives()==1);
		// Get the primitive index from the input tree
		udword PrimitiveIndex = curnode->GetPrimitives()[0];
		// Setup box data as the primitive index, marked as leaf
		linear[boxid].mData = (PrimitiveIndex<<1)|1;
	}
	else
	{
		// To make the negative one implicit, we must store P and N in successive order
		udword PosID = curid++;	// Get a _new_ id for positive child
		udword NegID = curid++;	// Get a _new_ id for negative child
		// Setup box data as the forthcoming _new_ P pointer
		linear[boxid].mData = (uintptr_t)&linear[PosID];
		// Make sure it's not marked as leaf
		ASSERT(!(linear[boxid].mData&1));
		// Recurse with _new_ IDs
		_BuildCollisionTree(linear, PosID, curid, curnode->GetPos());
		_BuildCollisionTree(linear, NegID, curid, curnode->GetNeg());
	}
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/**
 *	Builds a "no-leaf" tree from a standard one. This is a tree whose leaf nodes have been removed.
 *
 *	Layout for no-leaf trees:
 *
 *	Node:
 *			- box
 *			- P pointer => a node (LSB=0) or a primitive (LSB=1)
 *			- N pointer => a node (LSB=0) or a primitive (LSB=1)
 *
 *	\relates	AABBNoLeafNode
 *	\fn			_BuildNoLeafTree(AABBNoLeafNode* linear, const udword boxid, udword& curid, const AABBTreeNode* curnode)
 *	\param		linear		[in] base address of destination nodes
 *	\param		boxid		[in] index of destination node
 *	\param		curid		[in] current running index
 *	\param		curnode		[in] current node from input tree
 */
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
static void _BuildNoLeafTree(AABBNoLeafNode* linear, const udword boxid, udword& curid, const AABBTreeNode* curnode)
{
	const AABBTreeNode* P = curnode->GetPos();
	const AABBTreeNode* N = curnode->GetNeg();
	// Leaf nodes here?!
	ASSERT(P);
	ASSERT(N);
	// Internal node => keep the box
	curnode->GetAABB()->GetCenter(linear[boxid].mAABB.mCenter);
	curnode->GetAABB()->GetExtents(linear[boxid].mAABB.mExtents);

	if(P->IsLeaf())
	{
		// The input tree must be complete => i.e. one primitive/leaf
		ASSERT(P->GetNbPrimitives()==1);
		// Get the primitive index from the input tree
		udword PrimitiveIndex = P->GetPrimitives()[0];
		// Setup prev box data as the primitive index, marked as leaf
		linear[boxid].mData = (PrimitiveIndex<<1)|1;
	}
	else
	{
		// Get a _new_ id for positive child
		udword PosID = curid++;
		// Setup box data
		linear[boxid].mData = (uintptr_t)&linear[PosID];
		// Make sure it's not marked as leaf
		ASSERT(!(linear[boxid].mData&1));
		// Recurse
		_BuildNoLeafTree(linear, PosID, curid, P);
	}

	if(N->IsLeaf())
	{
		// The input tree must be complete => i.e. one primitive/leaf
		ASSERT(N->GetNbPrimitives()==1);
		// Get the primitive index from the input tree
		udword PrimitiveIndex = N->GetPrimitives()[0];
		// Setup prev box data as the primitive index, marked as leaf
		linear[boxid].mData2 = (PrimitiveIndex<<1)|1;
	}
	else
	{
		// Get a _new_ id for positive child
		udword NegID = curid++;
		// Setup box data
		linear[boxid].mData2 = (uintptr_t)&linear[NegID];
		// Make sure it's not marked as leaf
		ASSERT(!(linear[boxid].mData2&1));
		// Recurse
		_BuildNoLeafTree(linear, NegID, curid, N);
	}
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/**
 *	Constructor.
 */
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
AABBCollisionTree::AABBCollisionTree() : mNodes(null)
{
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/**
 *	Destructor.
 */
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
AABBCollisionTree::~AABBCollisionTree()
{
	xr_free(mNodes);
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/**
 *	Builds the collision tree from a generic AABB tree.
 *	\param		tree			[in] generic AABB tree
 *	\return		true if success
 */
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
bool AABBCollisionTree::Build(AABBTree* tree)
{
	// Checkings
	if(!tree)	return false;
	// Check the input tree is complete
	udword NbTriangles	= tree->GetNbPrimitives();
	udword NbNodes		= tree->GetNbNodes();
	if(NbNodes!=NbTriangles*2-1)	return false;

	// Get nodes
	mNbNodes	= NbNodes;
	mNodes		= xr_alloc<AABBCollisionNode>(mNbNodes);
	CHECKALLOC	(mNodes);
	ZeroMemory	(mNodes,mNbNodes*sizeof(AABBCollisionNode));

	// Build the tree
	udword CurID = 1;
	_BuildCollisionTree(mNodes, 0, CurID, tree);
	ASSERT(CurID==mNbNodes);

#ifdef __ICECORE_H__
	Log("Original tree: %d nodes, depth %d\n", NbNodes, tree->ComputeDepth());
	Log("AABB Collision tree: %d nodes, %d bytes - Alignment: %d\n", mNbNodes, GetUsedBytes(), Alignment(udword(mNodes)));
#endif

	return true;
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/**
 *	Constructor.
 */
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
AABBNoLeafTree::AABBNoLeafTree() : mNodes(null)
#ifdef _XBOX
    , packed(NULL)
#endif
{
}

#ifdef _XBOX
// Emit the same positive-first layout as _BuildNoLeafTree while the
// stock splitter still owns the primitive ordering. Only the active
// branch and the primitive index array are needed during construction.
template<class Output>
bool AABBNoLeafTree::WriteBranch(AABBTreeBuilder& builder, udword* indices, udword count, udword& used, udword& link, Output& output)
{
    if (count == 1) {
        link = (uintptr_t(indices[0]) << 1) | 1;
        return true;
    }
    if (!count || used >= mNbNodes)
        return false;
    AABBTreeNode source;
    source.mNodePrimitives = indices;
    source.mNbPrimitives = count;
    if (!builder.ComputeGlobalBox(indices, count, source.mBV))
        return false;
    udword positive = 0;
    if (!source.Subdivide(&builder, &positive) || !positive || positive >= count)
        return false;
    const udword index=used++;
    CollisionAABB& bounds=output.bounds(index);
    source.mBV.GetCenter(bounds.mCenter);
    source.mBV.GetExtents(bounds.mExtents);
    link=index*2;
    udword left,right;
    return WriteBranch(builder,indices,positive,used,left,output) &&
           WriteBranch(builder,indices+positive,count-positive,used,right,output) &&
           output.set_children(index,left,right);
}

udword AABBNoLeafTree::GetUsedBytes() const
{
    return packed ? packed->bytes() : mNbNodes*sizeof(AABBNoLeafNode);
}

bool AABBNoLeafTree::BuildDirect(AABBTreeBuilder& builder,bool compact)
{
    const udword count = builder.mNbPrimitives;
    if (count < 2 || count > u32(-1) / sizeof(AABBNoLeafNode) || mNodes || packed)
        return false;
    mNbNodes = count - 1;
    if (compact) {
        packed=xr_new<cform_cache::PackedTree>();
        if (packed && !packed->allocate(count)) xr_delete(packed);
    } else {
        mNodes=xr_alloc<AABBNoLeafNode>(mNbNodes);
    }
    udword* indices = xr_alloc<udword>(count);
    udword used = 0;
    udword root = u32(-1);
    bool ok = false;
    if ((mNodes || packed) && indices) {
        for (udword i = 0; i < count; ++i)
            indices[i] = i;
        builder.SetNbInvalidSplits(0);
        cform_cache::PointerTreeOutput native(mNodes);
        ok = packed ? WriteBranch(builder,indices,count,used,root,*packed) :
                      WriteBranch(builder,indices,count,used,root,native);
        ok = ok && used==mNbNodes && root==0;
    }
    Msg("XBOX_CFORM_DIRECT_TREE triangles=%u nodes=%u index_bytes=%u tree_bytes=%u output_allocated=%u indices_allocated=%u ok=%u",
        count, used, count * sizeof(udword), GetUsedBytes(),
        (packed || mNodes) ? 1 : 0, indices ? 1 : 0, ok ? 1 : 0);
    xr_free(indices);
    if (!ok) {
        xr_delete(packed);
        xr_free(mNodes);
        mNbNodes = 0;
    }
    return ok;
}

bool AABBNoLeafTree::BuildDirectCached(AABBTreeBuilder& builder, udword vertexCount, udword vertexCrc,
    udword triangleCrc, const char* directory, bool compact)
{
    const cform_cache::Key key={vertexCount,builder.mNbPrimitives,builder.mRules,vertexCrc,triangleCrc};
    if (mNodes || packed || key.triangles<2 || key.triangles>u32(-1)/sizeof(AABBNoLeafNode)) return false;
    char file[320], temporary[384];
    if (sprintf_s(file,sizeof(file),"%s\\%08x-%08x-%08x.xcb",directory,vertexCrc,triangleCrc,key.rules)<0)
        return BuildDirect(builder,compact);
    const DWORD start=GetTickCount();
    HANDLE input=CreateFileA(file,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if (input!=INVALID_HANDLE_VALUE) {
        AABBNoLeafNode* candidate=NULL;
        if (cform_cache::match_header(input,key)) {
            if (compact) {
                packed=xr_new<cform_cache::PackedTree>();
                if (packed && (!packed->allocate(key.triangles) || !cform_cache::read_tree(input,key,*packed)))
                    xr_delete(packed);
            } else {
                candidate=xr_alloc<AABBNoLeafNode>(key.triangles-1);
                if (candidate && !cform_cache::read_nodes(input,key,candidate)) xr_free(candidate);
            }
        }
        CloseHandle(input);
        if (candidate || packed) {
            mNodes=candidate;
            mNbNodes=key.triangles-1;
            Msg("XBOX_CFORM_CACHE hit triangles=%u bytes=%I64u ms=%u",key.triangles,cform_cache::disk_size(key.triangles),GetTickCount()-start);
            return true;
        }
        Msg("XBOX_CFORM_CACHE rejected file=%s",file);
    }
    if (!BuildDirect(builder,compact)) return false;
    const DWORD built=GetTickCount();
    if (!CreateDirectoryA(directory,NULL) && GetLastError()!=ERROR_ALREADY_EXISTS) {
        Msg("XBOX_CFORM_CACHE write_skipped directory_error=%u",GetLastError());
        return true;
    }
    if (sprintf_s(temporary,sizeof(temporary),"%s.%08x-%08x.tmp",file,GetCurrentThreadId(),built)<0) return true;
    HANDLE output=CreateFileA(temporary,GENERIC_WRITE,0,NULL,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
    if (output==INVALID_HANDLE_VALUE) {
        Msg("XBOX_CFORM_CACHE write_skipped open_error=%u",GetLastError());
        return true;
    }
    const bool written=packed ? cform_cache::write_tree_data(output,key,*packed) : cform_cache::write_tree(output,key,mNodes);
    const bool closed=CloseHandle(output)!=FALSE;
    const bool published=written && closed && MoveFileExA(temporary,file,MOVEFILE_REPLACE_EXISTING);
    if (!published) DeleteFileA(temporary);
    Msg("XBOX_CFORM_CACHE cold published=%u triangles=%u bytes=%I64u build_ms=%u store_ms=%u",
        unsigned(published),key.triangles,cform_cache::disk_size(key.triangles),built-start,GetTickCount()-built);
    return true;
}
#endif

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/**
 *	Destructor.
 */
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
AABBNoLeafTree::~AABBNoLeafTree()
{
#ifdef _XBOX
    xr_delete(packed);
#endif
	xr_free(mNodes);
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/**
 *	Builds the collision tree from a generic AABB tree.
 *	\param		tree			[in] generic AABB tree
 *	\return		true if success
 */
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
bool AABBNoLeafTree::Build(AABBTree* tree)
{
	// Checkings
	if(!tree)	return false;
	// Check the input tree is complete
	udword NbTriangles	= tree->GetNbPrimitives();
	udword NbNodes		= tree->GetNbNodes();
	if(NbNodes!=NbTriangles*2-1)	return false;

	// Get nodes
	mNbNodes	= NbTriangles-1;
	mNodes		= xr_alloc<AABBNoLeafNode>(mNbNodes);
	CHECKALLOC	(mNodes);
	ZeroMemory	(mNodes,mNbNodes*sizeof(AABBNoLeafNode));

	// Build the tree
	udword CurID = 1;
	_BuildNoLeafTree(mNodes, 0, CurID, tree);
	ASSERT(CurID==mNbNodes);

#ifdef __ICECORE_H__
	Log("Original tree: %d nodes, depth %d\n", NbNodes, tree->ComputeDepth());
	Log("AABB quantized tree: %d nodes, %d bytes - Alignment: %d\n", mNbNodes, GetUsedBytes(), Alignment(udword(mNodes)));
#endif

	return true;
}

// Quantization notes:
// - We could use the highest bits of mData to store some more quantized bits. Dequantization code
//   would be slightly more complex, but number of overlap tests would be reduced (and anyhow those
//   bits are currently wasted). Of course it's not possible if we move to 16 bits mData.
// - Something like "16 bits floats" could be tested, to bypass the int-to-float conversion.
// - A dedicated BV-BV test could be used, dequantizing while testing for overlap. (i.e. it's some
//   lazy-dequantization which may save some work in case of early exits). At the very least some
//   muls could be saved by precomputing several more matrices. But maybe not worth the pain.
// - Do we need to dequantize anyway? Not doing the extents-related muls only implies the box has
//   been scaled, for example.
// - The deeper we move into the hierarchy, the smaller the extents should be. May not need a fixed
//   number of quantization bits. Even better, could probably be best delta-encoded.

// Find max values (could use the first node only with min/max boxes)
#define FIND_MAX_VALUES																			\
	/* Get max values */																		\
	Point CMax(flt_min, flt_min, flt_min);												\
	Point EMax(flt_min, flt_min, flt_min);												\
	for(udword i=0;i<mNbNodes;i++)																\
	{																							\
		if(_abs(Nodes[i].mAABB.mCenter.x)>CMax.x)	CMax.x = _abs(Nodes[i].mAABB.mCenter.x);	\
		if(_abs(Nodes[i].mAABB.mCenter.y)>CMax.y)	CMax.y = _abs(Nodes[i].mAABB.mCenter.y);	\
		if(_abs(Nodes[i].mAABB.mCenter.z)>CMax.z)	CMax.z = _abs(Nodes[i].mAABB.mCenter.z);	\
		if(_abs(Nodes[i].mAABB.mExtents.x)>EMax.x)	EMax.x = _abs(Nodes[i].mAABB.mExtents.x);	\
		if(_abs(Nodes[i].mAABB.mExtents.y)>EMax.y)	EMax.y = _abs(Nodes[i].mAABB.mExtents.y);	\
		if(_abs(Nodes[i].mAABB.mExtents.z)>EMax.z)	EMax.z = _abs(Nodes[i].mAABB.mExtents.z);	\
	}

#define INIT_QUANTIZATION							\
	udword nbc=15;	/* Keep one bit for sign */		\
	udword nbe=15;	/* Keep one bit for fix */		\
	if(!gFixQuantized) nbe++;						\
													\
	/* Compute quantization coeffs */				\
	Point CQuantCoeff, EQuantCoeff;					\
	CQuantCoeff.x = float((1<<nbc)-1)/CMax.x;		\
	CQuantCoeff.y = float((1<<nbc)-1)/CMax.y;		\
	CQuantCoeff.z = float((1<<nbc)-1)/CMax.z;		\
	EQuantCoeff.x = float((1<<nbe)-1)/EMax.x;		\
	EQuantCoeff.y = float((1<<nbe)-1)/EMax.y;		\
	EQuantCoeff.z = float((1<<nbe)-1)/EMax.z;		\
	/* Compute and save dequantization coeffs */	\
	mCenterCoeff.x = 1.0f / CQuantCoeff.x;			\
	mCenterCoeff.y = 1.0f / CQuantCoeff.y;			\
	mCenterCoeff.z = 1.0f / CQuantCoeff.z;			\
	mExtentsCoeff.x = 1.0f / EQuantCoeff.x;			\
	mExtentsCoeff.y = 1.0f / EQuantCoeff.y;			\
	mExtentsCoeff.z = 1.0f / EQuantCoeff.z;

#define PERFORM_QUANTIZATION														\
	/* Quantize */																	\
	((float*)mNodes[i].mAABB.mCenter)[0] = sword(Nodes[i].mAABB.mCenter.x * CQuantCoeff.x);	\
	((float*)mNodes[i].mAABB.mCenter)[1] = sword(Nodes[i].mAABB.mCenter.y * CQuantCoeff.y);	\
	((float*)mNodes[i].mAABB.mCenter)[2] = sword(Nodes[i].mAABB.mCenter.z * CQuantCoeff.z);	\
	((float*)mNodes[i].mAABB.mExtents)[0] = uword(Nodes[i].mAABB.mExtents.x * EQuantCoeff.x);	\
	((float*)mNodes[i].mAABB.mExtents)[1] = uword(Nodes[i].mAABB.mExtents.y * EQuantCoeff.y);	\
	((float*)mNodes[i].mAABB.mExtents)[2] = uword(Nodes[i].mAABB.mExtents.z * EQuantCoeff.z);	\
	/* Fix quantized boxes */														\
	if(gFixQuantized)																\
	{																				\
		/* Make sure the quantized box is still valid */							\
		Point Max = Nodes[i].mAABB.mCenter + Nodes[i].mAABB.mExtents;				\
		Point Min = Nodes[i].mAABB.mCenter - Nodes[i].mAABB.mExtents;				\
		/* For each axis */															\
		for(udword j=0;j<3;j++)														\
		{	/* Dequantize the box center */											\
			float qc = float(((float*)mNodes[i].mAABB.mCenter)[j]) * ((float*)mCenterCoeff)[j];			\
			bool FixMe=true;														\
			do																		\
			{	/* Dequantize the box extent */										\
				float qe = float(((float*)mNodes[i].mAABB.mExtents)[j]) * ((float*)mExtentsCoeff)[j];	\
				/* Compare real & dequantized values */								\
				if(qc+qe<((float*)Max)[j] || qc-qe>((float*)Min)[j])	((float*)mNodes[i].mAABB.mExtents)[j]++;	\
				else								FixMe=false;					\
				/* Prevent wrapping */												\
				if(!((float*)mNodes[i].mAABB.mExtents)[j])									\
				{																	\
					((float*)mNodes[i].mAABB.mExtents)[j]=0xffff;								\
					FixMe=false;													\
				}																	\
			}while(FixMe);															\
		}																			\
	}

#define REMAP_DATA(member)											\
	/* Fix data */													\
	Data = Nodes[i].member;											\
	if(!(Data&1))													\
	{																\
		/* Compute box number */									\
		size_t Nb = (Data - uintptr_t(Nodes))/Nodes[i].GetNodeSize();	\
		Data = uintptr_t(&mNodes[Nb]);									\
	}																\
	/* ...remapped */												\
	mNodes[i].member = Data;

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/**
 *	Constructor.
 */
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
AABBQuantizedTree::AABBQuantizedTree() : mNodes(null)
{
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/**
 *	Destructor.
 */
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
AABBQuantizedTree::~AABBQuantizedTree()
{
	xr_free(mNodes);
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/**
 *	Builds the collision tree from a generic AABB tree.
 *	\param		tree			[in] generic AABB tree
 *	\return		true if success
 */
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
bool AABBQuantizedTree::Build(AABBTree* tree)
{
	// Checkings
	if(!tree)	return false;
	// Check the input tree is complete
	udword NbTriangles	= tree->GetNbPrimitives();
	udword NbNodes		= tree->GetNbNodes();
	if(NbNodes!=NbTriangles*2-1)	return false;

	// Get nodes
	mNbNodes					= NbNodes;
	AABBCollisionNode*	Nodes	= xr_alloc<AABBCollisionNode>(mNbNodes);
	CHECKALLOC			(Nodes);
	ZeroMemory			(Nodes,mNbNodes*sizeof(AABBCollisionNode));

	// Build the tree
	udword CurID = 1;
	_BuildCollisionTree(Nodes, 0, CurID, tree);

	// Quantize
	{
		mNodes		= xr_alloc<AABBQuantizedNode>(mNbNodes);
		CHECKALLOC	(mNodes);
		ZeroMemory	(mNodes,mNbNodes*sizeof(AABBQuantizedNode));

		// Get max values
		FIND_MAX_VALUES

		// Quantization
		INIT_QUANTIZATION

		// Quantize
		uintptr_t Data;
		for(i=0;i<mNbNodes;i++)
		{
			PERFORM_QUANTIZATION
			REMAP_DATA(mData)
		}

		xr_free(Nodes);
	}

#ifdef __ICECORE_H__
	Log("Original tree: %d nodes, depth %d\n", NbNodes, tree->ComputeDepth());
	Log("AABB quantized tree: %d nodes, %d bytes - Alignment: %d\n", mNbNodes, GetUsedBytes(), Alignment(udword(mNodes)));
#endif
	return true;
}



///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/**
 *	Constructor.
 */
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
AABBQuantizedNoLeafTree::AABBQuantizedNoLeafTree() : mNodes(null)
{
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/**
 *	Destructor.
 */
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
AABBQuantizedNoLeafTree::~AABBQuantizedNoLeafTree()
{
	xr_free(mNodes);
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/**
 *	Builds the collision tree from a generic AABB tree.
 *	\param		tree			[in] generic AABB tree
 *	\return		true if success
 */
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
bool AABBQuantizedNoLeafTree::Build(AABBTree* tree)
{
	// Checkings
	if(!tree)	return false;
	// Check the input tree is complete
	udword NbTriangles	= tree->GetNbPrimitives();
	udword NbNodes		= tree->GetNbNodes();
	if(NbNodes!=NbTriangles*2-1)	return false;

	// Get nodes
	mNbNodes				= NbTriangles-1;
	AABBNoLeafNode* Nodes	= xr_alloc<AABBNoLeafNode>(mNbNodes);
	CHECKALLOC		(Nodes);
	ZeroMemory		(Nodes,	mNbNodes*sizeof(AABBNoLeafNode));

	// Build the tree
	udword CurID = 1;
	_BuildNoLeafTree(Nodes, 0, CurID, tree);
	ASSERT(CurID==mNbNodes);

	// Quantize
	{
		mNodes		= xr_alloc<AABBQuantizedNoLeafNode>(mNbNodes);
		CHECKALLOC	(mNodes);
		ZeroMemory	(mNodes,mNbNodes*sizeof(AABBQuantizedNoLeafNode));

		// Get max values
		FIND_MAX_VALUES

		// Quantization
		INIT_QUANTIZATION

		// Quantize
		uintptr_t Data;
		for(i=0;i<mNbNodes;i++)
		{
			PERFORM_QUANTIZATION
			REMAP_DATA(mData)
			REMAP_DATA(mData2)
		}

		xr_free(Nodes);
	}

#ifdef __ICECORE_H__
	Log("Original tree: %d nodes, depth %d\n", NbNodes, tree->ComputeDepth());
	Log("AABB quantized no-leaf tree: %d nodes, %d bytes - Alignment: %d\n", mNbNodes, GetUsedBytes(), Alignment(udword(mNodes)));
#endif

	return true;
}
