#include "alife_schedule_trace.h"

namespace alife_schedule_trace {
namespace {
    Frame frame;
    typedef CSafeMapIterator<ALife::_OBJECT_ID, CSE_ALifeSchedulable, std::less<ALife::_OBJECT_ID>, false> Iterator;
    typedef Iterator::_iterator _iterator;

    void label(char (&buffer)[64], LPCSTR value)
    {
        size_t length = 0;
        if (value) {
            while (length + 1 < sizeof(buffer) && value[length]) {
                const unsigned char symbol = value[length];
                buffer[length] = symbol > ' ' && symbol < 127 ? char(symbol) : '_';
                ++length;
            }
        }
        if (!length)
            buffer[length++] = '-';
        buffer[length] = 0;
    }

    void update_object(_iterator& item)
    {
        CSE_ALifeSchedulable* object = item->second;
        const CSE_Abstract* server = object->base();
        Sample sample = {};
        sample.id = item->first;
        label(sample.section, server ? server->name() : NULL);
        label(sample.name, server ? server->name_replace() : NULL);

        const u64 start = alife_work::tick();
        if (!strcmp(sample.section, "respawn")) {
            respawn_spawn_trace::Scope trace(respawn_spawn_trace::Respawn);
            object->update();
        } else {
            object->update();
        }
        sample.elapsed = alife_work::tick() - start;
        ++frame.calls;
        frame.ticks += sample.elapsed;
        if (sample.elapsed > frame.longest.elapsed)
            frame.longest = sample;
    }

    // The generator takes the scheduling predicate from the verified engine header.
    #include "alife_schedule_predicate.inc"

    void update(CALifeScheduleRegistry& registry)
    {
        if (registry.objects().empty())
            return;

        static_cast<Iterator&>(registry).update(CUpdatePredicate(registry.objects_per_update()));
    }
}
}

extern "C" void xr_alife_schedule_trace_take(alife_schedule_trace::Frame* out)
{
    *out = alife_schedule_trace::frame;
    ZeroMemory(&alife_schedule_trace::frame, sizeof(alife_schedule_trace::frame));
}
