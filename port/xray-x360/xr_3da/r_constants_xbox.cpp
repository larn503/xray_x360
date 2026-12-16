#include "stdafx.h"
#pragma hdrstop

#include <d3dx9.h>
#include "r_constants.h"

#ifdef _XBOX
static ref_constant xbox_find_constant(const R_constant_table::c_table& table, LPCSTR name)
{
	for (R_constant_table::c_table::const_iterator it = table.begin(); it != table.end(); ++it)
		if (0 == xr_strcmp(*(*it)->name, name)) return *it;
	return 0;
}

static bool xbox_sort_constant(ref_constant left, ref_constant right)
{
	return xr_strcmp(left->name, right->name) < 0;
}

// XDK may return a constant-table interface without embedding a raw CTAB comment.
BOOL R_constant_table::parse_xbox(void* source, u16 destination)
{
	ID3DXConstantTable* constants = static_cast<ID3DXConstantTable*>(source);
	if (!constants || (destination != RC_dest_pixel && destination != RC_dest_vertex)) return FALSE;
	D3DXCONSTANTTABLE_DESC table_desc;
	if (FAILED(constants->GetDesc(&table_desc)) || table_desc.Constants > 1024) return FALSE;

	struct entry {
		D3DXCONSTANT_DESC desc;
		u16 type, cls, index;
		BOOL sampler;
	};
	xr_vector<entry> entries;
	entries.reserve(table_desc.Constants);
	for (UINT i = 0; i < table_desc.Constants; ++i) {
		D3DXHANDLE handle = constants->GetConstant(NULL, i);
		entry e;
		UINT count = 1;
		if (!handle || FAILED(constants->GetConstantDesc(handle, &e.desc, &count)) || count != 1 ||
			!e.desc.Name || !*e.desc.Name || e.desc.RegisterIndex > 0xffff ||
			e.desc.RegisterCount == 0 || e.desc.RegisterCount > 256) return FALSE;
		e.index = u16(e.desc.RegisterIndex);
		e.type = RC_float;
		if (e.desc.RegisterSet == D3DXRS_BOOL) e.type = RC_bool;
		else if (e.desc.RegisterSet == D3DXRS_INT4) e.type = RC_int;
		else if (e.desc.RegisterSet != D3DXRS_FLOAT4 && e.desc.RegisterSet != D3DXRS_SAMPLER) return FALSE;
		e.sampler = FALSE;
		if (e.desc.RegisterSet == D3DXRS_SAMPLER && e.desc.Class != D3DXPC_OBJECT) return FALSE;
		switch (e.desc.Class) {
		case D3DXPC_SCALAR: e.cls = RC_1x1; break;
		case D3DXPC_VECTOR: e.cls = RC_1x4; break;
		case D3DXPC_MATRIX_ROWS:
			if (e.desc.Columns != 4) return FALSE;
			if (e.desc.Rows == 3 && e.desc.RegisterCount == 2) e.cls = RC_2x4;
			else if (e.desc.Rows == 3 && e.desc.RegisterCount == 3) e.cls = RC_3x4;
			else if (e.desc.Rows == 4 && e.desc.RegisterCount == 4) e.cls = RC_4x4;
			else return FALSE;
			break;
		case D3DXPC_OBJECT:
			if (e.desc.RegisterSet != D3DXRS_SAMPLER ||
				(e.desc.Type != D3DXPT_SAMPLER && e.desc.Type != D3DXPT_SAMPLER1D &&
				 e.desc.Type != D3DXPT_SAMPLER2D && e.desc.Type != D3DXPT_SAMPLER3D &&
				 e.desc.Type != D3DXPT_SAMPLERCUBE)) return FALSE;
			e.sampler = TRUE;
			e.type = RC_sampler;
			e.cls = RC_sampler;
			if (destination == RC_dest_vertex) {
				if (e.desc.RegisterIndex > 0xffff - D3DVERTEXTEXTURESAMPLER0) return FALSE;
				e.index = u16(e.desc.RegisterIndex + D3DVERTEXTEXTURESAMPLER0);
			}
			break;
		default: return FALSE;
		}
		entries.push_back(e);
	}

	for (xr_vector<entry>::const_iterator it = entries.begin(); it != entries.end(); ++it) {
		ref_constant C = xbox_find_constant(table, it->desc.Name);
		if (!C) {
			C = xr_new<R_constant>();
			C->name = it->desc.Name;
			C->destination = it->sampler ? RC_dest_sampler : destination;
			C->type = it->type;
			R_constant_load& load = it->sampler ? C->samp : (destination == RC_dest_pixel ? C->ps : C->vs);
			load.index = it->index;
			load.cls = it->cls;
			table.push_back(C);
			std::sort(table.begin(), table.end(), xbox_sort_constant);
		} else {
			if (C->type != it->type || (it->sampler && C->destination != RC_dest_sampler)) return FALSE;
			C->destination |= it->sampler ? RC_dest_sampler : destination;
			R_constant_load& load = it->sampler ? C->samp : (destination == RC_dest_pixel ? C->ps : C->vs);
			load.index = it->index;
			load.cls = it->cls;
		}
	}
	return TRUE;
}
#endif
