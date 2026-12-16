#pragma once

// In reverse search an item action must satisfy at least one requirement
// that it did not already require itself. The stock apply_reverse builds a
// scratch predecessor while checking this, then discards it on failure.
template <typename Properties>
bool object_action_has_predecessor(const Properties& effects, const Properties& preconditions, const Properties& required)
{
    if (effects.empty() || required.empty() ||
        effects.back().condition() < required.front().condition() ||
        required.back().condition() < effects.front().condition())
        return false;

    typename Properties::const_iterator effect = effects.begin();
    typename Properties::const_iterator pre = preconditions.begin();
    bool contributes = false;
    for (typename Properties::const_iterator goal = required.begin(); goal != required.end(); ++goal) {
        const unsigned id = goal->condition();
        while (effect != effects.end() && effect->condition() < id) ++effect;
        while (pre != preconditions.end() && pre->condition() < id) ++pre;
        const bool hasPrecondition = pre != preconditions.end() && pre->condition() == id;
        if (effect != effects.end() && effect->condition() == id) {
            if (effect->value() != goal->value()) return false;
            if (!hasPrecondition || pre->value() != goal->value()) contributes = true;
        } else if (hasPrecondition && pre->value() != goal->value()) {
            return false;
        }
    }
    return contributes;
}
