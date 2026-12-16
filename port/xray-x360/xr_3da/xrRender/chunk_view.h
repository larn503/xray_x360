#ifndef XR_R1_CHUNK_VIEW_H
#define XR_R1_CHUNK_VIEW_H

// IReader::open_chunk treats a zero size as not found. The iterator preserves
// a real empty record, which sector/portal metadata legitimately needs.
template <typename reader_type>
inline reader_type* xr_r1_open_chunk_allow_empty(reader_type& reader, unsigned id)
{
    const unsigned position=reader.tell();
    unsigned raw_id=0;
    reader_type* chunk=reader.open_chunk_iterator(raw_id,NULL);
    while (chunk && (raw_id & 0x7FFFFFFFu)!=id)
        chunk=reader.open_chunk_iterator(raw_id,chunk);
    reader.seek(position);
    return chunk;
}
#endif
