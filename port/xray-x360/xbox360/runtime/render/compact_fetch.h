#pragma once
#include "fetch_mask.h"
namespace compact_fetch {
struct Proof { IDirect3DVertexShader9* shader;bool safe; };
static Proof proofs[96];
static unsigned count,positive,rawDraws,compactDraws,fastHits;
static u64 reducedBytes;
static IDirect3DVertexShader9* last;
static bool lastSafe;
static bool verify(IDirect3DVertexShader9* shader){
    if(!shader)return false;
    if(shader==last){++fastHits;return lastSafe;}
    last=shader;lastSafe=false;
    for(unsigned i=0;i<count;++i)if(proofs[i].shader==shader)return lastSafe=proofs[i].safe;
    if(count==96)return false;
    unsigned bytes=0;shader->GetFunction(NULL,&bytes);
    if(bytes && bytes<=1024*1024){
        xr_vector<DWORD> code((bytes+3)/4);
        shader->GetFunction(&code[0],&bytes);
        ID3DXBuffer* listing=NULL;
        if(SUCCEEDED(D3DXDisassembleShaderEx(&code[0],D3DXDISASSEMBLER_SHOW_ADDRESSES|D3DXDISASSEMBLER_SHOW_RUNTIME_DATA,
            NULL,&listing)) && listing) {
            lastSafe=alpha_fetch_proof((const char*)listing->GetBufferPointer());
            listing->Release();
        }
    }
    shader->AddRef();proofs[count].shader=shader;proofs[count++].safe=lastSafe;
    if(lastSafe)++positive;
    return lastSafe;
}
static bool layout(const xr_level_geom_decl* f,unsigned n,unsigned stride){
    if(stride!=32 || (n!=5 && n!=6))return false;
    const unsigned uses[]={0,3,6,7};
    const unsigned offsets[]={0,12,16,20};
    for(unsigned i=0;i<n;++i){
        if(f[i].stream || f[i].method || f[i].usage_index>1)return false;
        if(i<4 && (f[i].usage!=uses[i] || f[i].offset!=offsets[i] ||
                   f[i].usage_index || f[i].type!=(i?4:2)))return false;
    }
    if(f[4].offset!=24 || f[4].usage_index)return false;
    if(n==5)return f[4].type==7 && f[4].usage==5;
    if(f[5].offset!=28 || f[5].type!=6 || f[5].usage!=5)return false;
    return (f[4].type==6 && f[4].usage==5 && f[5].usage_index==1) ||
           (f[4].type==4 && f[4].usage==10 && !f[5].usage_index);
}
static void declaration(D3DVERTEXELEMENT9* output,const D3DVERTEXELEMENT9* input,unsigned n){
    CopyMemory(output,input,n*sizeof(*input));
    output[3].Offset=16;
    // Native big-endian ARGB word holds T.w in alpha and B.w in red.
    const DWORD red=(D3DDECLTYPE_D3DCOLOR&D3DDECLTYPE_SWIZZLEX_MASK)>>D3DDECLTYPE_SWIZZLEX_SHIFT;
    output[3].Type=(D3DDECLTYPE_D3DCOLOR&~D3DDECLTYPE_SWIZZLEW_MASK)|(red<<D3DDECLTYPE_SWIZZLEW_SHIFT);
    for(unsigned i=4;i+1<n;++i)output[i].Offset-=4;
}
static void copy28(DWORD* out,const DWORD* src,unsigned n){
    for(unsigned i=0;i<n;++i,src+=8,out+=7){
        out[0]=src[0];out[1]=src[1];out[2]=src[2];out[3]=src[3];
        out[4]=(src[4]&0xff000000)|((src[5]>>8)&0x00ff0000);
        out[5]=src[6];out[6]=src[7];
    }
}
static void close(){
    Msg("R1_COMPACT_FETCH shaders=%u eligible=%u compact_draws=%u raw_draws=%u reduced=%I64u last_hits=%u",
        count,positive,compactDraws,rawDraws,reducedBytes,fastHits);
    for(unsigned i=0;i<count;++i)proofs[i].shader->Release();
    last=NULL;lastSafe=false;count=positive=rawDraws=compactDraws=fastHits=0;reducedBytes=0;
}
}
