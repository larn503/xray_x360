        alife_brain_trace::Phases brain_phases;

        void add_brain_phases()
        {
            alife_brain_trace::Phases sample;
            xr_alife_phase_trace_take(&sample);
            for (unsigned kind=0; kind<alife_brain_trace::Count; ++kind)
                for (unsigned phase=0; phase<alife_brain_trace::PhaseCount; ++phase) {
                    const alife_brain_trace::PhaseCost& src=sample.cost[kind][phase];
                    alife_brain_trace::PhaseCost& dst=brain_phases.cost[kind][phase];
                    dst.calls+=src.calls;
                    dst.failures+=src.failures;
                    dst.ticks+=src.ticks;
                    if (src.peak>dst.peak) {
                        dst.peak=src.peak;
                        dst.peak_object=src.peak_object;
                    }
                }
        }

        void write_brain_phases(const char* window) const
        {
            static const char* const types[]={"human","monster"};
            static const char* const labels[]={"select","task","movement","path"};
            C_ASSERT(sizeof(labels)/sizeof(labels[0])==alife_brain_trace::PhaseCount);
            for (unsigned kind=0; kind<alife_brain_trace::Count; ++kind)
                for (unsigned phase=0; phase<alife_brain_trace::PhaseCount; ++phase) {
                    const alife_brain_trace::PhaseCost& cost=brain_phases.cost[kind][phase];
                    record("XCEL_VILLAGE_BRAIN_PHASE window=%s type=%s stage=%s calls=%u failures=%u ticks=%I64u peak_ticks=%I64u peak_object=%u\n",
                        window,types[kind],labels[phase],cost.calls,cost.failures,cost.ticks,cost.peak,cost.peak_object);
                }
        }
