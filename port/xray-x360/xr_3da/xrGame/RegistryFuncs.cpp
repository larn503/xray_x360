#include "StdAfx.h"
#include "RegistryFuncs.h"

#ifdef _XBOX
#include "registry_preferences_xbox.h"
namespace {
// SDK-owned synchronization must outlive Core without using its allocator.
struct preferences_mutex {
    CRITICAL_SECTION value;
    preferences_mutex(){InitializeCriticalSection(&value);}
    ~preferences_mutex(){DeleteCriticalSection(&value);}
} preferences_lock;
struct preferences_guard {
    preferences_guard(){EnterCriticalSection(&preferences_lock.value);}
    ~preferences_guard(){LeaveCriticalSection(&preferences_lock.value);}
};
xr_registry_preferences::status preferences_root(char (&root)[260]) {
    using namespace xr_registry_preferences;
    if(!xr_FS||!FS.m_Flags.is(CLocatorAPI::flReady))return not_ready;
    if(!FS.path_exist("$app_data_root$"))return path_error;
    string_path expanded;FS.update_path(expanded,"$app_data_root$","");
    if(strlen(expanded)>=sizeof(root))return path_error;strcpy(root,expanded);
    const char* drive="game:";if(strlen(root)<6)return path_error;
    for(u32 i=0;i<5;++i){char c=root[i];if(c>='A'&&c<='Z')c=char(c+32);if(c!=drive[i])return path_error;}
    if(root[5]!='\\'&&root[5]!='/')return path_error;
    const char* part=root+6;
    for(const char* cursor=part;;++cursor){if(*cursor==':')return path_error;if(!*cursor||*cursor=='\\'||*cursor=='/'){
        const size_t size=cursor-part;if((size==1&&part[0]=='.')||(size==2&&part[0]=='.'&&part[1]=='.'))return path_error;
        if(!*cursor)break;part=cursor+1;
    }}
    return ok;
}
void preferences_report(const char* action,xr_registry_preferences::status code,bool recovered,const char* key) {
    if(code==xr_registry_preferences::ok&&!recovered)return;
    if(xr_FS&&FS.m_Flags.is(CLocatorAPI::flReady))
        Msg("! Native preferences: %s status=%s recovered=%u key=%s",action,xr_registry_preferences::status_name(code),recovered?1:0,key);
    else OutputDebugStringA("! Native preferences: filesystem not ready\n");
}
}
void ReadRegistry_StrValue(LPCSTR name,char* output) {
    using namespace xr_registry_preferences;preferences_guard guard;char root[260],key[64]={0};bool recovered=false;
    status code=normalize(name,key);if(code==ok)code=preferences_root(root);
    if(code==ok)code=get_string(root,key,output,recovered);
    preferences_report("read_string",code,recovered,key[0]?key:"<invalid>");
}
void WriteRegistry_StrValue(LPCSTR name,const char* input) {
    using namespace xr_registry_preferences;preferences_guard guard;record value;char root[260];bool recovered=false;
    status code=make_string(name,input,value);if(code==ok)code=preferences_root(root);
    if(code==ok)code=save(root,value,recovered);
    preferences_report("write_string",code,recovered,value.name[0]?value.name:"<invalid>");
}
void ReadRegistry_DWValue(LPCSTR name,DWORD& output) {
    using namespace xr_registry_preferences;preferences_guard guard;char root[260],key[64]={0};u32 value=0;bool recovered=false;
    status code=normalize(name,key);if(code==ok)code=preferences_root(root);
    if(code==ok)code=get_dword(root,key,value,recovered);if(code==ok)output=DWORD(value);
    preferences_report("read_dword",code,recovered,key[0]?key:"<invalid>");
}
void WriteRegistry_DWValue(LPCSTR name,const DWORD& input) {
    using namespace xr_registry_preferences;preferences_guard guard;record value;char root[260];bool recovered=false;
    status code=make_dword(name,u32(input),value);if(code==ok)code=preferences_root(root);
    if(code==ok)code=save(root,value,recovered);
    preferences_report("write_dword",code,recovered,value.name[0]?value.name:"<invalid>");
}
#else
#define REGISTRY_BASE	HKEY_LOCAL_MACHINE

//#define DEMO_BUILD

#ifdef DEMO_BUILD
	#define REGISTRY_PATH	"Software\\GSC Game World\\STALKER-SoC\\"
#else
	#define REGISTRY_PATH	"Software\\GSC Game World\\STALKER-SHOC\\"
#endif


bool	ReadRegistryValue(LPCSTR rKeyName, DWORD rKeyType, void* value )
{	
	HKEY hKey = 0;	
	long res = RegOpenKeyEx(REGISTRY_BASE, 
		REGISTRY_PATH, 0, KEY_READ, &hKey);

	if (res != ERROR_SUCCESS)
	{
		Msg ("! Unable to find %s in registry", REGISTRY_PATH);
		return false;
	}

	if (!hKey) 
	{
		Msg ("! Unable to find %s entry in registry", REGISTRY_PATH); 
		return false;
	}

	string64	rBuf;
	DWORD KeyValueSize = 0;
	switch (rKeyType)
	{
	case REG_DWORD:
		{
			KeyValueSize = 4;
		}break;
	case REG_SZ:
		{
			KeyValueSize = 64;
		}break;
	default:
		{
			Msg ("! Unknown registry data type.");
			return false;
		}break;
	};	
		
	res = RegQueryValueEx(hKey, rKeyName, NULL, &rKeyType, (LPBYTE)rBuf, &KeyValueSize);
	if (hKey != 0) RegCloseKey(hKey);

	if (res != ERROR_SUCCESS)
	{
		Msg ("! Unable to find %s entry in registry", rKeyName); 
		return false;
	}
	
	memcpy(value, rBuf, KeyValueSize);
	return true;
};

bool	WriteRegistryValue	(LPCSTR rKeyName, DWORD rKeyType, const void* value)
{
	HKEY hKey;

	long res = RegOpenKeyEx(REGISTRY_BASE, 
		REGISTRY_PATH, 0, KEY_WRITE, &hKey);

	if (res != ERROR_SUCCESS)
	{
		Msg ("! Unable to find %s in registry", REGISTRY_PATH);
		return false;
	}

	if (!hKey) 
	{
		Msg ("! Unable to find %s entry in registry", REGISTRY_PATH); 
		return false;
	}

	DWORD KeyValueSize = 0;
	switch (rKeyType)
	{
	case REG_DWORD:
		{
			KeyValueSize = 4;
		}break;
	case REG_SZ:
		{
			KeyValueSize = 64;
		}break;
	default:
		{
			Msg ("! Unknown registry data type.");
			return false;
		}break;
	};	
	
	res = RegSetValueEx(hKey, rKeyName, NULL, rKeyType, (LPBYTE)value, KeyValueSize);

	if (hKey) RegCloseKey(hKey);
	return true;
};

void	ReadRegistry_StrValue	(LPCSTR rKeyName, char* value )
{
	ReadRegistryValue(rKeyName, REG_SZ, value);
}

void	WriteRegistry_StrValue	(LPCSTR rKeyName, const char* value )
{
	WriteRegistryValue(rKeyName, REG_SZ, value);
}

void	ReadRegistry_DWValue	(LPCSTR rKeyName, DWORD& value )
{
	ReadRegistryValue(rKeyName, REG_DWORD, &value);
}
void	WriteRegistry_DWValue	(LPCSTR rKeyName, const DWORD& value )
{
	WriteRegistryValue(rKeyName, REG_DWORD, &value);
}
#endif
