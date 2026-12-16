#ifndef XR_NET_EVENT_ENVELOPE_H
#define XR_NET_EVENT_ENVELOPE_H
// Read-only LE envelope preflight. Class-specific payloads remain unaudited.
namespace xr_event {
    typedef unsigned char byte;
    inline unsigned int le16(const byte* p) {return p[0]|(static_cast<unsigned int>(p[1])<<8);}
    inline bool invalid(const char*& reason,const char* value) {reason=value;return false;}
    inline bool validate(const void* input,unsigned int bytes,const char*& reason) {
        if(!input)return invalid(reason,"null_packet");
        if(bytes<2 || bytes>8192)return invalid(reason,"packet_size");
        const byte* data=static_cast<const byte*>(input);
        const unsigned int kind=le16(data);
        if(kind==8) {
            if(bytes<10)return invalid(reason,"event_header");
        }else if(kind==20) {
            unsigned int at=2;
            while(at<bytes) {
                const unsigned int count=data[at++];
                if(count>bytes-at)return invalid(reason,"pack_child_bounds");
                if(count<2)return invalid(reason,"pack_child_header");
                const unsigned int child=le16(data+at);
                if(child==8) {
                    if(count<10)return invalid(reason,"pack_event_header");
                }else if(child!=1)return invalid(reason,"pack_child_type");
                at+=count;
            }
        }else return invalid(reason,"message_type");
        reason=0;return true;
    }
}
#endif
