// Included inside NET_Packet; methods only, no added state or layout changes.
#define XR_NET_PACKET_CHECKED_API 1
    IC bool try_construct(const void* data,u32 size)
    {
        if(size>NET_PacketSizeLimit||(!data&&size))return false;
        if(size)CopyMemory(B.data,data,size);
        B.count=size;r_pos=0;return true;
    }
    IC bool can_read(u32 count) const
    {
        return B.count<=NET_PacketSizeLimit&&r_pos<=B.count&&count<=B.count-r_pos;
    }
    IC bool try_read(void* destination,u32 count)
    {
        if(!can_read(count)||(!destination&&count))return false;
        if(count)CopyMemory(destination,B.data+r_pos,count);
        r_pos+=count;return true;
    }
    IC bool try_write(const void* source,u32 count)
    {
        // Preserve original strict written-count bound, without sum overflow.
        if(B.count>=NET_PacketSizeLimit||count>=NET_PacketSizeLimit-B.count||(!source&&count))return false;
        if(count)CopyMemory(B.data+B.count,source,count);
        B.count+=count;return true;
    }
    IC bool try_patch(u32 position,const void* source,u32 count)
    {
        if(B.count>NET_PacketSizeLimit||position>B.count||count>B.count-position||(!source&&count))return false;
        if(count)CopyMemory(B.data+position,source,count);
        return true;
    }
    IC bool try_seek(u32 position)
    {
        // Native checked seeking may point at the exhausted end, without access.
        if(B.count>NET_PacketSizeLimit||position>B.count)return false;
        r_pos=position;return true;
    }
    IC bool try_advance(u32 count)
    {
        if(!can_read(count))return false;
        r_pos+=count;return true;
    }
    IC bool string_span(u32& bytes) const
    {
        if(!can_read(1))return false;
        const BYTE* zero=(const BYTE*)memchr(B.data+r_pos,0,B.count-r_pos);
        if(!zero)return false;
        bytes=u32(zero-(B.data+r_pos))+1;return true;
    }
    IC bool try_stringZ(LPSTR destination,u32 capacity)
    {
        u32 bytes=0;
        if(!destination||!string_span(bytes)||bytes>capacity)return false;
        CopyMemory(destination,B.data+r_pos,bytes);r_pos+=bytes;return true;
    }
