#pragma once

// IReader::find_chunk consumes little-endian headers on Xbox. Object payloads
// have their own codecs and must not be converted along with these two fields.
namespace XrALifeSaveChunk {
inline void write_word(IWriter& writer, u32 value)
{
    const u8 bytes[] = {u8(value), u8(value >> 8), u8(value >> 16), u8(value >> 24)};
    writer.w(bytes, sizeof(bytes));
}

inline u32 begin(IWriter& writer, u32 id)
{
    write_word(writer, id);
    write_word(writer, 0);
    return writer.tell();
}

inline void finish(IWriter& writer, u32 payload)
{
    const u32 end = writer.tell();
    R_ASSERT(payload >= 8 && end >= payload);
    writer.seek(payload - 4);
    write_word(writer, end - payload);
    writer.seek(end);
}
}
