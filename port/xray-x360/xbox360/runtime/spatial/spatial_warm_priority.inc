// Bank ownership is evaluated for the new center before any further warming.
// Check generations to ignore a location left by a recycled bank.
void spatial_mark_resident(const xr_cordon_spatial::Draw& draw, bool inner, bool current_zone, bool near_player)
{
    const std::pair<u32,u32> vb(draw.vertices.buffer, draw.vertices.first);
    const xr_map<std::pair<u32,u32>,vertex_residency::Location>::const_iterator vertex =
        vertex_residency::entries.find(vb);
    if (vertex != vertex_residency::entries.end()) {
        const vertex_residency::Location& loc = vertex->second;
        if (loc.count && loc.bank < vertex_residency::active &&
            loc.bank < vertex_residency::spatial_demand_slot() &&
            vertex_residency::banks[loc.bank].generation == loc.generation) {
            if (current_zone)
                vertex_residency::spatial_priority.mark(loc.bank, loc.generation, inner);
            else if (inner)
                vertex_residency::spatial_priority.retain_inner(loc.bank, loc.generation);
            if (near_player)
                vertex_residency::spatial_priority.remember(loc.bank, loc.generation);
        }
    }
    const std::pair<u32,u32> ib(draw.indices.buffer, draw.indices.first);
    const index_residency::LocationMap::const_iterator index =
        index_residency::locations.find(ib);
    if (index != index_residency::locations.end()) {
        const index_residency::Location& loc = index->second;
        if (loc.count && loc.bank < index_residency::active &&
            loc.bank < index_residency::spatial_demand_slot() &&
            index_residency::banks[loc.bank].generation == loc.generation) {
            if (current_zone)
                index_residency::spatial_priority.mark(loc.bank, loc.generation, inner);
            else if (inner)
                index_residency::spatial_priority.retain_inner(loc.bank, loc.generation);
            if (near_player)
                index_residency::spatial_priority.remember(loc.bank, loc.generation);
        }
    }
}

void spatial_reclassify_banks(unsigned metres)
{
    const bool history = strstr(Core.Params, "-r1_prepared_bank_history") != NULL;
    vertex_residency::spatial_priority.advance(metres, history ? 3 : 0);
    index_residency::spatial_priority.advance(metres, history ? 2 : 0);
    vertex_residency::spatial_priority.begin_zone();
    index_residency::spatial_priority.begin_zone();
    for (unsigned i = 0; i < spatial_warm_work.size(); ++i) {
        const xr_cordon_spatial::Candidate& candidate = spatial_warm_work[i];
        spatial_mark_resident(spatial_grid.draw(candidate.draw), candidate.inside, true,
            history && candidate.distance_squared <= spatial_history_near_squared);
    }
    unsigned vertices = 0, indices = 0;
    for (unsigned i = 0; i < vertex_residency::active; ++i) {
        const u32 generation = vertex_residency::banks[i].generation;
        vertex_residency::spatial_priority.end_zone(i, generation);
        vertices += vertex_residency::spatial_priority.held(i, generation);
    }
    for (unsigned i = 0; i < index_residency::active; ++i) {
        const u32 generation = index_residency::banks[i].generation;
        index_residency::spatial_priority.end_zone(i, generation);
        indices += index_residency::spatial_priority.held(i, generation);
    }
    ++spatial_warm_zones;
    spatial_warm_max_vertex_holds = _max(spatial_warm_max_vertex_holds, vertices);
    spatial_warm_max_index_holds = _max(spatial_warm_max_index_holds, indices);
    if (history) {
        unsigned vb = vertex_residency::spatial_priority.select_recent(vertex_residency::banks,
            _min(vertex_residency::active, vertex_residency::spatial_demand_slot()));
        unsigned ib = index_residency::spatial_priority.select_recent(index_residency::banks,
            _min(index_residency::active, index_residency::spatial_demand_slot()));
        spatial_history_vertex_holds += vb;
        spatial_history_index_holds += ib;
    }
}
