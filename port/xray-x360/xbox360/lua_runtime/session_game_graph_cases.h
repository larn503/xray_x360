#pragma once
static const char* graph_bad_cases[]={
    "empty","short_header","bad_version","zero_vertices","zero_levels",
    "huge_edges","huge_points","short_level_name","duplicate_level_id",
    "duplicate_level_name","level_offset_nan","vertex_nan","vertex_level",
    "edge_target","edge_nan","edge_negative","point_nan","point_negative",
    "edge_before","edge_unaligned","edge_past","edge_overlap",
    "point_before","point_unaligned","point_past","point_overlap",
    "truncated_nodes","truncated_edges","truncated_points","missing_trailer",
    "bad_trailer","extra_byte","unterminated_name"
};
