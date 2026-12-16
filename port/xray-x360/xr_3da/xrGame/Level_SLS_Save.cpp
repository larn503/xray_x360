#include "stdafx.h"
#include "HUDmanager.h"
#include "../xrLevel.h"
#include "Level.h"
#include "xrserver.h"

#ifdef _XBOX
#include "sls_container_io.h"
namespace {
bool save_native_sls(xrServer& server,LPCSTR description,LPCSTR name,LPCSTR& reason)
{
    if(!name || !*name || !description)return xr_sls::fail(reason,"save_name_or_description");
    u32 length=0;while(length<512 && description[length])++length;
    if(length==512)return xr_sls::fail(reason,"save_description_extent");
    CMemoryWriter stream;xr_sls::chunk_mark mark;
    if(!xr_sls::open(stream,fsSLS_Description,mark,reason))return false;
    stream.w(description,length+1);
    if(!xr_sls::close(stream,mark,reason) || !xr_sls::open(stream,fsSLS_ServerState,mark,reason))return false;
    server.SLS_Save(stream);
    if(!xr_sls::close(stream,mark,reason))return false;
    u32 entities=0;
    if(!xr_sls::file(stream.pointer(),stream.size(),entities,reason))return false;

    // Validate the whole in-memory file before opening the destination. The
    // original FS owns the real writer and metadata refresh on close.
    IWriter* writer=FS.w_open(name);
    if(!writer)return xr_sls::fail(reason,"save_writer_open");
    bool ok=writer->valid() && writer->tell()==0;
    if(ok){writer->w(stream.pointer(),stream.size());ok=writer->valid() && writer->tell()==stream.size();}
    FS.w_close(writer);
    if(!ok)return xr_sls::fail(reason,"save_writer_progress");
    IReader* reader=FS.r_open(name);
    if(!reader)return xr_sls::fail(reason,"save_readback_open");
    ok=reader->length()==stream.size() && !memcmp(reader->pointer(),stream.pointer(),stream.size());
    FS.r_close(reader);
    if(!ok)return xr_sls::fail(reason,"save_readback_bytes");
    reason=NULL;return true;
}
}
#endif

void	CLevel::net_Save				(LPCSTR name)		// Game Save
{
	if (0==Server)		{
		Msg("KERNEL::Can't save game on pure client");
		return;
	}

#ifdef _XBOX
	LPCSTR reason="save_file";
	if(!save_native_sls(*Server,net_SessionName(),name,reason))
		Debug.fatal(DEBUG_INFO,"SLS_FILE_SAVE_FAILED reason=%s",reason?reason:"save_file");
#else

	// 1. Create stream
	CMemoryWriter			fs;

	// 2. Description
	fs.open_chunk		(fsSLS_Description);
	fs.w_stringZ		(net_SessionName());
	fs.close_chunk		();

	// 3. Server state
	fs.open_chunk		(fsSLS_ServerState);
	Server->SLS_Save	(fs);
	fs.close_chunk		();

	// Save it to file
	fs.save_to			(name);
#endif
}
