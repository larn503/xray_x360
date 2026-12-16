////////////////////////////////////////////////////////////////////////////
//	Module 		: alife_time_manager.cpp
//	Created 	: 05.01.2003
//  Modified 	: 12.05.2004
//	Author		: Dmitriy Iassenev
//	Description : ALfie time manager class
////////////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#include "alife_time_manager.h"
#include "date_time.h"
#ifdef _XBOX // XR_ALIFE_TIME_CANONICAL
#include "alife_time_chunk.h"
typedef char xr_alife_time_width[(sizeof(ALife::_TIME_ID)==8)?1:-1];
typedef char xr_alife_time_chunk_id[(GAME_TIME_CHUNK_DATA==XrALifeTimeChunk::chunk_id)?1:-1];
#endif // XR_ALIFE_TIME_CANONICAL

CALifeTimeManager::CALifeTimeManager	(LPCSTR section)
{
	init						(section);
}

CALifeTimeManager::~CALifeTimeManager	()
{
}

void CALifeTimeManager::init			(LPCSTR section)
{
	u32							years,months,days,hours,minutes,seconds;
	sscanf						(pSettings->r_string(section,"start_time"),"%d:%d:%d",&hours,&minutes,&seconds);
	sscanf						(pSettings->r_string(section,"start_date"),"%d.%d.%d",&days,&months,&years);
	m_start_game_time			= generate_time(years,months,days,hours,minutes,seconds);
	m_time_factor				= pSettings->r_float(section,"time_factor");
	m_normal_time_factor		= pSettings->r_float(section,"normal_time_factor");
	m_game_time					= m_start_game_time;
	m_start_time				= Device.dwTimeGlobal;
}

void CALifeTimeManager::save			(IWriter	&memory_stream)
{
	m_game_time					= game_time();
	m_start_time				= Device.dwTimeGlobal;
#ifdef _XBOX // XR_ALIFE_TIME_CANONICAL
    XrALifeTimeChunk::Value value;
    value.time=m_game_time; value.factor=m_time_factor; value.normal=m_normal_time_factor;
    LPCSTR error=NULL;
    const bool valid=XrALifeTimeChunk::write(memory_stream,value,error);
    R_ASSERT3(valid,"Native ALife time write",error);
    if(!valid) return;
#else // XR_ALIFE_TIME_CANONICAL
	memory_stream.open_chunk	(GAME_TIME_CHUNK_DATA);
	memory_stream.w				(&m_game_time,		sizeof(m_game_time));
	memory_stream.w_float		(m_time_factor);
	memory_stream.w_float		(m_normal_time_factor);
	memory_stream.close_chunk	();
#endif // XR_ALIFE_TIME_CANONICAL
};

void CALifeTimeManager::load			(IReader	&file_stream)
{
#ifdef _XBOX // XR_ALIFE_TIME_CANONICAL
    XrALifeTimeChunk::Value value;
    LPCSTR error=NULL;
    const bool valid=XrALifeTimeChunk::read(file_stream,value,error);
    R_ASSERT3(valid,"Native ALife time read",error);
    if(!valid) return;
    m_game_time=value.time; m_time_factor=value.factor; m_normal_time_factor=value.normal;
#else // XR_ALIFE_TIME_CANONICAL
	R_ASSERT2					(file_stream.find_chunk(GAME_TIME_CHUNK_DATA),"Can't find chunk GAME_TIME_CHUNK_DATA!");
	file_stream.r				(&m_game_time,		sizeof(m_game_time));
	m_time_factor				= file_stream.r_float();
	m_normal_time_factor		= file_stream.r_float();
#endif // XR_ALIFE_TIME_CANONICAL
	m_start_time				= Device.dwTimeGlobal;
};
