// Executes original Windows NET_Packet, independently of the native capture.
#include "../../xrNetServer/stdafx.h"
#include "../../xrNetServer/NET_utils.h"
#include "session_packet_scalars.inl"
#include "session_spawn_fixture.inl"
int main()
{
    const u8 expected[]={0x01,0x41,0x78,0x56,0x34,0x12,0xc3,0xb2,0xa1,0x00,0x00,0x80,0x3f};
    NET_Packet writer;ZeroMemory(&writer,sizeof(writer));
    writer.w_begin(0x4101);writer.w_u32(0x12345678);writer.w_u24(0xa1b2c3);writer.w_float(1.f);
    const bool encoding=writer.B.count==sizeof(expected)&&!memcmp(writer.B.data,expected,sizeof(expected));
    NET_Packet reader;ZeroMemory(&reader,sizeof(reader));reader.construct(expected,sizeof(expected));
    u16 type=0;reader.r_begin(type);const u32 word=reader.r_u32(),three=reader.r_u24();
    const float value=reader.r_float();u32 bits=0;CopyMemory(&bits,&value,4);
    const bool decoding=type==0x4101&&word==0x12345678&&three==0xa1b2c3&&bits==0x3f800000&&reader.r_eof();
    char hex[27];for(u32 i=0;i<sizeof(expected);++i)sprintf_s(hex+i*2,sizeof(hex)-i*2,"%02x",writer.B.data[i]);
    const spawn_result spawn=spawn_fixture();
    const scalar_result scalars=scalar_fixture();const bool ok=spawn.cases==92&&spawn.passed==92&&encoding&&decoding&&scalars.encoding&&scalars.by_reference&&scalars.by_value;
    FILE* file=fopen("session_packet_reference.txt","wb");if(!file)return 20;
    const int result=fprintf(file,"SESSION_PACKET_REFERENCE %s encoding=%u decoding=%u bytes=%u actual=%s type=%04x u32=%08x u24=%08x float_bits=%08x\n",
        ok?"PASS":"FAIL",encoding?1:0,decoding?1:0,writer.B.count,hex,u32(type),word,three,bits);
    const int scalar_write=fprintf(file,"SCALAR_V2 %s encoding=%u by_reference=%u by_value=%u bytes=%u actual=%s\n",
        scalars.encoding&&scalars.by_reference&&scalars.by_value?"PASS":"FAIL",scalars.encoding?1:0,scalars.by_reference?1:0,scalars.by_value?1:0,scalars.count,scalars.hex);
    const int spawn_write=fprintf(file,"SPAWN_ENVELOPE %s cases=%u passed=%u first_failure=%s\n",spawn.cases==92&&spawn.passed==92?"PASS":"FAIL",spawn.cases,spawn.passed,spawn.first_failure[0]?spawn.first_failure:"none");
    const int close=fclose(file);if(result<0||scalar_write<0||spawn_write<0||close)return 21;return ok?0:7;
}
