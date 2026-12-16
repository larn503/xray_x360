static const char* spawn_phase_names[] = {
    "game_object", "object_ini", "native_reload", "native_reinit", "client_data", "placement", "supplies",
    "binder_reload", "binder_reinit", "binder_spawn", "model_find", "model_reader", "model_load", "model_register"
};
C_ASSERT(sizeof(spawn_phase_names)/sizeof(*spawn_phase_names)==spawn_phases::Count);

static void print_spawn_phases(const spawn_phases::Frame& sample,unsigned group,unsigned index,u32 frame)
{
    for (unsigned phase=0;phase<spawn_phases::Count;++phase) {
        const asset_spawn_detail::PhaseCost& cost=sample.phase[phase];
        record("CORDON_SPAWN_PHASE group=%u index=%u frame=%u name=%s calls=%u ticks=%I64u\n",
            group,index,frame,spawn_phase_names[phase],cost.calls,cost.ticks);
    }
}
