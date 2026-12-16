#ifndef XR_OBJECT_MOTION_INPUT_H
#define XR_OBJECT_MOTION_INPUT_H
#include "../xrCore/xr_chunk_header.h"

// Read-only validation of consumed ANM/ANMS/envelope fields. Counts are bounded
// by remaining bytes before any object/key allocation; generic IReader stays as-is.
namespace xr_object_motion_input {
    struct cursor {
        const u8* data;u32 size,at;
        cursor(const u8* bytes,u32 length):data(bytes),size(length),at(0){}
        bool take(u32 count,const u8*& bytes){if(!data||at>size||count>size-at)return false;bytes=data+at;at+=count;return true;}
        bool byte(u8& value){const u8* p;if(!take(1,p))return false;value=*p;return true;}
        bool word(u16& value){const u8* p;if(!take(2,p))return false;value=xr_read_le16(p);return true;}
        bool dword(u32& value){const u8* p;if(!take(4,p))return false;value=xr_read_le32(p);return true;}
        bool scalar(float& value){u32 bits;if(!dword(bits))return false;memcpy(&value,&bits,4);return true;}
    };
    inline bool finite(float value){u32 bits;memcpy(&bits,&value,4);return (bits&0x7f800000u)!=0x7f800000u;}
    struct header_info {u32 name_bytes,bytes;s32 first,last;float fps;};
    struct envelope_info {u32 bytes,count;int before,after;};
    struct motion_info {u32 bytes,keys;u16 version;};
    struct key_value {
        float value,time;u8 shape;float tension,continuity,bias,param[4];
        key_value(){ZeroMemory(this,sizeof(*this));}
    };
    inline const char* header(cursor& c,header_info& result)
    {
        const u32 begin=c.at;
        if(!c.data||c.at>=c.size)return "object_motion_name";
        const u8* end=static_cast<const u8*>(memchr(c.data+c.at,0,c.size-c.at));
        if(!end)return "object_motion_name";
        header_info value;value.name_bytes=u32(end-(c.data+c.at))+1;c.at+=value.name_bytes;
        u32 first,last;
        if(!c.dword(first)||!c.dword(last)||!c.scalar(value.fps))return "object_motion_header_bounds";
        memcpy(&value.first,&first,4);memcpy(&value.last,&last,4);
        if(!finite(value.fps)||value.fps<=0)return "object_motion_fps";
        const s64 frames=s64(value.last)-value.first;
        const float start=float(value.first)/value.fps,stop=float(value.last)/value.fps;
        if(frames<=0||frames>0x7fffffff||!finite(start)||!finite(stop)||stop<=start)return "object_motion_frame_range";
        value.bytes=c.at-begin;result=value;return NULL;
    }
    inline const char* key(cursor& c,bool legacy,key_value& result)
    {
        key_value value;
        if(!c.scalar(value.value)||!c.scalar(value.time))return "object_motion_key_bounds";
        if(!finite(value.value)||!finite(value.time))return "object_motion_key_nonfinite";
        if(legacy){u32 raw;if(!c.dword(raw))return "object_motion_key_bounds";value.shape=u8(raw&255);}
        else if(!c.byte(value.shape))return "object_motion_key_bounds";
        if(value.shape>5)return "object_motion_key_shape";
        float fields[7]={0,0,0,0,0,0,0};
        if(legacy){for(u32 i=0;i<7;++i)if(!c.scalar(fields[i]))return "object_motion_key_bounds";}
        else if(value.shape!=4)for(u32 i=0;i<7;++i){u16 q;if(!c.word(q))return "object_motion_key_bounds";fields[i]=(float(q)*64.f)/65535.f-32.f;}
        // Legacy LINE/STEP do not consume tangents. Preserve opaque unused bits,
        // including old high shape bits (masked exactly as st_Key::Load_1).
        if(value.shape==0)for(u32 i=0;i<3;++i)if(!finite(fields[i]))return "object_motion_key_tangent_nonfinite";
        if(value.shape==1||value.shape==2)for(u32 i=3;i<5;++i)if(!finite(fields[i]))return "object_motion_key_tangent_nonfinite";
        if(value.shape==5)for(u32 i=3;i<7;++i)if(!finite(fields[i]))return "object_motion_key_tangent_nonfinite";
        value.tension=fields[0];value.continuity=fields[1];value.bias=fields[2];
        for(u32 i=0;i<4;++i)value.param[i]=fields[3+i];
        result=value;return NULL;
    }
    inline const char* envelope(cursor& c,bool legacy,envelope_info& output)
    {
        const u32 begin=c.at;envelope_info result;
        if(legacy){u32 before,after;if(!c.dword(before)||!c.dword(after)||!c.dword(result.count))return "object_motion_envelope_bounds";if(before>5||after>5)return "object_motion_behavior";result.before=int(before);result.after=int(after);}
        else {u8 before,after;u16 count;if(!c.byte(before)||!c.byte(after)||!c.word(count))return "object_motion_envelope_bounds";if(before>5||after>5)return "object_motion_behavior";result.before=before;result.after=after;result.count=count;}
        if(result.count>(c.size-c.at)/(legacy?40u:9u))return "object_motion_key_count";
        for(u32 i=0;i<result.count;++i){key_value value;const char* error=key(c,legacy,value);if(error)return error;}
        result.bytes=c.at-begin;output=result;return NULL;
    }
    inline const char* motion(cursor& c,motion_info& output)
    {
        const u32 begin=c.at;header_info h;const char* error=header(c,h);if(error)return error;
        motion_info result;result.keys=0;
        if(!c.word(result.version))return "object_motion_version_bounds";
        if(result.version!=3&&result.version!=4&&result.version!=5)return "object_motion_version";
        for(u32 channel=0;channel<6;++channel){envelope_info e;error=envelope(c,result.version==3,e);if(error)return error;result.keys+=e.count;}
        result.bytes=c.at-begin;output=result;return NULL;
    }
    inline const char* validate(const u8* data,u32 size,motion_info& output)
    {
        cursor c(data,size);motion_info result;const char* error=motion(c,result);if(error)return error;output=result;return NULL;
    }
    inline const char* collection(const u8* data,u32 size,u32& output)
    {
        cursor c(data,size);u32 count;
        if(!c.dword(count)||!count||count>(c.size-c.at)/39u)return "object_motion_collection_count";
        for(u32 i=0;i<count;++i){motion_info value;const char* error=motion(c,value);if(error)return error;}
        output=count;return NULL;
    }
    inline const char* file_chunk(const u8* data,u32 size,const u8*& output,u32& length)
    {
        if(!data)return "object_motion_file_pointer";
        const u8* first=NULL;u32 bytes=0;
        for(u32 at=0;at<size;){xr_chunk_header h;if(!xr_decode_chunk_header(data+at,size-at,&h))return "object_motion_chunk_bounds";
            if((h.raw_id&0x7fffffffu)==0x1100&&!first){if(h.raw_id&0x80000000u)return "object_motion_compressed_chunk";first=data+at+8;bytes=h.size;}
            at+=8+h.size;}
        if(!first)return "object_motion_chunk_missing";
        motion_info info;const char* error=validate(first,bytes,info);if(error)return error;
        output=first;length=bytes;return NULL;
    }
}
#endif
