#pragma once
static const char* cross_bad_cases[]={
    "empty","short_chunk_header","missing_header","missing_cells",
    "short_header_chunk","truncated_cells","bad_version","zero_nodes",
    "huge_nodes","zero_local_count","huge_local_count","duplicate_header",
    "duplicate_cells","unknown_chunk","compressed_header","extra_byte",
    "cell_nan","cell_negative","bad_game_id","other_level_id",
    "bad_level_guid","bad_game_guid","bad_local_count","anchor_swap",
    "zero_cell_payload"
};
