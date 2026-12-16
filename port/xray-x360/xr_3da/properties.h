#ifndef xrPROPERTIES_H
#define xrPROPERTIES_H

#pragma once
#pragma pack(push,4)

// Parameter/Property specifications

// *** FORMAT ***
// u32	type
// stringZ	name
// []		data

enum	xrProperties
{
	xrPID_MARKER	= 0,
	xrPID_MATRIX,		// really only name(stringZ) is written into stream
	xrPID_CONSTANT,		// really only name(stringZ) is written into stream
	xrPID_TEXTURE,		// really only name(stringZ) is written into stream
	xrPID_INTEGER,
	xrPID_FLOAT,
	xrPID_BOOL,
	xrPID_TOKEN,
	xrPID_CLSID,
	xrPID_OBJECT,		// really only name(stringZ) is written into stream
	xrPID_STRING,		// really only name(stringZ) is written into stream
	xrPID_MARKER_TEMPLATE,
	xrPID_FORCEDWORD=u32(-1)
};

struct	xrP_Integer
{
	int					value;
	int					min;
	int					max;

	xrP_Integer() : value(0), min(0), max(255)	{}
};

struct	xrP_Float
{
	float				value;
	float				min;
	float				max;

	xrP_Float()	: value(0), min(0), max(1)		{}
};

struct	xrP_BOOL
{
	BOOL				value;
	xrP_BOOL() : value(FALSE)					{}
};

struct	xrP_TOKEN
{
	struct Item {
		u32			ID;
		string64	str;
	};

	u32				IDselected;
	u32				Count;

	//--- elements:		(ID,string64)

	xrP_TOKEN()	: IDselected(0), Count(0)		{}
};

struct	xrP_CLSID
{
	CLASS_ID			Selected;
	u32				Count;
	//--- elements:		(...)

	xrP_CLSID()	: Selected(0), Count(0)			{}
};

struct	xrP_Template
{
	u32				Type;
	u32				Limit;
};

// Base class
class ENGINE_API	CPropertyBase
{
protected:

public:
	virtual 	LPCSTR		getName			()								= 0;
	virtual		LPCSTR		getComment		()								= 0;

	virtual		void		Save			(IWriter&	fs)					= 0;
	virtual		void		Load			(IReader&	fs, u16 version)	= 0;
};

// Writers
IC void		xrPWRITE		(IWriter& fs, u32 ID, LPCSTR name, LPCVOID data, u32 size )
{
	fs.w_u32			(ID);
	fs.w_stringZ		(name);
	if (data && size)	fs.w(data,size);
}
IC void		xrPWRITE_MARKER	(IWriter& fs, LPCSTR name)
{
	xrPWRITE	(fs,xrPID_MARKER,name,0,0);
}

#define xrPWRITE_PROP(FS,name,ID,data)\
{\
	xrPWRITE	(fs,ID,name,&data,sizeof(data));\
}

// Readers
#ifdef _XBOX
#include "blenders/blender_property_le.h"
#endif
IC u32	xrPREAD			(IReader& fs)
{
#ifdef _XBOX
	u32 type=0;
	if (!xr_read_property_header_le(fs,&type)) { FATAL("Invalid PC property header");return u32(-1); }
	return type;
#else
	u32 T		= fs.r_u32();
	fs.skip_stringZ	();
	return		T;
#endif
}
IC void		xrPREAD_MARKER	(IReader& fs)
{
	R_ASSERT(xrPID_MARKER==xrPREAD(fs));
}

#ifdef _XBOX
#define xrPREAD_PROP(fs,ID,data) \
{ \
	if (!xr_read_property_le(fs,ID,&data,sizeof(data))) { Debug.fatal(DEBUG_INFO,"Invalid or unsupported PC property id=%u at=%u",u32(ID),u32(fs.tell())); } \
}
#else
#define xrPREAD_PROP(fs,ID,data) \
{ \
	R_ASSERT(ID==xrPREAD(fs)); fs.r(&data,sizeof(data)); \
	switch (ID) \
	{ \
	case xrPID_TOKEN:	fs.advance(((xrP_TOKEN*)&data)->Count * sizeof(xrP_TOKEN::Item));	break; \
	case xrPID_CLSID:	fs.advance(((xrP_CLSID*)&data)->Count * sizeof(CLASS_ID));			break; \
	}; \
}
#endif

//template <class T>
//IC void		xrPWRITE_PROP	(IWriter& FS, LPCSTR name, u32 ID, T& data)
//{
//	xrPWRITE	(FS,ID,name,&data,sizeof(data));
//}

//template <class T>
//IC void		xrPREAD_PROP	(IReader& FS, u32 ID, T& data)
//{
//	R_ASSERT(ID==xrPREAD(FS)); FS.Read(&data,sizeof(data));
//	switch (ID)
//	{
//	case xrPID_TOKEN:	FS.Advance(((xrP_TOKEN*)&data)->Count * sizeof(xrP_TOKEN::Item));	break;
//	case xrPID_CLSID:	FS.Advance(((xrP_CLSID*)&data)->Count * sizeof(CLASS_ID));			break;
//	};
//}
#pragma pack(pop)
#endif // xrPROPERTIES_H
