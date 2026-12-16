// The grid orders both profiles by horizontal distance. This profile fills
// every source span in the inner circle before admitting the outer ring.
unsigned spatial_panorama_pass;
unsigned spatial_panorama_large_uploads;
unsigned spatial_panorama_relocations;

void spatial_panorama_reset_banks()
{
    // A discontinuous relocation cannot retain the old, fragmented packing.
    // Keep the allocations and invalidate only their transient locations.
    if (vertex_residency::meshPool)
        return;
    for (unsigned i = 0; i < vertex_residency::active; ++i) {
        vertex_residency::Bank& bank = vertex_residency::banks[i];
        bank.buffer->BlockUntilNotBusy();
        bank.tail.reset();
        bank.cursor = 0;
        bank.last_draw_frame = 0;
        ++bank.generation;
    }
    for (unsigned i = 0; i < index_residency::active; ++i) {
        index_residency::Bank& bank = index_residency::banks[i];
        bank.buffer->BlockUntilNotBusy();
        bank.used = 0;
        bank.last_draw_frame = 0;
        ++bank.generation;
    }
    vertex_residency::spatial_priority.clear();
    index_residency::spatial_priority.clear();
    ++spatial_panorama_relocations;
}

bool spatial_panorama_vertex_present(const xr_cordon_spatial::Span& span)
{
    using namespace vertex_residency;
    const xr_map<std::pair<u32,u32>,Location>::const_iterator entry = entries.find(std::make_pair(span.buffer,span.first));
    return entry != entries.end() && resident(entry->second,span.count);
}

bool spatial_panorama_index_present(const xr_cordon_spatial::Span& span)
{
    using namespace index_residency;
    const LocationMap::const_iterator entry = locations.find(std::make_pair(span.buffer,span.first));
    if (entry == locations.end() || entry->second.count < span.count)
        return false;
    const Location& range = entry->second;
    return range.bank == bankLimit || (range.bank < active && range.generation == banks[range.bank].generation);
}

bool spatial_panorama_inner_ready()
{
    for (unsigned i = 0; i < spatial_warm_work.size() && spatial_warm_work[i].inside; ++i) {
        const xr_cordon_spatial::Draw& draw = spatial_grid.draw(spatial_warm_work[i].draw);
        if (!spatial_panorama_vertex_present(draw.vertices) || !spatial_panorama_index_present(draw.indices))
            return false;
    }
    return true;
}
