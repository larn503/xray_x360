#pragma once

namespace xr_cordon_spatial {

// A spatial hint must not repeatedly recycle a bank still used by
// visible draws. Unsigned subtraction also handles frame wrap.
inline bool draw_has_cooled(unsigned frame, unsigned last_draw)
{
    return frame - last_draw >= 2;
}

// A generation-bound hold on a shared bank. Data that has remained in the
// outer zone retains an existing hold, but only inner data creates a hold.
template<unsigned BankCount>
class BankPriority {
    struct Mark {
        unsigned generation;
        bool valid;

        Mark() : generation(0), valid(false) {}

        bool matches(unsigned value) const { return valid && generation == value; }
        void set(unsigned value) { generation = value; valid = true; }
        void reset() { valid = false; }
    };

    Mark protected_[BankCount];
    Mark inner_[BankCount];
    Mark outer_[BankCount];
    Mark visited_[BankCount];
    Mark recent_[BankCount];
    unsigned visited_at_[BankCount];
    unsigned distance_, recent_limit_;

public:
    BankPriority() : distance_(0), recent_limit_(0) {}

    void advance(unsigned metres, unsigned limit)
    {
        distance_ += metres;
        recent_limit_ = limit;
    }

    void remember(unsigned slot, unsigned generation)
    {
        if (recent_limit_ && slot < BankCount) {
            visited_[slot].set(generation);
            visited_at_[slot] = distance_;
        }
    }

    template<class Bank>
    unsigned select_recent(const Bank* banks, unsigned eligible)
    {
        for (unsigned slot = 0; slot < BankCount; ++slot)
            recent_[slot].reset();
        unsigned count = 0;
        for (; count < recent_limit_; ++count) {
            unsigned best = eligible;
            unsigned bestAge = 577;
            for (unsigned slot = 0; slot < eligible; ++slot) {
                const unsigned generation = banks[slot].generation;
                if (!visited_[slot].matches(generation) || recent_[slot].matches(generation))
                    continue;
                const unsigned age = distance_ - visited_at_[slot];
                if (age < bestAge) {
                    best = slot;
                    bestAge = age;
                }
            }
            if (best == eligible)
                break;
            recent_[best].set(banks[best].generation);
        }
        return count;
    }

    bool recent(unsigned slot, unsigned generation) const
    {
        return recent_limit_ && slot < BankCount && recent_[slot].matches(generation);
    }

    template<class Bank>
    bool prefer(const Bank* banks, unsigned slot, unsigned other) const
    {
        const bool currentRecent = recent(slot, banks[slot].generation);
        const bool previousRecent = recent(other, banks[other].generation);
        return currentRecent == previousRecent ? banks[slot].access < banks[other].access : !currentRecent;
    }

    void begin_zone()
    {
        for (unsigned slot = 0; slot < BankCount; ++slot) {
            inner_[slot].reset();
            outer_[slot].reset();
        }
    }

    void mark(unsigned slot, unsigned generation, bool inner)
    {
        if (slot >= BankCount)
            return;
        outer_[slot].set(generation);
        if (inner)
            inner_[slot].set(generation);
    }

    void end_zone(unsigned slot, unsigned generation)
    {
        if (inner_[slot].matches(generation))
            protected_[slot].set(generation);
        else if (!outer_[slot].matches(generation) || !protected_[slot].matches(generation))
            protected_[slot].reset();
    }

    void retain_inner(unsigned slot, unsigned generation)
    {
        if (slot < BankCount)
            protected_[slot].set(generation);
    }

    bool held(unsigned slot, unsigned generation) const
    {
        return slot < BankCount && protected_[slot].matches(generation);
    }

    void clear()
    {
        begin_zone();
        distance_ = recent_limit_ = 0;
        for (unsigned slot = 0; slot < BankCount; ++slot) {
            protected_[slot].reset();
            visited_[slot].reset();
            recent_[slot].reset();
        }
    }
};

} // namespace xr_cordon_spatial
