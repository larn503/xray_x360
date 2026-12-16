#include "stdafx.h"
#pragma hdrstop

#include "SoundRender_Core.h"
#include "SoundRender_Source.h"
#ifdef _XBOX
#include "../xbox360/runtime/audio/sound_lookup_trace.h"
#include "../xbox360/runtime/audio/sound_lookup_trace.inc"
#endif

CSoundRender_Source*	CSoundRender_Core::i_create_source		(LPCSTR name)
{
	// Search
	string256			id;
	strlwr				(strcpy(id,name));
	if (strext(id))		*strext(id) = 0;
#ifdef _XBOX
#include "../xbox360/runtime/session/source_lookup.inc"
#else
	for (u32 it=0; it<s_sources.size(); it++)		{
		if (0==xr_strcmp(*s_sources[it]->fname,id))	return s_sources[it];
	}
#endif

	// Load a _new one
	CSoundRender_Source* S	= xr_new<CSoundRender_Source>	();
#ifdef _XBOX
	S->cinematic_refs = 0;
#endif
	S->load					(id);
	s_sources.push_back		(S);
#ifdef _XBOX
    if (xr_sound_lookup_mode && sound_lookup::index.complete) sound_lookup::index.add(S);
#endif
	return S;
}

#ifdef _XBOX
CSoundRender_Source* CSoundRender_Core::i_create_cinematic_source(LPCSTR name)
{
    CSoundRender_Source* source = xr_new<CSoundRender_Source>();
    source->cinematic_refs = 1;
    source->load(name);
    if (strstr(Core.Params, "-xbox_movie_memory_audit"))
        Msg("XBOX_MOVIE_AUDIO_OPEN name=%s frames=%u", *source->fname, source->dwBytesTotal/2);
    return source;
}
#endif

void CSoundRender_Core::i_destroy_source(CSoundRender_Source* source)
{
#ifdef _XBOX
    // Gameplay sources are shared by name. Cinematics own an independent source
    // so the last sound handle can release it without trimming the gameplay cache.
    if (source && source->cinematic_refs && --source->cinematic_refs==0) {
        const shared_str name=source->fname;
        xr_delete(source);
        if (strstr(Core.Params, "-xbox_movie_memory_audit"))
            Msg("XBOX_MOVIE_AUDIO_CLOSE name=%s", *name);
    }
#endif
}
