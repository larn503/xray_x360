#pragma once
#include "../xrCore/xr_le_reader.h"

// Classic demos contain raw PC Fmatrix records, not native-endian structures.
// The caller includes the genuine Core matrix and reader/writer declarations.
namespace xr_demo_matrix {
enum { record_bytes=64 };
typedef char exact_matrix_layout[sizeof(Fmatrix)==record_bytes ? 1 : -1];

inline bool valid(const Fmatrix& matrix)
{
    for(unsigned row=0;row<4;++row)for(unsigned column=0;column<4;++column){
        u32 bits;memcpy(&bits,&matrix.m[row][column],4);
        if((bits&0x7f800000u)==0x7f800000u)return false;
    }
    if(matrix.m[0][3]!=0.f || matrix.m[1][3]!=0.f || matrix.m[2][3]!=0.f || matrix.m[3][3]!=1.f)return false;
    const double a=matrix.m[0][0],b=matrix.m[0][1],c=matrix.m[0][2];
    const double d=matrix.m[1][0],e=matrix.m[1][1],f=matrix.m[1][2];
    const double g=matrix.m[2][0],h=matrix.m[2][1],i=matrix.m[2][2];
    return a*(e*i-f*h)-b*(d*i-f*g)+c*(d*h-e*g)!=0.;
}

inline bool decode(const u8* bytes,unsigned size,Fmatrix& output)
{
    if(!bytes || size!=record_bytes)return false;
    Fmatrix pending;
    for(unsigned row=0;row<4;++row)for(unsigned column=0;column<4;++column){
        const u32 bits=xr_read_le32(bytes+4*(row*4+column));
        memcpy(&pending.m[row][column],&bits,4);
    }
    if(!valid(pending))return false;
    output=pending;return true;
}

inline bool encode(const Fmatrix& matrix,u8* bytes,unsigned size)
{
    if(!bytes || size!=record_bytes || !valid(matrix))return false;
    u8 pending[record_bytes];
    for(unsigned row=0;row<4;++row)for(unsigned column=0;column<4;++column){
        u32 bits;memcpy(&bits,&matrix.m[row][column],4);
        const unsigned at=4*(row*4+column);
        for(unsigned byte=0;byte<4;++byte)pending[at+byte]=u8(bits>>(byte*8));
    }
    memcpy(bytes,pending,record_bytes);return true;
}

inline bool read(IReader& source,Fmatrix& output)
{
    if(source.elapsed()<record_bytes)return false;
    const unsigned start=source.tell();u8 bytes[record_bytes];source.r(bytes,record_bytes);
    if(decode(bytes,record_bytes,output))return true;
    source.seek(start);return false;
}

inline bool write(IWriter& destination,const Fmatrix& matrix)
{
    u8 bytes[record_bytes];if(!encode(matrix,bytes,record_bytes))return false;
    destination.w(bytes,record_bytes);return true;
}
}
