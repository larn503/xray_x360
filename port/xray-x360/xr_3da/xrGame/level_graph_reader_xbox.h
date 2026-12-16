#pragma once
#ifdef _XBOX
namespace XrLevelGraph {
struct View {
    const u8* header;
    const u8* nodes;
    u32 count,rows,columns;
};
// Borrowed immutable original LE bytes; no allocation or reader movement.
// Output is published only after the entire original node array passes.
bool validate(const void* data,u32 bytes,View& result,LPCSTR& error);
bool validate(IReader& reader,View& result,LPCSTR& error);
}
#endif
