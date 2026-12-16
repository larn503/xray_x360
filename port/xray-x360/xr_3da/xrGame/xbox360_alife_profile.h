#pragma once

// Called once after the new simulator has registered its actor and graph.
static void apply_xbox_alife_profile(CALifeUpdateManager& manager)
{
    string_path filename;
    if (!FS.exist(filename, "$game_config$", "xbox360_alife.ltx"))
        return;
    const CSE_ALifeCreatureActor* actor = manager.graph().actor();
    if (!actor || !ai().game_graph().valid_vertex_id(actor->m_tGraphID))
        return;
    const GameGraph::LEVEL_MAP& levels = ai().game_graph().header().levels();
    const GameGraph::LEVEL_MAP::const_iterator level = levels.find(ai().game_graph().vertex(actor->m_tGraphID)->level_id());
    if (level == levels.end())
        return;
    LPCSTR name = *level->second.name();
    CInifile profile(filename, TRUE);
    LPCSTR section = "switch_distance_m";
    if (!profile.section_exist(section) || !profile.line_exist(section, name)) {
        Msg("XBOX_ALIFE_PROFILE level=%s source=default distance=%.2f", name, manager.switch_distance());
        return;
    }
    LPCSTR value = profile.r_string(section, name);
    char* end = 0;
    double distance = value ? strtod(value, &end) : 0.;
    while (end && (*end == ' ' || *end == '\t')) ++end;
    if (!end || *end || !(distance > 0.) || distance > FLT_MAX || !_valid(float(distance)) || float(distance) == 0.f) {
        Msg("! XBOX_ALIFE_PROFILE level=%s source=invalid distance=%.2f", name, manager.switch_distance());
        return;
    }
    manager.set_switch_distance(float(distance));
    Msg("XBOX_ALIFE_PROFILE level=%s source=config distance=%.2f", name, manager.switch_distance());
}
