struct CUpdatePredicate {
		u32								m_count;
		mutable u32						m_current;

		IC			CUpdatePredicate	(const u32 &count)
		{
			m_count						= count;
			m_current					= 0;
		}

		IC	bool	operator()			(_iterator &i, u64 cycle_count, bool) const
		{
			if ((*i).second->m_schedule_counter	== cycle_count)
				return					(false);

			if (m_current >= m_count)
				return					(false);

			++m_current;
			(*i).second->m_schedule_counter	= cycle_count;

			return						(true);
		}

		IC	void	operator()			(_iterator &i, u64 cycle_count) const
		{
			START_PROFILE("ALife/scheduled/update")
			update_object(i);
			STOP_PROFILE
		}
};
