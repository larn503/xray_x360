#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

namespace xr_cordon_spatial {

struct Span {
    unsigned buffer;
    unsigned first;
    unsigned count;
};

struct Draw {
    float x_min, z_min, x_max, z_max;
    Span vertices;
    Span indices;
};

struct Candidate {
    unsigned draw;
    float distance_squared;
    bool inside;

    bool operator<(const Candidate& other) const
    {
        if (distance_squared != other.distance_squared)
            return distance_squared < other.distance_squared;
        return draw < other.draw;
    }
};

struct CellStats {
    unsigned admitted, released, inner, retained, shared_references, broad;
    CellStats() : admitted(0), released(0), inner(0), retained(0), shared_references(0), broad(0) {}
};

class Grid {
    enum { cell_size = 24, max_cells = 16384, max_cells_per_draw = 64 };

    struct Rect {
        int x0, z0, x1, z1;
    };

    std::vector<Draw> draws_;
    std::vector<unsigned> offsets_;
    std::vector<unsigned> draws_by_cell_;
    std::vector<unsigned> broad_draws_;
    std::vector<unsigned> marks_;
    std::vector<Candidate> candidates_;
    struct CellRequest {
        unsigned id;
        float distance_squared;
        bool operator<(const CellRequest& other) const
        {
            if (distance_squared != other.distance_squared)
                return distance_squared < other.distance_squared;
            return id < other.id;
        }
    };
    std::vector<unsigned char> admitted_cells_;
    std::vector<unsigned> held_cells_;
    std::vector<CellRequest> cell_queue_;
    CellStats cell_stats_;
    Rect extent_;
    unsigned stamp_;
    unsigned columns_;

    static int cell(float value)
    {
        return static_cast<int>(std::floor(value / cell_size));
    }

    static Rect bounds(const Draw& draw)
    {
        Rect result = {cell(draw.x_min), cell(draw.z_min), cell(draw.x_max), cell(draw.z_max)};
        return result;
    }

    unsigned cell_index(int x, int z) const
    {
        return (z - extent_.z0) * columns_ + (x - extent_.x0);
    }

    void candidate(unsigned id, float x, float z, float inner_squared, float outer_squared)
    {
        if (marks_[id] == stamp_)
            return;
        marks_[id] = stamp_;
        const Draw& draw = draws_[id];
        const float dx = std::max(0.0f, std::max(draw.x_min - x, x - draw.x_max));
        const float dz = std::max(0.0f, std::max(draw.z_min - z, z - draw.z_max));
        const float distance = dx * dx + dz * dz;
        if (distance <= outer_squared) {
            Candidate result = {id, distance, distance <= inner_squared};
            candidates_.push_back(result);
        }
    }

public:
    Grid() : stamp_(0), columns_(0) {}

    void clear()
    {
        Grid empty;
        draws_.swap(empty.draws_);
        offsets_.swap(empty.offsets_);
        draws_by_cell_.swap(empty.draws_by_cell_);
        broad_draws_.swap(empty.broad_draws_);
        marks_.swap(empty.marks_);
        candidates_.swap(empty.candidates_);
        admitted_cells_.swap(empty.admitted_cells_);
        held_cells_.swap(empty.held_cells_);
        cell_queue_.swap(empty.cell_queue_);
        cell_stats_ = CellStats();
        columns_ = stamp_ = 0;
    }

    bool add(const Draw& draw)
    {
        // Reject nonfinite/bad bounds before converting them to grid indices.
        if (columns_ || !(draw.x_min >= -8192.0f && draw.x_min <= draw.x_max &&
            draw.x_max <= 8192.0f && draw.z_min >= -8192.0f &&
            draw.z_min <= draw.z_max && draw.z_max <= 8192.0f) ||
            !draw.vertices.count || !draw.indices.count)
            return false;
        draws_.push_back(draw);
        return true;
    }

    bool build()
    {
        if (draws_.empty() || columns_)
            return false;
        extent_ = bounds(draws_[0]);
        for (unsigned i = 1; i < draws_.size(); ++i) {
            const Rect rect = bounds(draws_[i]);
            extent_.x0 = std::min(extent_.x0, rect.x0);
            extent_.z0 = std::min(extent_.z0, rect.z0);
            extent_.x1 = std::max(extent_.x1, rect.x1);
            extent_.z1 = std::max(extent_.z1, rect.z1);
        }
        const unsigned columns = extent_.x1 - extent_.x0 + 1;
        const unsigned cells = columns * (extent_.z1 - extent_.z0 + 1);
        if (cells > max_cells)
            return false;
        columns_ = columns;
        offsets_.assign(cells + 1, 0);
        for (unsigned i = 0; i < draws_.size(); ++i) {
            const Rect rect = bounds(draws_[i]);
            if ((rect.x1 - rect.x0 + 1) * (rect.z1 - rect.z0 + 1) > max_cells_per_draw) {
                broad_draws_.push_back(i);
                continue;
            }
            for (int z = rect.z0; z <= rect.z1; ++z)
                for (int x = rect.x0; x <= rect.x1; ++x)
                    ++offsets_[cell_index(x, z) + 1];
        }
        for (unsigned i = 1; i <= cells; ++i)
            offsets_[i] += offsets_[i - 1];
        draws_by_cell_.resize(offsets_.back());
        std::vector<unsigned> cursors(offsets_);
        for (unsigned i = 0; i < draws_.size(); ++i) {
            const Rect rect = bounds(draws_[i]);
            if ((rect.x1 - rect.x0 + 1) * (rect.z1 - rect.z0 + 1) > max_cells_per_draw)
                continue;
            for (int z = rect.z0; z <= rect.z1; ++z)
                for (int x = rect.x0; x <= rect.x1; ++x)
                    draws_by_cell_[cursors[cell_index(x, z)]++] = i;
        }
        marks_.assign(draws_.size(), 0);
        candidates_.reserve(draws_.size());
        return true;
    }

#include "spatial_cell_membership.inc"

    const Draw& draw(unsigned id) const { return draws_[id]; }

    size_t allocated_bytes() const
    {
        return draws_.capacity() * sizeof(Draw) +
            (offsets_.capacity() + draws_by_cell_.capacity() + broad_draws_.capacity() +
             marks_.capacity()) * sizeof(unsigned) +
            candidates_.capacity() * sizeof(Candidate);
    }

    const std::vector<Candidate>& select(float x, float z, float inner, float outer)
    {
        candidates_.clear();
        if (!columns_ || !(x >= -8192.0f && x <= 8192.0f && z >= -8192.0f &&
            z <= 8192.0f && inner >= 0 && inner <= outer && outer <= 1024.0f))
            return candidates_;
        if (++stamp_ == 0) {
            std::fill(marks_.begin(), marks_.end(), 0);
            ++stamp_;
        }
        const float inner_squared = inner * inner;
        const float outer_squared = outer * outer;
        const int x0 = std::max(extent_.x0, cell(x - outer));
        const int z0 = std::max(extent_.z0, cell(z - outer));
        const int x1 = std::min(extent_.x1, cell(x + outer));
        const int z1 = std::min(extent_.z1, cell(z + outer));
        for (int cz = z0; cz <= z1; ++cz) {
            for (int cx = x0; cx <= x1; ++cx) {
                const unsigned id = cell_index(cx, cz);
                for (unsigned i = offsets_[id]; i < offsets_[id + 1]; ++i)
                    candidate(draws_by_cell_[i], x, z, inner_squared, outer_squared);
            }
        }
        for (unsigned i = 0; i < broad_draws_.size(); ++i)
            candidate(broad_draws_[i], x, z, inner_squared, outer_squared);
        std::sort(candidates_.begin(), candidates_.end());
        return candidates_;
    }
};

} // namespace xr_cordon_spatial
