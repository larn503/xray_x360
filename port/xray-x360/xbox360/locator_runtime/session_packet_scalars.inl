// Independent source oracle generated from Python struct LE fields.
static const u8 scalar_expected[]={0x23,0x51,0xab,0xf9,0x34,0x12,0x2e,0xfb,0xc3,0xb2,0xa1,0xef,0xcd,0xab,0x89,0xb2,0x9e,0x43,0xff,0xef,0xcd,0xab,0x89,0x67,0x45,0x23,0x01,0x35,0xfb,0x04,0x8e,0xe0,0xfe,0xff,0xff,0x00,0x00,0x20,0xc0,0x00,0x00,0x80,0x3f,0x00,0x00,0x00,0xbf,0x00,0x00,0x80,0x44,0x00,0x00,0x80,0xbf,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x40,0x00,0x00,0x80,0x3e,0x00,0x00,0x80,0x3f,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x80,0x3f,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x80,0x3f,0x00,0x00,0x40,0x40,0x00,0x00,0x80,0xc0,0x00,0x00,0xa0,0x40,0x73,0x65,0x73,0x73,0x69,0x6f,0x6e,0x00,0x04,0x00,0x40,0x30,0x20,0x10,0x02,0x57,0x13};
struct scalar_result {bool encoding,by_reference,by_value;u32 count;char hex[265];};
static bool scalar_read(NET_Packet& p,bool reference)
{
    u16 type=0;p.r_begin(type);bool ok=type==0x5123;
    u8 a=0;s8 b=0;u16 c=0;s16 d=0;u32 e=0,f=0;s32 g=0;u64 h=0;s64 i=0;float j=0;
    if(reference){p.r_u8(a);p.r_s8(b);p.r_u16(c);p.r_s16(d);p.r_u24(e);p.r_u32(f);p.r_s32(g);p.r_u64(h);p.r_s64(i);p.r_float(j);}
    else{a=p.r_u8();b=p.r_s8();c=p.r_u16();d=p.r_s16();e=p.r_u24();f=p.r_u32();g=p.r_s32();h=p.r_u64();i=p.r_s64();j=p.r_float();}
    ok=ok&&a==0xab&&b==-7&&c==0x1234&&d==-1234&&e==0xa1b2c3&&f==0x89abcdef&&g==-12345678;
    ok=ok&&h==((u64(0x01234567)<<32)|u64(0x89abcdef))&&i==(s64(-1234567890)*1000-123)&&j==-2.5f;
    Fvector v;Fvector4 q;if(reference){p.r_vec3(v);p.r_vec4(q);}else{v=p.r_vec3();q=p.r_vec4();}
    ok=ok&&v.x==1.f&&v.y==-.5f&&v.z==1024.f&&q.x==-1.f&&q.y==0&&q.z==2.f&&q.w==.25f;
    Fmatrix m;p.r_matrix(m);ok=ok&&m.i.x==1&&m.i.y==0&&m.i.z==0&&m.j.x==0&&m.j.y==1&&m.j.z==0&&m.k.x==0&&m.k.y==0&&m.k.z==1&&m.c.x==3&&m.c.y==-4&&m.c.z==5&&m._14_==0&&m._24_==0&&m._34_==0&&m._44_==1;
    char text[16];p.r_stringZ(text);ok=ok&&!strcmp(text,"session");
    const u16 chunk=p.r_u16();const u32 value=p.r_u32();const u8 chunk8=p.r_u8();const u16 short_value=p.r_u16();
    return ok&&chunk==4&&value==0x10203040&&chunk8==2&&short_value==0x1357&&p.r_eof();
}
static scalar_result scalar_fixture()
{
    NET_Packet p;ZeroMemory(&p,sizeof(p));p.w_begin(0x5123);p.w_u8(0xab);p.w_s8(-7);p.w_u16(0x1234);p.w_s16(-1234);p.w_u24(0xa1b2c3);p.w_u32(0x89abcdef);p.w_s32(-12345678);p.w_u64((u64(0x01234567)<<32)|u64(0x89abcdef));p.w_s64(s64(-1234567890)*1000-123);p.w_float(-2.5f);
    Fvector v;v.set(1,-.5f,1024);Fvector4 q;q.set(-1,0,2,.25f);p.w_vec3(v);p.w_vec4(q);
    Fmatrix m;m.identity();m.c.set(3,-4,5);p.w_matrix(m);p.w_stringZ("session");u32 pos=0;p.w_chunk_open16(pos);p.w_u32(0x10203040);p.w_chunk_close16(pos);p.w_chunk_open8(pos);p.w_u16(0x1357);p.w_chunk_close8(pos);
    scalar_result result;ZeroMemory(&result,sizeof(result));result.count=p.B.count;
    result.encoding=p.B.count==sizeof(scalar_expected)&&!memcmp(p.B.data,scalar_expected,sizeof(scalar_expected));
    for(u32 n=0;n<sizeof(scalar_expected);++n)sprintf_s(result.hex+n*2,sizeof(result.hex)-n*2,"%02x",p.B.data[n]);
    p.construct(scalar_expected,sizeof(scalar_expected));p.timeReceive=0;result.by_reference=scalar_read(p,true);
    p.construct(scalar_expected,sizeof(scalar_expected));p.timeReceive=0;result.by_value=scalar_read(p,false);return result;
}
