#pragma once

#include "alife_object_registry.h"
#include "game_graph.h"
#include "xrServer_Objects_ALife_All.h"

class XboxTransitionDestination {
    const CSE_ALifeCreatureActor& actor;
    GameGraph::_GRAPH_ID swapped;
    bool matched_saved;
    bool matched_swapped;

public:
    XboxTransitionDestination(const CSE_ALifeCreatureActor& actor, const CGameGraph& game_graph)
      : actor(actor), matched_saved(false), matched_swapped(false)
    {
        const GameGraph::_GRAPH_ID saved = actor.m_tGraphID;
        swapped = GameGraph::_GRAPH_ID((saved >> 8) | (saved << 8));
        if (saved == swapped || !game_graph.valid_vertex_id(swapped) ||
            (game_graph.valid_vertex_id(saved) &&
             game_graph.vertex(saved)->level_id() == game_graph.vertex(swapped)->level_id()))
            swapped = saved;
    }

    bool needs_match() const { return swapped != actor.m_tGraphID && !matched_saved; }

    // The local node and position survived the old graph ID byte order bug.
    void observe(const CSE_ALifeLevelChanger& changer)
    {
        if (changer.m_dwNextNodeID != actor.m_tNodeID ||
            !changer.m_tNextPosition.similar(actor.o_Position))
            return;
        matched_saved |= changer.m_tNextGraphID == actor.m_tGraphID;
        matched_swapped |= changer.m_tNextGraphID == swapped;
    }

    GameGraph::_GRAPH_ID graph_id() const
    {
        return needs_match() && matched_swapped ? swapped : actor.m_tGraphID;
    }
};

inline void recover_xbox_transition_destination(CALifeObjectRegistry& objects, const CGameGraph& game_graph)
{
    CSE_ALifeCreatureActor* actor = smart_cast<CSE_ALifeCreatureActor*>(objects.object(0, true));
    if (!actor)
        return;

    XboxTransitionDestination destination(*actor, game_graph);
    if (!destination.needs_match())
        return;

    const CALifeObjectRegistry::OBJECT_REGISTRY& entries = objects.objects();
    for (CALifeObjectRegistry::OBJECT_REGISTRY::const_iterator it = entries.begin();
        it != entries.end() && destination.needs_match(); ++it) {
        const CSE_ALifeLevelChanger* changer = smart_cast<CSE_ALifeLevelChanger*>(it->second);
        if (changer)
            destination.observe(*changer);
    }
    const GameGraph::_GRAPH_ID saved = actor->m_tGraphID;
    const GameGraph::_GRAPH_ID corrected = destination.graph_id();
    if (saved == corrected)
        return;

    actor->m_tGraphID = corrected;
    CSE_ALifeDynamicObject* holder = objects.object(actor->m_holderID, true);
    if (holder && holder->m_tGraphID == saved && holder->m_tNodeID == actor->m_tNodeID &&
        holder->o_Position.similar(actor->o_Position))
        holder->m_tGraphID = corrected;
    Msg("ALIFE_TRANSITION recovered old Xbox destination graph=%u corrected=%u node=%u",
        unsigned(saved), unsigned(corrected), actor->m_tNodeID);
}
