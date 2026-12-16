        struct BrainProfile {
            struct Cost {
                u64 ticks;
                u32 calls, peak_frame;
                alife_brain_trace::Sample peak;
            } totals[alife_brain_trace::Count];

            void add(const alife_brain_trace::Frame& sample, u32 frame)
            {
                for (unsigned kind=0; kind<alife_brain_trace::Count; ++kind) {
                    const alife_brain_trace::Sample& brain = sample.rows[kind];
                    Cost& cost = totals[kind];
                    cost.ticks += brain.ticks;
                    cost.calls += brain.calls;
                    if (brain.longest > cost.peak.longest) {
                        cost.peak = brain;
                        cost.peak_frame = frame;
                    }
                }
            }

            void write(const char* phase, const Schedule& schedule) const
            {
                static const char* types[] = {"human","monster"};
                C_ASSERT(sizeof(types)/sizeof(types[0]) == alife_brain_trace::Count);
                for (unsigned kind=0; kind<alife_brain_trace::Count; ++kind) {
                    const Cost& cost = totals[kind];
                    const alife_brain_trace::Sample& worst = schedule.brains.rows[kind];
                    const bool matches = worst.longest && worst.object == schedule.objects.longest.id;
                    record("XCEL_VILLAGE_BRAIN phase=%s type=%s calls=%u ticks=%I64u peak_ticks=%I64u peak_frame=%u peak_object=%u peak_vertex=%u schedule_frame=%u schedule_ticks=%I64u schedule_object_match=%u schedule_matched_ticks=%I64u\n",
                        phase,types[kind],cost.calls,cost.ticks,cost.peak.longest,cost.peak_frame,cost.peak.object,
                        cost.peak.vertex,schedule.frame,worst.ticks,unsigned(matches),matches ? worst.longest : u64(0));
                }
            }
        } brain_profile;
