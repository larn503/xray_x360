#include "stdafx.h"
#include "profiler.h"
#include "../gamefont.h"

#ifdef _XBOX
// Genuine original screen display, separated from the timing collector so
// native services do not require a font merely to collect profile portions.
extern LPCSTR indent;
extern char white_character;

struct CProfilePortionPredicate {
	IC		bool operator()			(const CProfileResultPortion &_1, const CProfileResultPortion &_2) const
	{
		return					(xr_strcmp(_1.m_timer_id,_2.m_timer_id) < 0);
	}
};

IC	u32 compute_string_length		(LPCSTR str)
{
	LPCSTR						i, j = str;
	u32							count = 0;
	while ((i = strchr(j,'/')) != 0) {
		j = i					= i + 1;
		++count;
	}
	return						(count*xr_strlen(indent) + xr_strlen(j));
}

IC	void CProfiler::convert_string	(LPCSTR str, shared_str &out, u32 max_string_size)
{
	string256					m_temp;
	LPCSTR						i, j = str;
	u32							count = 0;
	while ((i = strchr(j,'/')) != 0) {
		j = i					= i + 1;
		++count;
	}
	strcpy						(m_temp,"");
	for (u32 k = 0; k<count; ++k)
		strcat					(m_temp,indent);
	strcat						(m_temp,j);
	count						= xr_strlen(m_temp);
	for ( ; count < max_string_size; ++count)
		m_temp[count]			= white_character;
	m_temp[max_string_size]		= 0;
	out							= m_temp;
}

void CProfiler::show_stats			(CGameFont *game_font, bool show)
{
	if (!show) {
#ifdef PROFILE_CRITICAL_SECTIONS
		set_add_profile_portion	(0);
#endif // PROFILE_CRITICAL_SECTIONS
		clear					();
		return;
	}

#ifdef PROFILE_CRITICAL_SECTIONS
	set_add_profile_portion		(&::add_profile_portion);
#endif // PROFILE_CRITICAL_SECTIONS

	++m_call_count;
		
#ifdef PROFILE_CRITICAL_SECTIONS
	while (InterlockedExchange(&critical_section_counter,1))
		Sleep					(0);
#endif // PROFILE_CRITICAL_SECTIONS

	m_section.Enter				();

	if (!m_portions.empty()) {
		std::sort				(m_portions.begin(),m_portions.end(),CProfilePortionPredicate());
		u64						timer_time = 0;
		u32						call_count = 0;

		PORTIONS::const_iterator	I = m_portions.begin(), J = I;
		PORTIONS::const_iterator	E = m_portions.end();
		for ( ; I != E; ++I) {
			if (xr_strcmp((*I).m_timer_id,(*J).m_timer_id)) {
				setup_timer		((*J).m_timer_id,timer_time,call_count);
				timer_time		= 0;
				call_count		= 0;
				J				= I;
			}

			++call_count;
			timer_time			+= (*I).m_time;
		}
		setup_timer				((*J).m_timer_id,timer_time,call_count);

		m_portions.clear		();

		m_section.Leave			();

		if (!m_actual) {
			u32					max_string_size = 0;
			TIMERS::iterator	I = m_timers.begin();
			TIMERS::iterator	E = m_timers.end();
			for ( ; I != E; ++I)
				max_string_size	= _max(max_string_size,compute_string_length(*(*I).first));

			I					= m_timers.begin();
			for ( ; I != E; ++I)
				convert_string	(*(*I).first,(*I).second.m_name,max_string_size);

			m_actual			= true;
		}
	}
	else
		m_section.Leave			();

#ifdef PROFILE_CRITICAL_SECTIONS
	InterlockedExchange			(&critical_section_counter,0);
#endif // PROFILE_CRITICAL_SECTIONS

	TIMERS::iterator			I = m_timers.begin();
	TIMERS::iterator			E = m_timers.end();
	for ( ; I != E; ++I) {
		if ((*I).second.m_update_time != Device.dwTimeGlobal)
			(*I).second.m_time	*= .99f;

		float					average = (*I).second.m_count ? (*I).second.m_total_time/float((*I).second.m_count) : 0.f;
		if (average >= (*I).second.m_time)
			game_font->SetColor	(color_xrgb(127,127,127));
		else
			game_font->SetColor	(color_xrgb(255,255,255));

		game_font->OutNext		(
//			"%s.. %8.3f %8.3f %8.3f %8.3f %8.3f %8d %12.3f",
			"%s%c%c %8.3f %8.3f %8.3f %6.1f %8d %12.3f",
			*(*I).second.m_name,
			white_character,
			white_character,
			(*I).second.m_time,
			average,
			(*I).second.m_max_time,
			float((*I).second.m_call_count)/m_call_count,//float((*I).second.m_count),
//			(*I).second.m_min_time,
			(*I).second.m_call_count,
			(*I).second.m_total_time
		);
	}

	game_font->SetColor			(color_xrgb(255,255,255));
}

#endif
