#pragma once
#ifdef _XBOX
namespace XrEvaluation {
struct View {
    const u8 *data,*ranges,*types,*patterns,*parameters;
    u32 bytes,variables,function_type,pattern_count,parameter_count;
    float minimum,maximum;
};
u32 word(const u8* data);
float real(const u8* data);
bool validate(const void* source,u32 bytes,View& result,LPCSTR& error);
bool validate(IReader& reader,View& result,LPCSTR& error);
}
#endif
