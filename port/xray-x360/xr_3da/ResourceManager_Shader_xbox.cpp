#include "stdafx.h"
#pragma hdrstop
#ifdef _XBOX
#include <d3dx9.h>
#include "render.h"
#include "ResourceManager.h"
#include "r_shader_device_xbox.h"
#include "xrRender_R1/r1_resource_shader_services_xbox.h"
#include "xrRender_R1/r1_screen_xbox.h"
#include "xrRender_R1/r1_skin_palette_xbox.h"

template <class T>
BOOL	reclaim		(xr_vector<T*>& vec, const T* ptr)
{
	xr_vector<T*>::iterator it	= vec.begin	();
	xr_vector<T*>::iterator end	= vec.end	();
	for (; it!=end; it++)
		if (*it == ptr)	{ vec.erase	(it); return TRUE; }
		return FALSE;
}

//--------------------------------------------------------------------------------------------------------------
class	includer				: public ID3DXInclude
{
public:
	HRESULT __stdcall	Open	(D3DXINCLUDE_TYPE IncludeType, LPCSTR pFileName, LPCVOID pParentData, LPCVOID *ppData, UINT *pBytes
#ifdef _XBOX
		, LPSTR pFullPath, DWORD cbFullPath
#endif
	)
	{
#ifdef _XBOX
		if (!pFullPath || !cbFullPath || xr_strlen(pFileName) >= cbFullPath) return E_FAIL;
		strcpy_s(pFullPath, cbFullPath, pFileName);
#endif
		string_path				pname;
		strconcat				(sizeof(pname),pname,xr_r1_resource_shader_path_xbox(),pFileName);
		IReader*		R		= FS.r_open	("$game_shaders$",pname);
		if (0==R)				{
			// possibly in shared directory or somewhere else - open directly
			R					= FS.r_open	("$game_shaders$",pFileName);
			if (0==R)			return			E_FAIL;
		}

		// duplicate and zero-terminate
		u32				size	= R->length();
		u8*				data	= xr_alloc<u8>	(size + 1);
		CopyMemory			(data,R->pointer(),size);
		data[size]				= 0;
        if (0 == strcmp(pFileName, "skin.h")) {
            const char* error = XrR1SkinPalette::adapt_include((char*)data, size);
            R_ASSERT3(!error, "Native R1 skin palette declaration", error);
        }
        if (0 == strcmp(pFileName, "common.h")) {
            const char* const original = "dot(w_pos,fog_plane)";
            const char* body = strstr(reinterpret_cast<const char*>(data),original);
            const char* function = strstr(reinterpret_cast<const char*>(data),"calc_fogging");
            if (function && body && function < body) {
                const char* line = function;
                while (line > reinterpret_cast<const char*>(data) && line[-1] != '\n') --line;
                xr_string source(reinterpret_cast<const char*>(data),size);
                source.replace(body-reinterpret_cast<const char*>(data),strlen(original),
                    "(xr_cell_radial_fog.w > 0 ? "
                    "(xr_cell_radial_fog.z-length(w_pos.xz-xr_cell_radial_fog.xy))*xr_cell_radial_fog.w "
                    ": dot(w_pos,fog_plane))");
                source.insert(line-reinterpret_cast<const char*>(data),"uniform float4 xr_cell_radial_fog;\n");
                xr_free(data);
                size = u32(source.size());
                data = xr_alloc<u8>(size+1);
                CopyMemory(data,source.c_str(),size+1);
            }
        }
		FS.r_close				(R);

		*ppData					= data;
		*pBytes					= size;
		return	D3D_OK;
	}
	HRESULT __stdcall	Close	(LPCVOID	pData)
	{
		xr_free	(pData);
		return	D3D_OK;
	}
};

//--------------------------------------------------------------------------------------------------------------
SVS*	CResourceManager::_CreateVS		(LPCSTR _name)
{
	string_path			name;
	strcpy_s				(name,_name);
	if (!xr_r1_is_screen_vertex_xbox(_name) && 0 == xr_r1_resource_skinning_xbox())	strcat(name,"_0");
	if (!xr_r1_is_screen_vertex_xbox(_name) && 1 == xr_r1_resource_skinning_xbox())	strcat(name,"_1");
	if (!xr_r1_is_screen_vertex_xbox(_name) && 2 == xr_r1_resource_skinning_xbox())	strcat(name,"_2");
	LPSTR N				= LPSTR		(name);
	map_VS::iterator I	= m_vs.find	(N);
	if (I!=m_vs.end())	return I->second;
	else
	{
		SVS*	_vs					= xr_new<SVS>	();
		_vs->dwFlags				|= xr_resource_flagged::RF_REGISTERED;
		m_vs.insert					(mk_pair(_vs->set_name(name),_vs));
        if (xr_r1_is_screen_vertex_xbox(_name)) {
            _vs->vs=NULL;
            ID3DXBuffer* code=NULL;ID3DXBuffer* errors=NULL;
            ID3DXConstantTable* metadata=NULL;
            const bool rhw=xr_r1_is_rhw_screen_vertex_xbox(_name);
            HRESULT status=rhw?xr_r1_compile_rhw_screen_vertex_xbox(&code,&errors,&metadata):
                xr_r1_compile_screen_vertex_xbox(&code,&errors);
            if (SUCCEEDED(status)) {
                if(rhw)status=xr_r1_create_vs_xbox(HW.pDevice,code,metadata,&_vs->vs,&_vs->constants);
                else status=HW.pDevice->CreateVertexShader((DWORD*)code->GetBufferPointer(),&_vs->vs);
            }
            if (FAILED(status) && errors) Log("! screen vertex shader: ",(LPCSTR)errors->GetBufferPointer());
            _RELEASE(code);_RELEASE(errors);_RELEASE(metadata);
            // Preconverted postprocess has no constants. Raw XYZRHW uses
            // actual reflected viewport metadata and a genuine constant binder.
            if(!rhw)_vs->constants.clear();
            R_CHK(status);
            return _vs;
        }
		if (0==stricmp(_name,"null"))	{
			_vs->vs				= NULL;
			return _vs;
		}

		includer					Includer;
		LPD3DXBUFFER				pShaderBuf	= NULL;
		LPD3DXBUFFER				pErrorBuf	= NULL;
#ifdef _XBOX
		LPD3DXCONSTANTTABLE		pConstants	= NULL;
#else
		LPD3DXSHADER_CONSTANTTABLE	pConstants	= NULL;
#endif
		HRESULT						_hr			= S_OK;
		string_path					cname;
		strconcat					(sizeof(cname),cname,xr_r1_resource_shader_path_xbox(),_name,".vs");
		FS.update_path				(cname,	"$game_shaders$", cname);
//		LPCSTR						target		= NULL;

		IReader*					fs			= FS.r_open(cname);
		R_ASSERT3					(fs, "shader file doesnt exist", cname);

		// Select target
		LPCSTR						c_target	= "vs_2_0";
		LPCSTR						c_entry		= "main";
		/*if (HW.Caps.geometry.dwVersion>=CAP_VERSION(3,0))			target="vs_3_0";
		else*/ if (HW.Caps.geometry_major>=2)						c_target="vs_2_0";
		else 														c_target="vs_1_1";

		LPSTR pfs					= xr_alloc<char>(fs->length() + 1);
		strncpy						(pfs, (LPCSTR)fs->pointer(), fs->length());
		pfs							[fs->length()] = 0;

		if (strstr(pfs, "main_vs_1_1"))			{ c_target = "vs_1_1"; c_entry = "main_vs_1_1";	}
		if (strstr(pfs, "main_vs_2_0"))			{ c_target = "vs_2_0"; c_entry = "main_vs_2_0";	}
		
		xr_free(pfs);

		// vertex
		R_ASSERT2					(fs,cname);
		_hr = xr_r1_compile_resource_xbox(name,LPCSTR(fs->pointer()),fs->length(), NULL, &Includer, c_entry, c_target, D3DXSHADER_DEBUG | D3DXSHADER_PACKMATRIX_ROWMAJOR /*| D3DXSHADER_PREFER_FLOW_CONTROL*/, &pShaderBuf, &pErrorBuf,
#ifdef _XBOX
			&pConstants);
#else
			NULL);
#endif
//		_hr = D3DXCompileShader		(LPCSTR(fs->pointer()),fs->length(), NULL, &Includer, "main", target, D3DXSHADER_DEBUG | D3DXSHADER_PACKMATRIX_ROWMAJOR, &pShaderBuf, &pErrorBuf, NULL);
		FS.r_close					(fs);

		if (SUCCEEDED(_hr))
		{
			if (pShaderBuf)
			{
#ifdef _XBOX
				_hr = xr_r1_create_vs_xbox(HW.pDevice, pShaderBuf, pConstants, &_vs->vs, &_vs->constants);
#else
				_hr = HW.pDevice->CreateVertexShader	((DWORD*)pShaderBuf->GetBufferPointer(), &_vs->vs);
				if (SUCCEEDED(_hr))	{
					LPCVOID			data		= NULL;
					_hr	= D3DXFindShaderComment	((DWORD*)pShaderBuf->GetBufferPointer(),MAKEFOURCC('C','T','A','B'),&data,NULL);
					if (SUCCEEDED(_hr) && data)
					{
						pConstants				= LPD3DXSHADER_CONSTANTTABLE(data);
						_vs->constants.parse	(pConstants,0x2);
					} else	_hr = E_FAIL;
				}
#endif
			}
			else	_hr = E_FAIL;
		} else {
            Msg("R1_VS_COMPILE_FAILED name=%s source=%s entry=%s target=%s skinning=%d hr=%08x", name, cname, c_entry, c_target, xr_r1_resource_skinning_xbox(), (unsigned)_hr);
			VERIFY	(pErrorBuf);
			Log		("! error: ",(LPCSTR)pErrorBuf->GetBufferPointer());
		}
		_RELEASE	(pShaderBuf);
		_RELEASE	(pErrorBuf);
#ifdef _XBOX
		_RELEASE	(pConstants);
#else
		pConstants	= NULL;
#endif
		R_CHK		(_hr);
		return		_vs;
	}
}

void	CResourceManager::_DeleteVS			(const SVS* vs)
{
	if (0==(vs->dwFlags&xr_resource_flagged::RF_REGISTERED))	return;
	LPSTR N				= LPSTR		(*vs->cName);
	map_VS::iterator I	= m_vs.find	(N);
	if (I!=m_vs.end())	{
		m_vs.erase(I);
		return;
	}
	Msg	("! ERROR: Failed to find compiled vertex-shader '%s'",*vs->cName);
}

//--------------------------------------------------------------------------------------------------------------
SPS*	CResourceManager::_CreatePS			(LPCSTR name)
{
    return _CreatePS(name,false);
}

SPS* CResourceManager::_CreatePS(LPCSTR name,bool shader_fog)
{
    string_path key;
    strconcat(sizeof(key),key,name,shader_fog?"(xbox_fog)":"");
	LPSTR N				= LPSTR(key);
	map_PS::iterator I	= m_ps.find	(N);
	if (I!=m_ps.end())	return		I->second;
	else
	{
		SPS*	_ps					=	xr_new<SPS>	();
		_ps->dwFlags				|=	xr_resource_flagged::RF_REGISTERED;
		m_ps.insert					(mk_pair(_ps->set_name(key),_ps));
		if (0==stricmp(name,"null"))	{
			_ps->ps				= NULL;
			return _ps;
		}

		// Open file
		includer					Includer;
		string_path					cname;
		strconcat					(sizeof(cname), cname,xr_r1_resource_shader_path_xbox(),name,".ps");
		FS.update_path				(cname,	"$game_shaders$", cname);

		// duplicate and zero-terminate
		IReader*		R		= FS.r_open(cname);
		R_ASSERT2				(R,cname);
		u32				size	= R->length();
		char*			data	= xr_alloc<char>(size + 1);
		CopyMemory			(data,R->pointer(),size);
		data[size]				= 0;
		FS.r_close				(R);

		// Select target
		LPCSTR						c_target	= "ps_2_0";
		LPCSTR						c_entry		= "main";
		if (strstr(data,"main_ps_1_1"))			{ c_target = "ps_1_1"; c_entry = "main_ps_1_1";	}
		if (strstr(data,"main_ps_1_2"))			{ c_target = "ps_1_2"; c_entry = "main_ps_1_2";	}
		if (strstr(data,"main_ps_1_3"))			{ c_target = "ps_1_3"; c_entry = "main_ps_1_3";	}
		if (strstr(data,"main_ps_1_4"))			{ c_target = "ps_1_4"; c_entry = "main_ps_1_4";	}
		if (strstr(data,"main_ps_2_0"))			{ c_target = "ps_2_0"; c_entry = "main_ps_2_0";	}

        if (!stricmp(name, "model_def_hq") || !stricmp(name, "model_env_hq")) {
            const bool environment = !stricmp(name, "model_env_hq");
            const char* declaration = environment
                ? "half2 \ttc2: \t\tTEXCOORD2;" : "half2 \ttc1: \t\tTEXCOORD1;";
            const char* lookup = environment
                ? "tex2D\t\t(s_lmap,I.tc2)" : "tex2D\t(s_lmap,I.tc1)";
            const char* input_at = strstr(data, declaration);
            const char* lookup_at = strstr(data, lookup);
            R_ASSERT3(!strcmp(c_entry, "main_ps_1_1") && input_at && lookup_at &&
                input_at < lookup_at && !strstr(input_at + strlen(declaration), declaration) &&
                !strstr(lookup_at + strlen(lookup), lookup),
                "Unrecognized R1 model projector shader", cname);

            // PC projects the four-component coordinate via D3DTTFF_PROJECTED
            // on this ps_1_1 sampler. Convert only the projector fetch to the
            // equivalent programmable lookup before wrapping the material in fog.
            xr_string material(data, size);
            material.replace(lookup_at - data, strlen(lookup), environment
                ? "tex2Dproj(s_lmap,I.tc2)" : "tex2Dproj(s_lmap,I.tc1)");
            material.replace(input_at - data, 5, "float4");
            xr_free(data);
            size = u32(material.size());
            data = xr_alloc<char>(size + 1);
            CopyMemory(data, material.c_str(), size + 1);
            c_target = "ps_3_0";
        }


        // R1's spot VS outputs xyww and D3D9 projected sampler 1 divides after
        // interpolation. The native Xbox pixel shader must do the same divide.
        if (!stricmp(name, "add_spot")) {
            const char* lookup = "tex2D\t\t(s_lmap,I.tc1)";
            const char* at = strstr(data, lookup);
            R_ASSERT3(!strcmp(c_entry, "main_ps_1_1") && at &&
                !strstr(at + strlen(lookup), lookup), "Unexpected R1 spot projector source", name);
            xr_string material(data);
            material.replace(at - data, strlen(lookup), "tex2Dproj(s_lmap,I.tc1)");
            xr_free(data);
            size = u32(material.size());
            data = xr_alloc<char>(size + 1);
            CopyMemory(data, material.c_str(), size + 1);
            c_target = "ps_3_0";
        }

        if (shader_fog) {
            // PC R1 emits the linear visibility factor as VS FOG and relies
            // on fixed-function post-pixel fog. Xenos has no such render
            // states: preserve the original material result, interpolate its
            // FOG output and apply exactly lerp(fog_color,rgb,saturate(fog)).
            // Original portal.s uses simple_color.ps: its input is COLOR0,
            // while portal.vs separately supplies the original FOG factor.
            const bool color_input=!stricmp(name,"simple_color") && strstr(data,"half4 C:COLOR0");
            R_ASSERT3((strstr(data,"v2p") || color_input) && strncmp(c_entry,"main_ps_",8)==0,
                "Native fog requires an audited R1 v2p or simple_color COLOR0 input",cname);
            string1024 wrapper;
            sprintf_s(wrapper,sizeof(wrapper),
                "\nfloat4 xr_spatial_fog_edge;\n"
                "float4 xr_native_fog_ps(%s,float visibility:FOG,float2 pixel:VPOS):COLOR0"
                "{float coverage=saturate(xr_spatial_fog_edge.y);"
                "if(xr_spatial_fog_edge.x>0) coverage*=saturate(visibility*xr_spatial_fog_edge.x);"
                "if(coverage<1)"
                "{float noise=frac(dot(floor(pixel),float2(0.754877666,0.569840296)));clip(coverage-noise-0.0001);}"
                "float4 color=%s(original);color.rgb=lerp(fog_color.rgb,color.rgb,saturate(visibility));return color;}\n",
                color_input?"half4 original:COLOR0":"v2p original",c_entry);
            const unsigned extra=xr_strlen(wrapper);
            char* adapted=xr_alloc<char>(size+extra+1);
            CopyMemory(adapted,data,size);CopyMemory(adapted+size,wrapper,extra+1);
            xr_free(data);data=adapted;size+=extra;
            c_target="ps_3_0";c_entry="xr_native_fog_ps";
        }

		// Compile
		LPD3DXBUFFER				pShaderBuf	= NULL;
		LPD3DXBUFFER				pErrorBuf	= NULL;
#ifdef _XBOX
		LPD3DXCONSTANTTABLE		pConstants	= NULL;
#else
		LPD3DXSHADER_CONSTANTTABLE	pConstants	= NULL;
#endif
		HRESULT						_hr			= S_OK;
		_hr = xr_r1_compile_resource_xbox	(name,data,size, NULL, &Includer, c_entry, c_target, D3DXSHADER_DEBUG | D3DXSHADER_PACKMATRIX_ROWMAJOR /*| D3DXSHADER_PREFER_FLOW_CONTROL*/, &pShaderBuf, &pErrorBuf,
#ifdef _XBOX
			&pConstants);
#else
			NULL);
#endif
		//_hr = D3DXCompileShader		(text,text_size, NULL, &Includer, c_entry, c_target, D3DXSHADER_DEBUG | D3DXSHADER_PACKMATRIX_ROWMAJOR, &pShaderBuf, &pErrorBuf, NULL);
		xr_free						(data);

		if (SUCCEEDED(_hr))
		{
			if (pShaderBuf)
			{
#ifdef _XBOX
				_hr = xr_r1_create_ps_xbox(HW.pDevice, pShaderBuf, pConstants, &_ps->ps, &_ps->constants);
#else
				_hr = HW.pDevice->CreatePixelShader	((DWORD*)pShaderBuf->GetBufferPointer(), &_ps->ps);
				if (SUCCEEDED(_hr))	{
					LPCVOID			data		= NULL;
					_hr	= D3DXFindShaderComment	((DWORD*)pShaderBuf->GetBufferPointer(),MAKEFOURCC('C','T','A','B'),&data,NULL);
					if (SUCCEEDED(_hr) && data)
					{
						pConstants				= LPD3DXSHADER_CONSTANTTABLE(data);
						_ps->constants.parse	(pConstants,0x1);
					} else	_hr = E_FAIL;
				}
#endif
			}
			else	_hr = E_FAIL;
		}else
		{
			Msg("error is %s", (LPCSTR)pErrorBuf->GetBufferPointer());
		}
		_RELEASE		(pShaderBuf);
		_RELEASE		(pErrorBuf);
#ifdef _XBOX
		_RELEASE	(pConstants);
#else
		pConstants		= NULL;
#endif

		if (FAILED(_hr))
			Msg			("Can't compile shader %s",name);

		CHECK_OR_EXIT		(
			!FAILED(_hr),
			make_string("Your video card doesn't meet game requirements\n\nPixel Shaders v1.1 or higher required")
		);
		return			_ps;
	}
}
void	CResourceManager::_DeletePS			(const SPS* ps)
{
	if (0==(ps->dwFlags&xr_resource_flagged::RF_REGISTERED))	return;
	LPSTR N				= LPSTR		(*ps->cName);
	map_PS::iterator I	= m_ps.find	(N);
	if (I!=m_ps.end())	{
		m_ps.erase(I);
		return;
	}
	Msg	("! ERROR: Failed to find compiled pixel-shader '%s'",*ps->cName);
}

#endif // _XBOX
