#include "stdafx.h"
#include "xrserver.h"
#include "xrmessages.h"
#include "xrserver_objects.h"

#ifdef _XBOX
#include "sls_container_io.h"
namespace {
bool build_native_sls_state(const xrS_entities& entities,CMemoryWriter& state,LPCSTR& reason)
{
    NET_Packet spawn,update;u32 ordinal=0;
    for(xrS_entities::const_iterator it=entities.begin();it!=entities.end();++it){
        CSE_Abstract* entity=it->second;
        if(!entity || entity->ID!=it->first || it->first==0xffff){reason="save_entity_identity";return false;}
        entity->Spawn_Write(spawn,TRUE);
        update.w_begin(M_UPDATE);update.w_u16(entity->ID);u32 position;update.w_chunk_open8(position);
        entity->UPDATE_Write(update);
        if(update.B.count<=position || update.B.count-position-1>255){reason="save_update_byte_extent";return false;}
        update.w_chunk_close8(position);
        if(!xr_sls::write_record(state,ordinal,spawn.B.data,spawn.B.count,update.B.data,update.B.count,reason))return false;
        ++ordinal;
    }
    u32 count=0;
    return xr_sls::state(state.pointer(),state.size(),count,reason) && count==ordinal;
}
}
#endif

void xrServer::SLS_Save	(IWriter& fs)
{
#ifdef _XBOX
    LPCSTR reason="save_state";bool ok=false;
    {
        CMemoryWriter state;
        ok=build_native_sls_state(entities,state,reason);
        if(ok){
            const u32 start=fs.tell();
            if(start>xr_sls::max_bytes-state.size()){ok=false;reason="save_destination_budget";}
            else{
                if(state.size())fs.w(state.pointer(),state.size());
                ok=fs.tell()==start+state.size();if(!ok)reason="save_destination_progress";
            }
        }
    }
    // Owned temporary state is destroyed before the native fatal backend.
    if(!ok)Debug.fatal(DEBUG_INFO,"SLS_SAVE_FAILED reason=%s",reason?reason:"save_count");
#else

	// Generate spawn+update
	NET_Packet		P;
	u32				position;
	xrS_entities::iterator	I=entities.begin(),E=entities.end();
	for (u32 C=0; I!=E; ++I,++C)
	{
		CSE_Abstract*	E	= I->second;

		fs.open_chunk		(C);

		// Spawn
		E->Spawn_Write		(P,TRUE);
		fs.w_u16			(u16(P.B.count));
		fs.w				(P.B.data,P.B.count);

		// Update
		P.w_begin			(M_UPDATE);
		P.w_u16				(E->ID);
		P.w_chunk_open8		(position);
		E->UPDATE_Write		(P);
		P.w_chunk_close8	(position);

		fs.w_u16			(u16(P.B.count));
		fs.w				(P.B.data,P.B.count);

		fs.close_chunk		();
	}
#endif
}
