#pragma once

static u32 xr_release_level_graph_xbox(R_dsgraph_structure& graph)
{
	graph.r_dsgraph_destroy			();

    // Static Xbox renderer survives Startup; destroy() released every node,
    // but FixedMAP retains its old pool/limit. Reset only those empty owners.
    R_ASSERT2(!graph.mapNormal[0].begin() && !graph.mapNormal[1].begin() && !graph.mapMatrix[0].begin() && !graph.mapMatrix[1].begin() && !graph.mapSorted.begin() && !graph.mapHUD.begin() && !graph.mapLOD.begin() && !graph.mapDistort.begin(),"Native dsgraph terminal reset requires destroyed node owners");
    const u32 previous_graph_capacity=graph.mapNormal[0].allocated()+graph.mapNormal[1].allocated()+graph.mapMatrix[0].allocated()+graph.mapMatrix[1].allocated()+graph.mapSorted.allocated()+graph.mapHUD.allocated()+graph.mapLOD.allocated()+graph.mapDistort.allocated();
    graph.mapNormal[0].discard();graph.mapNormal[1].discard();graph.mapMatrix[0].discard();graph.mapMatrix[1].discard();
    graph.mapSorted.discard();graph.mapHUD.discard();graph.mapLOD.discard();graph.mapDistort.discard();
    R_ASSERT2(!graph.mapNormal[0].size() && !graph.mapNormal[0].allocated() && !graph.mapNormal[1].size() && !graph.mapNormal[1].allocated() && !graph.mapMatrix[0].size() && !graph.mapMatrix[0].allocated() && !graph.mapMatrix[1].size() && !graph.mapMatrix[1].allocated() && !graph.mapSorted.size() && !graph.mapSorted.allocated() && !graph.mapHUD.size() && !graph.mapHUD.allocated() && !graph.mapLOD.size() && !graph.mapLOD.allocated() && !graph.mapDistort.size() && !graph.mapDistort.allocated(),"Native dsgraph terminal reset retained storage counts");
    return previous_graph_capacity;
}
