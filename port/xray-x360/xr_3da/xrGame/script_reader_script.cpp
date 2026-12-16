////////////////////////////////////////////////////////////////////////////
//	Module 		: script_reader_script.cpp
//	Created 	: 05.10.2004
//  Modified 	: 05.10.2004
//	Author		: Dmitriy Iassenev
//	Description : Script reader
////////////////////////////////////////////////////////////////////////////

#include "pch_script.h"
#include "script_reader.h"

using namespace luabind;
#ifdef _XBOX
#include "../../xrNetServer/NET_Packet_xbox.h"

namespace {
template <class T> void script_read_into(IReader *reader, T &value)
{
    u8 bytes[sizeof(T)];
    R_ASSERT2(reader->elapsed() >= int(sizeof(T)), "Truncated Lua reader field");
    reader->r(bytes, sizeof(bytes));
    xr_packet_xbox::decode_value(value, bytes);
}

template <class T> T script_read(IReader *reader)
{
    T value;
    script_read_into(reader, value);
    return value;
}

void script_read_vector(IReader *reader, Fvector *value)
{
    script_read_into(reader, value->x);
    script_read_into(reader, value->y);
    script_read_into(reader, value->z);
}

float script_read_q16(IReader *reader, float low, float high)
{
    const u16 bits = script_read<u16>(reader);
    return (float(bits)*(high-low))/65535.f + low;
}

float script_read_angle16(IReader *reader) { return script_read_q16(reader, 0.f, PI_MUL_2); }
void script_read_dir(IReader *reader, Fvector &value) { pvDecompress(value, script_read<u16>(reader)); }
void script_read_sdir(IReader *reader, Fvector &value)
{
    script_read_dir(reader, value);
    value.mul(script_read<float>(reader));
}
}
#endif

bool r_eof(IReader *self)
{
	return			(!!self->eof());
}

LPCSTR r_stringZ(IReader *self)
{
	shared_str		temp;
	self->r_stringZ	(temp);
	return			(*temp);
}

bool r_bool(IReader *self)
{
	return			(!!self->r_u8());
}

void r_fvector3(IReader *self, Fvector *arg0)
{
	self->r_fvector3(*arg0);
}

#pragma optimize("s",on)
void CScriptReader::script_register(lua_State *L)
{
	module(L)
	[
		class_<IReader>("reader")
			.def("r_seek",			&IReader::seek			)
			.def("r_tell",			&IReader::tell			)
#ifdef _XBOX
			.def("r_vec3", &script_read_vector)
			.def("r_float", &script_read_into<float>)
			.def("r_u64", &script_read_into<u64>)
			.def("r_s64", &script_read_into<s64>)
			.def("r_u32", &script_read_into<u32>)
			.def("r_s32", &script_read_into<s32>)
			.def("r_u16", &script_read_into<u16>)
			.def("r_s16", &script_read_into<s16>)
			.def("r_u8",			(void (IReader::*)(u8&)	)(&IReader::r_u8			))
			.def("r_s8",			(void (IReader::*)(s8&)	)(&IReader::r_s8			))
			.def("r_bool",			&::r_bool				)
			.def("r_float", &script_read<float>)
			.def("r_u64", &script_read<u64>)
			.def("r_s64", &script_read<s64>)
			.def("r_u32", &script_read<u32>)
			.def("r_s32", &script_read<s32>)
			.def("r_u16", &script_read<u16>)
			.def("r_s16", &script_read<s16>)
			.def("r_u8",			(u8		(IReader::*)()	)(&IReader::r_u8			))
			.def("r_s8",			(s8		(IReader::*)()	)(&IReader::r_s8			))
			.def("r_float_q16", &script_read_q16)
			.def("r_float_q8",		&IReader::r_float_q8	)
			.def("r_angle16", &script_read_angle16)
			.def("r_angle8",		&IReader::r_angle8		)
			.def("r_dir", &script_read_dir)
			.def("r_sdir", &script_read_sdir)
#else
			.def("r_vec3",			&::r_fvector3			)
			.def("r_float",			(void (IReader::*)(float&))(&IReader::r_float		))
			.def("r_u64",			(void (IReader::*)(u64&	))(&IReader::r_u64		))
			.def("r_s64",			(void (IReader::*)(s64&	))(&IReader::r_s64		))
			.def("r_u32",			(void (IReader::*)(u32&	))(&IReader::r_u32		))
			.def("r_s32",			(void (IReader::*)(s32&	))(&IReader::r_s32		))
			.def("r_u16",			(void (IReader::*)(u16&	))(&IReader::r_u16		))
			.def("r_s16",			(void (IReader::*)(s16&	))(&IReader::r_s16		))
			.def("r_u8",			(void (IReader::*)(u8&)	)(&IReader::r_u8			))
			.def("r_s8",			(void (IReader::*)(s8&)	)(&IReader::r_s8			))
			.def("r_bool",			&::r_bool				)
			.def("r_float",			(float	(IReader::*)()	)(&IReader::r_float		))
			.def("r_u64",			(u64	(IReader::*)()	)(&IReader::r_u64		))
			.def("r_s64",			(s64	(IReader::*)()	)(&IReader::r_s64		))
			.def("r_u32",			(u32	(IReader::*)()	)(&IReader::r_u32		))
			.def("r_s32",			(s32	(IReader::*)()	)(&IReader::r_s32		))
			.def("r_u16",			(u16	(IReader::*)()	)(&IReader::r_u16		))
			.def("r_s16",			(s16	(IReader::*)()	)(&IReader::r_s16		))
			.def("r_u8",			(u8		(IReader::*)()	)(&IReader::r_u8			))
			.def("r_s8",			(s8		(IReader::*)()	)(&IReader::r_s8			))
			.def("r_float_q16",		&IReader::r_float_q16	)
			.def("r_float_q8",		&IReader::r_float_q8	)
			.def("r_angle16",		&IReader::r_angle16		)
			.def("r_angle8",		&IReader::r_angle8		)
			.def("r_dir",			&IReader::r_dir			)
			.def("r_sdir",			&IReader::r_sdir		)
#endif
			.def("r_stringZ",		&r_stringZ				)
			.def("r_elapsed",		&IReader::elapsed		)
			.def("r_advance",		&IReader::advance		)
			.def("r_eof",			&r_eof					)
	];
}
