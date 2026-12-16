////////////////////////////////////////////////////////////////////////////
//	Module 		: object_factory.cpp
//	Created 	: 27.05.2004
//  Modified 	: 27.05.2004
//	Author		: Dmitriy Iassenev
//	Description : Object factory
////////////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#include "object_factory.h"
#include "object_broker.h"

CObjectFactory *g_object_factory = 0;

CObjectFactory::CObjectFactory	()
{
	m_actual					= false;
	register_classes			();
}

CObjectFactory::~CObjectFactory	()
{
	delete_data					(m_clsids);
}

#if defined(_XBOX) && !defined(NO_XR_GAME)
bool CObjectFactory::registered_class(const CLASS_ID& clsid) const
{
    actualize();
    const OBJECT_ITEM_STORAGE& classes = clsids();
    const_iterator found = std::lower_bound(classes.begin(), classes.end(), clsid, CObjectItemPredicate());
    return found != classes.end() && (*found)->clsid() == clsid;
}

#endif
void CObjectFactory::init		()
{
	register_script_classes		();
}
