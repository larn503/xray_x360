////////////////////////////////////////////////////////////////////////////
//	Module 		: alife_spawn_registry_header.cpp
//	Created 	: 15.01.2003
//  Modified 	: 12.05.2004
//	Author		: Dmitriy Iassenev
//	Description : ALife spawn registry header
////////////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#ifdef _XBOX
#include "../../xrCore/xr_le_reader.h"
#endif
#include "alife_spawn_registry_header.h"
#include "alife_space.h"
#include "../xrlevel.h"

CALifeSpawnHeader::~CALifeSpawnHeader	()
{
}

void CALifeSpawnHeader::load			(IReader	&file_stream)
{
#ifdef _XBOX
    R_ASSERT2(file_stream.elapsed()==44,"Invalid all.spawn header extent");
    u8 bytes[44];
    file_stream.r(bytes,sizeof(bytes));
    m_version=xr_read_le32(bytes);
    R_ASSERT2(XRAI_CURRENT_VERSION==m_version,"'game.spawn' version mismatch!");
    CopyMemory(&m_guid,bytes+4,16);
    CopyMemory(&m_graph_guid,bytes+20,16);
    m_count=xr_read_le32(bytes+36);
    m_level_count=xr_read_le32(bytes+40);
    Msg("SPAWN_IMPORT header version=%u objects=%u levels=%u",m_version,m_count,m_level_count);
#else
	m_version				= file_stream.r_u32();
	R_ASSERT2				(XRAI_CURRENT_VERSION == m_version,"'game.spawn' version mismatch!");
	file_stream.r			(&m_guid,sizeof(m_guid));
	file_stream.r			(&m_graph_guid,sizeof(m_graph_guid));
	m_count					= file_stream.r_u32();
	m_level_count			= file_stream.r_u32();
#endif
}
