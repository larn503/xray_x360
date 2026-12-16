#pragma once
#include "../../xrCore/xr_le_reader.h"

// Private legacy level.ps_static decoder. The file contains PC-order fields,
// including all sixteen floats; generic IReader::r(Fmatrix) cannot convert it.
namespace XrStaticParticles {
struct Record {
    char name[256];
    Fmatrix transform;
};

inline bool decode_record(const void* source, u32 bytes, Record& result, LPCSTR& error)
{
    error = "particle_record_bounds";
    if (!source || bytes < 66) return false;
    const u8* data = static_cast<const u8*>(source);
    const u32 limit = bytes < 256 ? bytes : 256;
    const u8* end = static_cast<const u8*>(memchr(data, 0, limit));
    if (!end || end == data) { error = "particle_name"; return false; }
    const u32 name_bytes = u32(end - data) + 1;
    if (bytes - name_bytes != 64) { error = "particle_matrix_size"; return false; }
    Record next;
    ZeroMemory(&next, sizeof(next));
    memcpy(next.name, data, name_bytes);
    for (u32 i = 0; i < 16; ++i) {
        const u32 bits = xr_read_le32(data + name_bytes + i * 4);
        if ((bits & 0x7f800000u) == 0x7f800000u) {
            error = "particle_matrix_nonfinite"; return false;
        }
        memcpy(&next.transform.m[i / 4][i % 4], &bits, sizeof(bits));
    }
    memcpy(&result, &next, sizeof(next));
    error = "ok";
    return true;
}

inline bool decode_record(IReader& reader, Record& result, LPCSTR& error)
{
    if (reader.tell() < 0 || reader.length() < reader.tell() || reader.elapsed() < 66) {
        error = "particle_reader_bounds"; return false;
    }
    if (!decode_record(reader.pointer(), u32(reader.elapsed()), result, error)) return false;
    reader.advance(reader.elapsed());
    return true;
}

inline bool validate_table(const void* source, u32 bytes, u32& result, LPCSTR& error)
{
    error = "particle_table_bounds";
    if (!source && bytes) return false;
    const u8* data = static_cast<const u8*>(source);
    u32 offset = 0, count = 0;
    while (offset < bytes) {
        if (bytes - offset < 8) { error = "particle_chunk_header"; return false; }
        const u32 id = xr_read_le32(data + offset);
        const u32 size = xr_read_le32(data + offset + 4);
        offset += 8;
        if (id & 0x80000000u) { error = "particle_chunk_compressed"; return false; }
        if (size > bytes - offset) { error = "particle_chunk_bounds"; return false; }
        Record record;
        if (!decode_record(data + offset, size, record, error)) return false;
        offset += size;
        ++count;
    }
    result = count;
    error = "ok";
    return true;
}

inline bool validate_table(IReader& reader, u32& result, LPCSTR& error)
{
    if (reader.tell() != 0 || reader.length() < 0) {
        error = "particle_table_reader_position"; return false;
    }
    return validate_table(reader.length() ? reader.pointer() : NULL,
        u32(reader.length()), result, error);
}
}
