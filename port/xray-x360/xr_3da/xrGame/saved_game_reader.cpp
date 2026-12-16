#include "../../xrCore/stdafx.h"
#include "../../xrCore/rt_compressor.h"
#include "../../xrCore/rt_lzo1x_bounds_xbox.h"
#include "saved_game_reader.h"

namespace {
unsigned save_le32(const unsigned char* p)
{
    return unsigned(p[0]) | (unsigned(p[1]) << 8) |
        (unsigned(p[2]) << 16) | (unsigned(p[3]) << 24);
}
}

xr_save_blob::xr_save_blob() : data(0), size(0) {}
xr_save_blob::~xr_save_blob() { clear(); }
void xr_save_blob::clear() { xr_free(data); size=0; }

xr_save_read_error xr_save_inspect(IReader& reader, unsigned budget, xr_save_envelope& output)
{
    const int size=reader.length(), position=reader.tell();
    if(size<0 || position<0 || position>size) return xr_save_read_extent;
    if(position) return xr_save_read_position;
    if(size<12) return xr_save_read_truncated;
    const unsigned char* data=static_cast<const unsigned char*>(reader.pointer());
    if(!data) return xr_save_read_null;
    if(save_le32(data)!=0xFFFFFFFFu) return xr_save_read_magic;
    const unsigned version=save_le32(data+4), decoded=save_le32(data+8);
    if(version<2) return xr_save_read_version;
    if(!decoded) return xr_save_read_size;
    if(!budget || decoded>budget || decoded>0x7FFFFFFFu) return xr_save_read_budget;
    const unsigned compressed=unsigned(size)-12;
    if(!compressed) return xr_save_read_truncated;
    unsigned actual=0;
    if(xr_lzo1x_preflight(data+12,compressed,budget,&actual)) return xr_save_read_compressed;
    if(actual!=decoded) return xr_save_read_size_mismatch;
    xr_save_envelope next;
    next.version=version; next.decoded_bytes=decoded;
    next.compressed_bytes=compressed; next.compressed=data+12;
    output=next;
    return xr_save_read_ok;
}

xr_save_read_error xr_save_decode(IReader& reader, unsigned budget, xr_save_blob& output)
{
    if(output.data || output.size) return xr_save_read_destination;
    xr_save_envelope envelope;
    const xr_save_read_error error=xr_save_inspect(reader,budget,envelope);
    if(error!=xr_save_read_ok) return error;
    xr_save_blob next;
    next.data=xr_malloc(envelope.decoded_bytes);
    next.size=rtc_decompress(next.data,envelope.decoded_bytes,envelope.compressed,envelope.compressed_bytes);
    if(next.size!=envelope.decoded_bytes) return xr_save_read_decode;
    output.data=next.data; output.size=next.size;
    next.data=0; next.size=0;
    reader.seek(reader.length());
    return xr_save_read_ok;
}

const char* xr_save_error_name(xr_save_read_error error)
{
    static const char* names[]={"ok","extent","position","truncated","null_span",
        "magic","version","decoded_size","budget","compressed","size_mismatch",
        "destination","decode"};
    return unsigned(error)<sizeof(names)/sizeof(names[0]) ? names[unsigned(error)] : "unknown";
}
