    // Included in the public part of Grid. Legacy visual-radius queries do
    // not mutate the spatial residency history used by this path.
    const std::vector<Candidate>& select_cells(float x, float z, float inner, float preload, float retain)
    {
        candidates_.clear();
        cell_stats_ = CellStats();
        if (!columns_ || !(x >= -8192.f && x <= 8192.f && z >= -8192.f && z <= 8192.f &&
            inner >= 0.f && inner <= preload && preload <= retain && retain <= 1024.f))
            return candidates_;
        if (++stamp_ == 0) {
            std::fill(marks_.begin(), marks_.end(), 0);
            ++stamp_;
        }

        if (admitted_cells_.empty())
            admitted_cells_.assign(offsets_.size() - 1, 0);
        cell_queue_.clear();
        const float inner_squared = inner * inner;
        const float preload_squared = preload * preload;
        const float retain_squared = retain * retain;
        const int x0 = std::max(extent_.x0, cell(x - retain));
        const int z0 = std::max(extent_.z0, cell(z - retain));
        const int x1 = std::min(extent_.x1, cell(x + retain));
        const int z1 = std::min(extent_.z1, cell(z + retain));
        unsigned overlap = 0;
        for (int cz = z0; cz <= z1; ++cz) {
            for (int cx = x0; cx <= x1; ++cx) {
                const unsigned id = cell_index(cx, cz);
                if (offsets_[id] == offsets_[id+1])
                    continue;
                const float dx = std::max(0.f, std::max(cx*float(cell_size)-x, x-(cx+1)*float(cell_size)));
                const float dz = std::max(0.f, std::max(cz*float(cell_size)-z, z-(cz+1)*float(cell_size)));
                const float distance = dx*dx+dz*dz;
                const bool prior = admitted_cells_[id] != 0;
                if (distance > (prior ? retain_squared : preload_squared))
                    continue;
                const CellRequest request = {id, distance};
                cell_queue_.push_back(request);
                overlap += prior;
                cell_stats_.inner += distance <= inner_squared;
                cell_stats_.retained += distance > preload_squared;
            }
        }
        cell_stats_.admitted = unsigned(cell_queue_.size()) - overlap;
        cell_stats_.released = unsigned(held_cells_.size()) - overlap;
        for (unsigned i = 0; i < held_cells_.size(); ++i)
            admitted_cells_[held_cells_[i]] = 0;
        held_cells_.clear();

        std::sort(cell_queue_.begin(), cell_queue_.end());
        for (unsigned i = 0; i < cell_queue_.size(); ++i) {
            const CellRequest& request = cell_queue_[i];
            admitted_cells_[request.id] = 1;
            held_cells_.push_back(request.id);
            for (unsigned v = offsets_[request.id]; v < offsets_[request.id+1]; ++v) {
                const unsigned id = draws_by_cell_[v];
                if (marks_[id] == stamp_) {
                    ++cell_stats_.shared_references;
                    continue;
                }
                marks_[id] = stamp_;
                const Candidate entry = {id, request.distance_squared, request.distance_squared <= inner_squared};
                candidates_.push_back(entry);
            }
        }
        // A visual spanning more than 64 cells is checked against its own
        // bounds so it does not populate dozens of identical cell lists.
        const unsigned local_visuals = unsigned(candidates_.size());
        for (unsigned i = 0; i < broad_draws_.size(); ++i)
            candidate(broad_draws_[i], x, z, inner_squared, preload_squared);
        cell_stats_.broad = unsigned(candidates_.size()) - local_visuals;
        std::sort(candidates_.begin(), candidates_.end());
        return candidates_;
    }

    const CellStats& cell_stats() const { return cell_stats_; }
    unsigned held_cells() const { return unsigned(held_cells_.size()); }
    size_t cell_bytes() const
    {
        return admitted_cells_.capacity() * sizeof(unsigned char) + held_cells_.capacity() * sizeof(unsigned) +
            cell_queue_.capacity() * sizeof(CellRequest);
    }
