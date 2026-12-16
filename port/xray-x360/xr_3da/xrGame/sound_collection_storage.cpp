////////////////////////////////////////////////////////////////////////////
//	Module 		: sound_collection_storage.cpp
//	Created 	: 13.10.2005
//  Modified 	: 13.10.2005
//	Author		: Dmitriy Iassenev
//	Description : sound collection storage
////////////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#include "sound_collection_storage.h"
#include "object_broker.h"
#ifdef _XBOX
#include "../../xbox360/runtime/audio/voice_variant_trace.h"
#endif

CSoundCollectionStorage	*g_sound_collection_storage = 0;

class collection_predicate {
private:
	typedef CSoundCollectionStorage::CSoundCollectionParams		CSoundCollectionParams;
	typedef CSoundCollectionStorage::SOUND_COLLECTION_PAIR		SOUND_COLLECTION_PAIR;

private:
	const CSoundCollectionParams *m_params;

public:
	IC			collection_predicate	(const CSoundCollectionParams &params)
	{
		m_params	= &params;
	}

	IC	bool	operator()				(const SOUND_COLLECTION_PAIR &pair) const
	{
		return		(*m_params == pair.first);
	}
};

CSoundCollectionStorage::~CSoundCollectionStorage	()
{
	delete_data				(m_objects);
}

const CSoundCollectionStorage::SOUND_COLLECTION_PAIR&
CSoundCollectionStorage::object						(const CSoundCollectionParams &params)
{
#ifdef _XBOX
    const u64 start=xr_asset_spawn_detail_begin();
#endif
	OBJECTS::const_iterator	I = std::find_if(m_objects.begin(),m_objects.end(),collection_predicate(params));
#ifdef _XBOX
    if (start) xr_voice_collection_search(start,I!=m_objects.end());
#endif
	if (I != m_objects.end())
		return				(*I);

	m_objects.push_back		(std::make_pair(params,xr_new<CSoundCollection>(params)));
	return					(m_objects.back());
}
