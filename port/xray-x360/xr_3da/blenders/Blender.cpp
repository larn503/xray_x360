// Blender.cpp: implementation of the IBlender class.
//
//////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#pragma hdrstop

#define _USE_32BIT_TIME_T
#include <time.h>

#include "Blender.h"
#ifdef _XBOX
#include "blender_description_le.h"
#endif

void CBlender_DESC::Setup	(LPCSTR N)
{
	// Name
	VERIFY(xr_strlen(N)<128);
	VERIFY(0==strchr(N,'.'));
	strcpy_s(cName,N);
	strlwr(cName);
	
	strcpy_s(cComputer,Core.CompName);			// Computer
#ifndef _EDITOR
	_tzset(); _time32( (__time32_t*)&cTime );	// Time
#else
	_tzset(); time  ((long*)&cTime);			// Time
#endif
};

//////////////////////////////////////////////////////////////////////
// Construction/Destruction
//////////////////////////////////////////////////////////////////////

IBlender::IBlender()
{
	oPriority.min	= 0;
	oPriority.max	= 3;
	oPriority.value	= 1;
	strcpy_s			(oT_Name,	"$base0");
	strcpy_s			(oT_xform,	"$null");
}

IBlender::~IBlender()
{

}

void	IBlender::Save(IWriter& fs )
{
	fs.w			(&description,sizeof(description));
	xrPWRITE_MARKER (fs,"General");
	xrPWRITE_PROP	(fs,"Priority",			xrPID_INTEGER,	oPriority);
	xrPWRITE_PROP	(fs,"Strict sorting",	xrPID_BOOL,		oStrictSorting);
	xrPWRITE_MARKER	(fs,"Base Texture");
	xrPWRITE_PROP	(fs,"Name",				xrPID_TEXTURE,	oT_Name);
	xrPWRITE_PROP	(fs,"Transform",		xrPID_MATRIX,	oT_xform);
}

void	IBlender::Load(	IReader& fs, u16  )
{
	// Read desc and doesn't change version
	u16	V		= description.version;
#ifdef _XBOX
	xr_blender_description_fields fields;
	if (!xr_read_blender_description_le(fs,&fields)) {
		FATAL("Invalid PC blender description"); return;
	}
	description.CLS=(CLASS_ID(fields.class_high)<<32)|CLASS_ID(fields.class_low);
	CopyMemory(description.cName,fields.name,sizeof(description.cName));
	CopyMemory(description.cComputer,fields.computer,sizeof(description.cComputer));
	description.cTime=fields.timestamp;
#else
	fs.r			(&description,sizeof(description));
#endif
	description.version	= V;

	// Properties
	xrPREAD_MARKER	(fs);
	xrPREAD_PROP	(fs,xrPID_INTEGER,	oPriority);
	xrPREAD_PROP	(fs,xrPID_BOOL,		oStrictSorting);
	xrPREAD_MARKER	(fs);
	xrPREAD_PROP	(fs,xrPID_TEXTURE,	oT_Name);
	xrPREAD_PROP	(fs,xrPID_MATRIX,	oT_xform);
}

void	IBlender::Compile(CBlender_Compile& C)
{
	if (C.bEditor)	C.SetParams	(oPriority.value,oStrictSorting.value?true:false);
	else			C.SetParams	(oPriority.value,oStrictSorting.value?true:false);
}
