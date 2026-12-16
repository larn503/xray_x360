#include "stdafx.h"
#include "xrserver.h"
#include "xrmessages.h"

#ifdef _XBOX
#include "sls_container_io.h"
#include "xrserver_objects.h"
#endif

void xrServer::SLS_Load	(IReader& fs)
{
#ifdef _XBOX
    LPCSTR reason="load_state";u32 expected=0;
    if(!game || !entities.empty()){Debug.fatal(DEBUG_INFO,"SLS_LOAD_FAILED reason=server_not_fresh");return;}
    if(fs.length()>xr_sls::max_bytes){Debug.fatal(DEBUG_INFO,"SLS_LOAD_FAILED reason=state_extent");return;}
    fs.seek(0);const u8* bytes=fs.length()?static_cast<const u8*>(fs.pointer()):NULL;
    if(!xr_sls::state(bytes,fs.length(),expected,reason)){
        Debug.fatal(DEBUG_INFO,"SLS_LOAD_FAILED reason=%s",reason?reason:"state_preflight");return;
    }
    NET_Packet packet;ClientID client;client.set(0);u32 ordinal=0,id=0;
    IReader* part=fs.open_chunk_iterator(id);
    bool ok=true;
    while(part){
        if(id!=ordinal){ok=false;reason="load_chunk_order";break;}
        u32 count=0;
        if(!xr_sls::read_packet(*part,packet.B.data,sizeof(packet.B.data),count,reason)){ok=false;break;}
        packet.B.count=count;xr_spawn::envelope envelope;
        if(!xr_spawn::validate118(packet.B.data,packet.B.count,envelope,reason)){ok=false;break;}
        u16 type;packet.r_begin(type);
        CSE_Abstract* created=Process_spawn(packet,client);
        if(!created || created->ID!=envelope.id || ID_to_entity(envelope.id)!=created){ok=false;reason="load_spawn_rejected_or_remapped";break;}
        if(!xr_sls::read_packet(*part,packet.B.data,sizeof(packet.B.data),count,reason)){ok=false;break;}
        packet.B.count=count;packet.r_begin(type);Process_update(packet,client);
        if(part->elapsed()!=0){ok=false;reason="load_record_tail";break;}
        ++ordinal;part=fs.open_chunk_iterator(id,part);
    }
    if(part){part->close();part=NULL;}
    if(ok && ordinal!=expected){ok=false;reason="load_record_count";}
    // Class-specific callback failure can leave partial entities. Normal game
    // teardown owns those objects; preflight alone is not rollback acceptance.
    if(!ok)Debug.fatal(DEBUG_INFO,"SLS_LOAD_FAILED reason=%s",reason?reason:"load_state");
#else

	// Generate spawn+update
	NET_Packet			P;
	u16					u_id = 0xffff;
	u32					C;
	for (IReader *F = fs.open_chunk_iterator(C); F; F = fs.open_chunk_iterator(C,F)) {
		// Spawn
		P.B.count		= F->r_u16();
		F->r			(P.B.data,P.B.count);
		P.r_begin		(u_id);
		R_ASSERT		(M_SPAWN == u_id);
		ClientID		clientID;
		clientID.set	(0);
		Process_spawn	(P,clientID);

		// Update
		P.B.count		= F->r_u16();
		F->r			(P.B.data,P.B.count);
		P.r_begin		(u_id);
		R_ASSERT		(M_UPDATE==u_id);
		
		clientID.set	(0);
		Process_update	(P,clientID);
	}
#endif
}
