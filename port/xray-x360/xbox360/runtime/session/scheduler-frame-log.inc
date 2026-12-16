        static void scheduler_window(const char* kind)
        {
            const scheduler_frame::Window& frame = scheduler_frame::end();
            const scheduler_detail::Window& normal = scheduler_detail::endWindow();
            const scheduler_dwell::Window& dwell = scheduler_dwell::end();
            record("XCEL_ENGINE_SCHEDULER phase=%s rt_calls=%u rt_max=%I64u rt_frame=%u rt_vtable=%08x normal_calls=%u normal_ticks=%I64u visited=%u rejected=%u checks=%u stops=%u deferred=%u max_due_ms=%u max_late_ms=%u exceptions=%u slow_count=%u dropped=%u\n",
                kind,frame.realtime_calls,frame.realtime_max_ticks,frame.realtime_frame,frame.realtime_vtable,
                normal.calls[scheduler_detail::Update],normal.ticks[scheduler_detail::Update],normal.visited,
                normal.rejected,frame.deadline_checks,frame.budget_stops,frame.deferred_frames,
                frame.max_due_ms,frame.max_update_late_ms,normal.exceptions,dwell.count,dwell.dropped);
            // Emit the four highest class costs at the end of the window.
            u32 selected[4];
            u32 count = 0;
            for (u32 i=0; i<_countof(normal.classes); ++i) {
                if (!normal.classes[i].calls) continue;
                u32 place = 0;
                while (place<count && normal.classes[i].ticks <= normal.classes[selected[place]].ticks) ++place;
                if (place>=_countof(selected)) continue;
                if (count<_countof(selected)) ++count;
                for (u32 j=count-1; j>place; --j) selected[j] = selected[j-1];
                selected[place] = i;
            }
            for (u32 i=0; i<count; ++i) {
                const scheduler_detail::ObjectClass& row = normal.classes[selected[i]];
                record("XCEL_ENGINE_SCHEDULER_CLASS phase=%s vtable=%08x calls=%u ticks=%I64u max=%I64u\n",
                    kind,row.vtable,row.calls,row.ticks,row.longest);
            }
            for (u32 i=0; i<dwell.count; ++i) {
                const scheduler_dwell::Event& event = dwell.events[i];
                record("XCEL_ENGINE_SCHEDULER_SLOW phase=%s vtable=%08x id=%u frame=%u duration=%I64u delta_ms=%u\n",
                    kind,event.vtable,event.id,event.frame,event.ticks,event.updateDelta);
            }
        }
