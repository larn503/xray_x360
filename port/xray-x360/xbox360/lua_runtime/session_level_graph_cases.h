#pragma once
static LPCSTR level_graph_bad_cases[]={
    "empty","short_header","truncated_node","extra_byte","bad_version",
    "zero_nodes","huge_nodes","cell_zero","cell_negative","cell_nan",
    "cell_tiny","cell_huge","factor_zero","factor_negative","factor_nan",
    "bbox_nan","bbox_reversed","range_overflow","link_invalid",
    "position_sentinel","position_outside","position_unsorted","plane_vertical"
};
