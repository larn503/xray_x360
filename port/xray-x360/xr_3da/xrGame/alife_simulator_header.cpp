////////////////////////////////////////////////////////////////////////////
//	Module 		: alife_simulator_header.cpp
//	Created 	: 05.01.2003
//  Modified 	: 12.05.2004
//	Author		: Dmitriy Iassenev
//	Description : ALife Simulator header
////////////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#ifdef _XBOX
#include "../../xbox360/runtime/simulation/alife_save_chunk_xbox.h"
#endif
#include "alife_simulator_header.h"

CALifeSimulatorHeader::~CALifeSimulatorHeader	()
{
}

void CALifeSimulatorHeader::save				(IWriter	&memory_stream)
{
#ifdef _XBOX
	const u32 headerPayload = XrALifeSaveChunk::begin(memory_stream, ALIFE_CHUNK_DATA);
#else
	memory_stream.open_chunk	(ALIFE_CHUNK_DATA);
#endif
	memory_stream.w_u32			(ALIFE_VERSION);
#ifdef _XBOX
	XrALifeSaveChunk::finish(memory_stream, headerPayload);
#else
	memory_stream.close_chunk	();
#endif
}

void CALifeSimulatorHeader::load				(IReader	&file_stream)
{
	R_ASSERT2					(file_stream.find_chunk(ALIFE_CHUNK_DATA),"Can't find chunk ALIFE_CHUNK_DATA");
	m_version					= file_stream.r_u32();

	R_ASSERT2					(m_version>=0x0002,"ALife version mismatch! (Delete saved game and try again)");
};

bool CALifeSimulatorHeader::valid				(IReader	&file_stream) const
{
	if (!file_stream.find_chunk(ALIFE_CHUNK_DATA))
		return					(false);

	u32							version;
	file_stream.r				(&version,	sizeof(version));
	return						(version>=2);
}
