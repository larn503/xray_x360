#include "../stdafx.h"
#pragma hdrstop
#ifdef _XBOX
#include "r1_texture_dds_xbox.h"
#include "r1_terrain_upload_xbox.h"
#include "r1_level_texture_cap_xbox.h"
#include "../../xrCore/stream_reader.h"
#include "../../xbox360/runtime/render/dds-timing.inc"
#include "../../xbox360/runtime/render/r1-dds-ahead.h"
#include "SH_Texture.h"
#include "IGame_Level.h"
#include "../../xrCore/xr_archive_file_region.h"

extern "C" void xr_ui_authored_dimensions(LPCSTR,u32&,u32&,bool);
extern "C" int xr_ui_texture_rule(LPCSTR name,bool request);
void fix_texture_name(LPSTR name);

// These directories contain world materials. UI atlases and level lighting
// use their original dimensions independently of the preview texture budget.
bool xr_is_world_material(LPCSTR name)
{
    static const char* const groups[] = {"act","car","corp","crete","det","door",
        "fbr","glas","grnd","mtl","prop","sign","ston","tree","trees","veh","wm","wood"};
    const char* end = strpbrk(name,"\\/");
    if (!end) return false;
    const size_t length = end - name;
    for (u32 i=0; i<sizeof(groups)/sizeof(groups[0]); ++i)
        if (strlen(groups[i]) == length && !_strnicmp(name,groups[i],length)) return true;
    return false;
}

// Keep the normal adaptive world-material list. These additional material
// groups use the configured base mip quality in the Xbox A-Life session.
static bool alife_mip_material(LPCSTR name)
{
    const char* slash = strpbrk(name, "\\/");
    if (!slash) return false;
    const char* const groups[] = {"detail", "wpn", "artifact", "human", "monsters"};
    const size_t length = slash - name;
    for (unsigned i = 0; i != sizeof(groups)/sizeof(groups[0]); ++i)
        if (strlen(groups[i]) == length && !_strnicmp(name, groups[i], length)) return true;
    return false;
}

static u32 dxt_level_bytes(u32 width, u32 height, u32 block)
{
    return ((width+3)/4)*((height+3)/4)*block;
}

static void write_dds_u32(u8* out, u32 value)
{
    for (unsigned i=0; i<4; ++i) out[i] = u8(value >> (i*8));
}

// Match the preference order used by the PC texture_lod command. Odd values
// prioritize names from the original system.ltx list.
extern int xr_auto_texture_lod;
static bool resolve_dds(LPCSTR name, string_path& normalized, string_path& path)
{
    if (!name || !name[0]) return false;
    u32 length = 0;
    while (length < sizeof(normalized) && name[length])
        ++length;
    if (length == sizeof(normalized)) return false;
    strcpy_s(normalized,name);
    fix_texture_name(normalized);
    return (FS.path_exist("$level$") && FS.exist(path,"$level$",normalized,".dds")) ||
        (FS.path_exist("$game_saves$") && FS.exist(path,"$game_saves$",normalized,".dds")) ||
        FS.exist(path,"$game_textures$",normalized,".dds");
}

class DdsStreamInput {
    CStreamReader* disk;
    const u8* memory;
    u32 size, offset;
public:
    DdsStreamInput() : disk(NULL), memory(NULL), size(0), offset(0) {}
    ~DdsStreamInput() { close(); }

    bool open(LPCSTR path, const u8* bytes, u32 length)
    {
        if (bytes) {
            memory=bytes;
            size=length;
        } else disk=FS.rs_open(NULL,path);
        return memory || disk;
    }

    void close()
    {
        if (!disk) return;
        FS.r_close(disk);
        disk=NULL;
    }
    u32 length() const { return memory ? size : disk->length(); }
    u32 tell() const { return memory ? offset : disk->tell(); }

    void seek(u32 next)
    {
        if (memory) {
            R_ASSERT2(next <= size,"DDS read offset outside staged file");
            offset=next;
        } else disk->seek(next);
    }

    void r(void* output, u32 count)
    {
        if (memory) {
            R_ASSERT2(offset <= size && count <= size-offset,"DDS read outside staged file");
            memcpy(output,memory+offset,count);
            offset+=count;
        } else disk->r(output,count);
    }
};
#include "../../xbox360/runtime/render/compact-tail-profile.h"
#include "../../xbox360/runtime/render/compact-tail-reader.inc"
#include "../../xbox360/runtime/render/compact-dds-upload.inc"
#include "../../xbox360/runtime/render/r1-dds-ahead.inc"
#include "../../xbox360/runtime/render/dds-fallback-trace.h"
extern "C" unsigned xr_archive_audio_thread;

namespace dds_fallback_trace {
    static bool enabled;
    static u32 size, seen;
    static Sample samples[Capacity];

    extern "C" void begin(bool active)
    {
        enabled = active;
        size = seen = 0;
    }

    extern "C" const Sample* finish(u32& count, u32& total)
    {
        enabled = false;
        count = size;
        total = seen;
        return samples;
    }

    static void add(LPCSTR name, LPCSTR path, u64 ticks, Reason reason, bool ok, const dds_open_breakdown::Cost& phases)
    {
        ++seen;
        if (size == Capacity)
            return;
        Sample& row = samples[size++];
        // Both strings originate in the same bounded DDS name/path parser.
        strcpy_s(row.name, name);
        const CLocatorAPI::file* desc = FS.exist(path);
        row.frame = Device.dwFrame;
        row.ticks = ticks;
        row.open = phases;
        row.bytes = desc ? desc->size_real : 0;
        row.stored = desc ? desc->size_compressed : 0;
        row.archive = desc && desc->vfs != u32(-1);
        row.read_ok = ok;
        row.reason = reason;
    }
}


static u32 requested_mips(LPCSTR name, int quality)
{
    const u32 lod=u32(quality);
    if ((lod==1 || lod==3) && pSettings && pSettings->section_exist("reduce_lod_texture_list")) {
        const CInifile::Sect& section=pSettings->r_section("reduce_lod_texture_list");
        for (CInifile::SectCIt it=section.Data.begin(); it!=section.Data.end(); ++it)
            if (strstr(name,it->first.c_str())) return lod/2+1;
    }
    return lod/2;
}

// Skip only complete authored levels. Keep at least 128 texels on the
// longest axis, all original tail levels and the existing preview default.
static u32 preview_mip_bytes(LPCSTR name,const D3DXIMAGE_INFO& info,const u8* data,u32 length,
    int quality,u32& block,u32& residentWidth,u32& residentHeight,u32& dropped)
{
    if (info.ResourceType != D3DRTYPE_TEXTURE || info.MipLevels < 2 ||
        info.MipLevels > 13 || (info.Width < 256 && info.Height < 256) ||
        info.Width > 4096 || info.Height > 4096) return 0;
    u32 wanted=requested_mips(name,quality);
    if (!wanted && (info.Width>=512 || info.Height>=512)) wanted=1;
    if (!wanted) return 0;
    if (!memcmp(data+84,"DXT1",4)) block=8;
    else if (!memcmp(data+84,"DXT3",4) || !memcmp(data+84,"DXT5",4)) block=16;
    else return 0;
    u32 width=info.Width, height=info.Height, bytes=128, skipped=0;
    for (u32 i=0; i<info.MipLevels; ++i) {
        const u32 level=dxt_level_bytes(width,height,block);
        if (level > length-bytes) return 0;
        bytes += level;
        width = width>1 ? width/2 : 1;
        height = height>1 ? height/2 : 1;
        if (i<wanted && i+1<info.MipLevels && (width>=128 || height>=128)) {
            skipped=bytes-128;
            residentWidth=width;
            residentHeight=height;
            dropped=i+1;
        }
    }
    return bytes==length ? skipped : 0;
}

static HRESULT xr_r1_dds_info_xbox(const void* data, u32 size,
    D3DXIMAGE_INFO& info)
{
    if (!data || size < 128) return E_INVALIDARG;
    const u8* bytes = static_cast<const u8*>(data);
    if (bytes[0] != 'D' || bytes[1] != 'D' ||
        bytes[2] != 'S' || bytes[3] != ' ') return E_INVALIDARG;
    const HRESULT result = D3DXGetImageInfoFromFileInMemory(data, size, &info);
    if (FAILED(result)) return result;
    if (!info.Width || !info.Height || !info.MipLevels) return E_INVALIDARG;
    return S_OK;
}

static HRESULT stream_terrain(IDirect3DDevice9* device, LPCSTR path, LPCSTR name,
    IDirect3DTexture9*& texture, u32& bytes)
{
    using namespace xr_terrain_upload;
    const CLocatorAPI::file* desc=FS.exist(path);
    if (!desc || (desc->size_real!=128+blocks*blocks*8 && desc->size_real!=128+blocks*blocks*16))
        return S_FALSE;
    CStreamReader* file=FS.rs_open(NULL,path);
    if (!file) return S_FALSE; // Retain the ordinary reader for other archive layouts.
    BYTE header[128];
    unsigned size=0;
    if (file->length()>=sizeof(header)) {
        file->r(header,sizeof(header));
        size=block_size(header,file->length());
    }
    if (!size) {
        FS.r_close(file);
        return S_FALSE;
    }
    const D3DFORMAT format=size==8 ? D3DFMT_DXT1 : D3DFMT_DXT5;
    const unsigned band_bytes=blocks*size*band_rows;
    HRESULT hr=device->CreateTexture(extent,extent,1,0,format,D3DPOOL_DEFAULT,&texture,NULL);
    if (SUCCEEDED(hr) && !texture) hr=E_OUTOFMEMORY;
    BYTE* scratch=NULL;
    if (SUCCEEDED(hr)) {
        scratch=xr_alloc<BYTE>(band_bytes);
        if (!scratch) hr=E_OUTOFMEMORY;
    }
    if (SUCCEEDED(hr)) {
        D3DLOCKED_RECT lock;
        hr=texture->LockRect(0,&lock,NULL,0);
        if (SUCCEEDED(hr)) {
            if (!lock.pBits) hr=E_FAIL;
            for (unsigned y=0; SUCCEEDED(hr) && y<blocks; y+=band_rows) {
                file->r(scratch,band_bytes);
                tile_band(lock.pBits,y,scratch,size);
            }
            const HRESULT unlocked=texture->UnlockRect(0);
            if (SUCCEEDED(hr)) hr=unlocked;
        }
    }
    if (scratch) xr_free(scratch);
    const unsigned length=file->length();
    FS.r_close(file);
    if (FAILED(hr) && texture) { texture->Release(); texture=NULL; }
    if (SUCCEEDED(hr)) bytes=length;
    Msg("R1_TERRAIN_STREAM name=%s size=%ux%u dxt=%u payload=%u scratch=%u hr=%08x",
        name,extent,extent,size==8?1:5,length-128,band_bytes,unsigned(hr));
    return hr;
}

static unsigned available_texture_memory()
{
    MEMORYSTATUS memory = { sizeof(MEMORYSTATUS) };
    GlobalMemoryStatus(&memory);
    return unsigned(memory.dwAvailPhys);
}

// Let the XDK perform its native edge-block conversion on the small mip tail.
// An aligned 4x4 (or 4x8 / 8x4) base retains the original DDS block layout.
static HRESULT load_map_tail(IDirect3DDevice9* device, IDirect3DTexture9* destination,
    DdsStreamInput* file, const BYTE* header, unsigned level, unsigned levels,
    unsigned width, unsigned height, unsigned block)
{
    BYTE dds[256];
    const unsigned remaining=file->length()-file->tell();
    if (remaining>sizeof(dds)-128) return E_FAIL;
    memcpy(dds,header,128);
    write_dds_u32(dds+12,height);
    write_dds_u32(dds+16,width);
    write_dds_u32(dds+20,dxt_level_bytes(width,height,block));
    write_dds_u32(dds+28,levels);
    dds_timing::read(file,dds+128,remaining);
    IDirect3DTexture9* tail=NULL;
    HRESULT hr;
    {
        dds_timing::Scope cost(dds_timing::SurfaceCreate);
        hr=xr_r1_load_dds_xbox(device,dds,128+remaining,&tail,NULL);
    }
    if (FAILED(hr)) return hr;
    if (!tail) return E_FAIL;
    if (tail->GetLevelCount()!=levels) hr=E_FAIL;
    for (unsigned i=0;SUCCEEDED(hr) && i<levels;++i) {
        D3DLOCKED_RECT src,dst;
        hr=tail->LockRect(i,&src,NULL,D3DLOCK_READONLY);
        if (FAILED(hr)) break;
        hr=destination->LockRect(level+i,&dst,NULL,0);
        if (SUCCEEDED(hr)) {
            const unsigned pitch=((width+3)/4)*block;
            if (!src.pBits || !dst.pBits || src.Pitch<int(pitch) || dst.Pitch<int(pitch)) hr=E_FAIL;
            else for (unsigned y=0;y<(height+3)/4;++y)
                memcpy(static_cast<BYTE*>(dst.pBits)+y*dst.Pitch,
                    static_cast<const BYTE*>(src.pBits)+y*src.Pitch,pitch);
            const HRESULT unlock=destination->UnlockRect(level+i);
            if (SUCCEEDED(hr)) hr=unlock;
        }
        const HRESULT unlock=tail->UnlockRect(i);
        if (SUCCEEDED(hr)) hr=unlock;
        width=width>1?width/2:1;
        height=height>1?height/2:1;
    }
    tail->Release();
    return hr;
}

// Stream qualifying DDS images with a bounded staging band. Map callers keep
// the full mip chain. Material callers may skip complete authored top levels.
static HRESULT stream_dds_mips(IDirect3DDevice9* device, LPCSTR path, LPCSTR name,
    IDirect3DTexture9*& texture, u32& source_bytes, bool mapImage, int quality,
    dds_fallback_trace::Reason& reject, const u8* warmed, u32 warm_size, int levelCap=0)
{
    using xr_terrain_upload::le32;
    const unsigned before_open = available_texture_memory();
    DdsStreamInput input;
    DdsStreamInput* file = &input;
    BYTE header[128];
    compact_tail::ArchiveReader exact;
    bool range = false;
    if (compact_tail::mode && !mapImage && !warmed && compact_dds_enabled() && !compact_dds_verify()) {
        {
            dds_timing::Scope cost(dds_timing::StreamOpen);
            exact.open(path);
        }
        if (exact.active()) {
            dds_timing::Scope cost(dds_timing::StreamRead,sizeof(header));
            range = exact.read(0,header,sizeof(header));
            if (range) ++compact_tail::totals[compact_tail::Headers];
            else {
                ++compact_tail::totals[compact_tail::Stock];
                exact.close();
            }
        }
    }
    bool opened;
    if (range) opened = true;
    else if (warmed) {
        opened = input.open(path,warmed,warm_size);
        ++r1_dds_ahead::totals.stream_hits;
    } else {
        dds_timing::Scope cost(dds_timing::StreamOpen);
        opened = input.open(path,NULL,0);
    }
    if (!opened) {
        reject = dds_fallback_trace::Open;
        return S_FALSE;
    }
    const unsigned length = range ? exact.length() : file->length();
    if (length < sizeof(header)) {
        reject = dds_fallback_trace::Header;
        file->close();
        return S_FALSE;
    }
    if (!range) dds_timing::read(file,header,sizeof(header));
    const unsigned height=le32(header+12), width=le32(header+16), levels=le32(header+28);
    const unsigned block=!memcmp(header+84,"DXT5",4) ? 16 : !memcmp(header+84,"DXT1",4) ? 8 : 0;
    if (memcmp(header,"DDS ",4) || le32(header+4)!=124 || le32(header+8)!=0xa1007 ||
        !width || !height || width>2048 || height>2048 || (width&(width-1)) || (height&(height-1)) ||
        width<4 || height<4 || width>2*height || height>2*width ||
        le32(header+24) || le32(header+76)!=32 || le32(header+80)!=4 || !block ||
        le32(header+108)!=0x401008 || le32(header+112) ||
        le32(header+20)!=dxt_level_bytes(width,height,block)) {
        reject = dds_fallback_trace::Header;
        file->close();
        return S_FALSE;
    }
    unsigned expected=sizeof(header), count=0;
    for (unsigned sw=width,sh=height;;sw=sw>1?sw/2:1,sh=sh>1?sh/2:1) {
        expected+=dxt_level_bytes(sw,sh,block);
        ++count;
        if (sw==1 && sh==1) break;
    }
    if (count!=levels || expected!=length) {
        reject = dds_fallback_trace::Layout;
        file->close();
        return S_FALSE;
    }

    u32 residentWidth=width, residentHeight=height, dropped=0, mipBlock=0, skipped=0;
    // The PDA may keep textures for every visited map. Keep the active map
    // and global overview at their original resolution, including the minimap.
    const bool pda_pressure=mapImage && strstr(Core.Params,"-xbox_pda_pressure_maps") &&
        (before_open<=32u*1024*1024 || strstr(Core.Params,"-xbox_pda_test_pressure"));
    const int ui_cap=levelCap>0 ? levelCap : xr_ui_texture_rule(name,false);
    if(mapImage && ui_cap>0) {
        while(dropped+1<levels && (residentWidth>unsigned(ui_cap) || residentHeight>unsigned(ui_cap))) {
            skipped+=dxt_level_bytes(residentWidth,residentHeight,block);
            residentWidth=_max(1u,residentWidth/2); residentHeight=_max(1u,residentHeight/2); ++dropped;
        }
        if(!range) dds_timing::seek(file,sizeof(header)+skipped);
    }
    const u32 map_max=pda_pressure?256:512;
    if (mapImage && ui_cap<0 && levels>1 && (width>map_max || height>map_max) && g_pGameLevel && pGameIni &&
        !strstr(Core.Params,"-xbox_pda_full_probe")) {
        LPCSTR active = *g_pGameLevel->name();
        if (active && pGameIni->line_exist(active,"texture") &&
            pGameIni->line_exist("global_map","texture") &&
            _stricmp(name,pGameIni->r_string(active,"texture")) &&
            _stricmp(name,pGameIni->r_string("global_map","texture")) &&
            pGameIni->section_exist("level_maps_single")) {
            const CInifile::Sect& maps=pGameIni->r_section("level_maps_single");
            for (CInifile::SectCIt it=maps.Data.begin(); it!=maps.Data.end(); ++it) {
                string256 section;
                LPCSTR key=*it->first;
                if (!key || strlen(key)>=sizeof(section)) continue;
                strcpy_s(section,key);
                xr_strlwr(section);
                if (pGameIni->line_exist(section,"texture") &&
                    !_stricmp(name,pGameIni->r_string(section,"texture"))) {
                    do {
                        skipped+=dxt_level_bytes(residentWidth,residentHeight,block);
                        residentWidth=_max(1u,residentWidth/2);
                        residentHeight=_max(1u,residentHeight/2);
                        ++dropped;
                    } while (pda_pressure && dropped+1<levels && (residentWidth>map_max || residentHeight>map_max));
                    if (!range) dds_timing::seek(file,sizeof(header)+skipped);
                    break;
                }
            }
        }
    }
    if (!mapImage) {
        D3DXIMAGE_INFO info = {};
        info.Width=width;
        info.Height=height;
        info.MipLevels=levels;
        info.ResourceType=D3DRTYPE_TEXTURE;
        skipped=preview_mip_bytes(name,info,header,length,quality,mipBlock,residentWidth,residentHeight,dropped);
        if (!range) dds_timing::seek(file,sizeof(header)+skipped);
    }
    const unsigned residentLevels=levels-dropped;
    IDirect3DTexture9* compact=NULL;
    const unsigned compact_limit=32u*1024;
    if (!mapImage && dropped && length-skipped<=compact_limit && compact_dds_enabled()) {
        if (upload_compact_dds(device,file,header,residentWidth,residentHeight,residentLevels,block,compact,
            range ? &exact : NULL,path,sizeof(header)+skipped)) {
            if (!compact_dds_verify()) {
                if (range) {
                    ++compact_tail::totals[compact_tail::Uploaded];
                    // Source is at least 128 KiB and the retained tail at most 32 KiB.
                    // The original stream fills 64 KiB before seeking to this tail.
                    compact_tail::totals[compact_tail::Saved] += 64u*1024u-sizeof(header);
                }
                file->close();
                texture=compact;
                source_bytes=length-skipped;
                Msg("R1_DDS_COMPACT name=%s width=%u height=%u mips=%u bytes=%u",
                    name,residentWidth,residentHeight,residentLevels,source_bytes);
                return S_OK;
            }
        } else {
            Msg("R1_DDS_COMPACT_FALLBACK name=%s",name);
        }
        if (!range) dds_timing::seek(file,sizeof(header)+skipped);
    }
    if (range) {
        ++compact_tail::totals[compact_tail::Stock];
        exact.close();
        {
            dds_timing::Scope cost(dds_timing::StreamOpen);
            opened = input.open(path,NULL,0);
        }
        if (!opened || file->length()!=length) {
            reject = dds_fallback_trace::Open;
            return S_FALSE;
        }
        dds_timing::seek(file,sizeof(header)+skipped);
    }
    // One full DXT block row always fits, even for a 2048-wide image.
    BYTE scratch[8192];
    const D3DFORMAT format=block==16 ? D3DFMT_LIN_DXT5 : D3DFMT_LIN_DXT1;
    const unsigned before_create=available_texture_memory();
    HRESULT hr;
    {
        dds_timing::Scope cost(dds_timing::SurfaceCreate);
        hr=device->CreateTexture(residentWidth,residentHeight,residentLevels,0,format,D3DPOOL_DEFAULT,&texture,NULL);
    }
    if (SUCCEEDED(hr) && !texture) hr=E_OUTOFMEMORY;
    const unsigned after_create=available_texture_memory();
    unsigned w=residentWidth,h=residentHeight;
    for (unsigned level=0; SUCCEEDED(hr) && level<residentLevels; ++level) {
        if (w==4 || h==4) {
            dds_timing::Scope cost(dds_timing::TailConversion);
            hr=load_map_tail(device,texture,file,header,level,residentLevels-level,w,h,block);
            break;
        }
        D3DLOCKED_RECT lock;
        {
            dds_timing::Scope cost(dds_timing::SurfaceLock);
            hr=texture->LockRect(level,&lock,NULL,0);
        }
        if (FAILED(hr)) break;
        if (!lock.pBits) hr=E_FAIL;
        const unsigned pitch=((w+3)/4)*block, rows=(h+3)/4;
        // D3DX loads these PC DDS images in the Xbox linear DXT format.
        // LockRect returns the actual pitch, including padding on tiny mips.
        if (lock.Pitch < int(pitch)) hr=E_FAIL;
        for (unsigned y=0; SUCCEEDED(hr) && y<rows;) {
            unsigned band=sizeof(scratch)/pitch;
            if (band>rows-y) band=rows-y;
            dds_timing::read(file,scratch,band*pitch);
            for (unsigned row=0;row<band;++row) {
                const BYTE* src=scratch+row*pitch;
                BYTE* dst=static_cast<BYTE*>(lock.pBits)+(y+row)*lock.Pitch;
                for (unsigned i=0;i<pitch;i+=2) {
                    dst[i]=src[i+1]; dst[i+1]=src[i];
                }
            }
            y+=band;
        }
        HRESULT unlock;
        {
            dds_timing::Scope cost(dds_timing::SurfaceLock);
            unlock=texture->UnlockRect(level);
        }
        if (SUCCEEDED(hr)) hr=unlock;
        w=w>1?w/2:1; h=h>1?h/2:1;
    }
    file->close();
    if (compact) {
        const bool same=SUCCEEDED(hr) &&
            validate_compact_dds(texture,compact,residentWidth,residentHeight,residentLevels,block);
        Msg("R1_DDS_COMPACT_COMPARE name=%s same=%u width=%u height=%u mips=%u bytes=%u",
            name,unsigned(same),residentWidth,residentHeight,residentLevels,length-skipped);
        compact->Release();
    }
    if (FAILED(hr) && texture) { texture->Release(); texture=NULL; }
    if (SUCCEEDED(hr)) source_bytes=length-skipped;
    if (!mapImage) {
        if (FAILED(hr) || skipped)
            Msg("R1_ALIFE_DDS_STREAM name=%s source=%ux%u resident=%ux%u levels=%u bytes=%u scratch=%u available=%u hr=%08x",
                name,width,height,residentWidth,residentHeight,residentLevels,length-skipped,
                unsigned(sizeof(scratch)),available_texture_memory(),unsigned(hr));
        return hr;
    }
    Msg("R1_MAP_STREAM name=%s width=%u height=%u levels=%u bytes=%u scratch=%u before_open=%u before_create=%u after_create=%u after_close=%u hr=%08x source=%ux%u dropped=%u",
        name,residentWidth,residentHeight,residentLevels,length-skipped,unsigned(sizeof(scratch)),before_open,before_create,after_create,available_texture_memory(),unsigned(hr),width,height,dropped);
    return hr;
}

extern "C" void xr_pda_page_mark(const char*,const char*);
extern "C" bool xr_pda_page_texture(const char*);
struct PdaDdsTrace {
    const char* name;
    PdaDdsTrace(const char* path):name(xr_pda_page_texture(path)?path:NULL) {
        if (name) xr_pda_page_mark("dds_before",name);
    }
    ~PdaDdsTrace() { if (name) xr_pda_page_mark("dds_after",name); }
};

static IDirect3DBaseTexture9* load_named_dds(
    IDirect3DDevice9* device, LPCSTR name, u32& source_bytes, int quality, IDirect3DBaseTexture9* current)
{
    PdaDdsTrace page_trace(name);
    source_bytes = 0;
    if (!device) return NULL;
    string_path normalized, path;
    if (!resolve_dds(name,normalized,path)) return NULL;
    r1_dds_ahead::Lease warmed(r1_dds_ahead::thread ? FS.exist(path) : NULL);
    const bool use_warmed = warmed.verify(path);
    const u8* warm_bytes = use_warmed ? warmed.bytes() : NULL;
    const u32 warm_size = use_warmed ? warmed.length() : 0;

    using namespace dds_fallback_trace;
    Reason reject = Ineligible;
    if ((strstr(Core.Params,"-session_preview_cycle") || strstr(Core.Params,"-session_alife_new")) &&
        (!_strnicmp(normalized,"terrain\\",8) || !_strnicmp(normalized,"terrain/",8))) {
        IDirect3DTexture9* terrain=NULL;
        const HRESULT streamed=stream_terrain(device,path,normalized,terrain,source_bytes);
        if (streamed!=S_FALSE) return terrain;
        reject = Terrain;
    }
    const int levelCap=xr_level_texture_cap(normalized,path);
    if(levelCap>0) {
        // The first upload already used this fixed cap. The adaptive material
        // promotion path signals "keep the existing surface" with NULL.
        if(current) return NULL;
        IDirect3DTexture9* limited=NULL;
        if(stream_dds_mips(device,path,normalized,limited,source_bytes,true,0,reject,warm_bytes,warm_size,levelCap)!=S_FALSE)
            return limited;
        Msg("! R1_LEVEL_MIP unsupported DDS %s; using original",normalized);
    }
    int ui_cap=xr_ui_texture_rule(normalized,true);
    if(ui_cap>0) {
        IDirect3DTexture9* reduced=NULL;
        if(stream_dds_mips(device,path,normalized,reduced,source_bytes,true,0,reject,warm_bytes,warm_size)!=S_FALSE)
            return reduced;
    }
    if ((strstr(Core.Params,"-session_preview_cycle") || strstr(Core.Params,"-session_alife_new")) &&
        (!_strnicmp(normalized,"map\\",4) || !_strnicmp(normalized,"map/",4))) {
        IDirect3DTexture9* map=NULL;
        if (stream_dds_mips(device,path,normalized,map,source_bytes,true,0,reject,warm_bytes,warm_size)!=S_FALSE) return map;
    }
    const bool alife=strstr(Core.Params,"-session_alife_new")!=NULL;
    const bool extra=alife && alife_mip_material(normalized);
    const bool world=xr_is_world_material(normalized);
    // On an already constrained Xbox, leave enough RAM for Lua and live
    // objects. Retain the authored tail and the existing 128-texel floor.
    if (alife && !current && (extra || (world && xr_auto_texture_lod)) &&
        quality>=4 && available_texture_memory()<64u*1024*1024)
        quality=6;
    const CLocatorAPI::file* member=(alife && !current && (extra || (world && xr_auto_texture_lod))) ? FS.exist(path) : NULL;
    if (member && member->size_real < 128u*1024 && reject == Ineligible)
        reject = Small;
    if (member && member->size_real>=128u*1024) {
        IDirect3DTexture9* streamed=NULL;
        if (stream_dds_mips(device,path,normalized,streamed,source_bytes,false,quality,reject,warm_bytes,warm_size)!=S_FALSE) return streamed;
    }
    const bool trace_map = strstr(Core.Params,"-session_preview_cycle") &&
        (!_stricmp(normalized,"map\\map_military") || !_stricmp(normalized,"map/map_military"));
    const unsigned before_open = trace_map ? available_texture_memory() : 0;
    IReader warmed_reader(const_cast<u8*>(warm_bytes),warm_size);
    IReader* reader = NULL;
    const u64 trace = enabled && GetCurrentThreadId() == xr_archive_audio_thread ?
        dds_timing::dds_scope_start() : 0;
    if (trace)
        dds_open_breakdown::xr_dds_open_begin();
    u64 elapsed = 0;
    if (use_warmed) {
        reader = &warmed_reader;
        ++r1_dds_ahead::totals.full_hits;
        if (trace) elapsed = capture_texture_tick() - trace;
    } else {
        dds_timing::Scope cost(dds_timing::FallbackRead);
        reader = FS.r_open(path);
        if (trace)
            elapsed = capture_texture_tick() - trace;
    }
    if (trace) {
        dds_open_breakdown::Cost phases;
        dds_open_breakdown::xr_dds_open_finish(&phases);
        add(normalized, path, elapsed, reject, reader != NULL, phases);
    }
    if (!reader) return NULL;
    u32 length = reader->length();
    D3DXIMAGE_INFO info;
    HRESULT result = xr_r1_dds_info_xbox(reader->pointer(), length, info);
    IDirect3DBaseTexture9* texture = NULL;
    if(current && (FAILED(result) || info.ResourceType!=D3DRTYPE_TEXTURE)){if (!use_warmed) FS.r_close(reader);return NULL;}
    if (SUCCEEDED(result) && info.ResourceType == D3DRTYPE_TEXTURE) {
        IDirect3DTexture9* surface = NULL;
        const u8* data = static_cast<const u8*>(reader->pointer());
        u32 block=0,w=info.Width,h=info.Height,dropped=0;
        const u32 skip = extra || ((xr_auto_texture_lod || strstr(Core.Params,"-session_preview_cycle")) && world)
            ? preview_mip_bytes(normalized,info,data,length,quality,block,w,h,dropped) : 0;
        if(current){
            D3DSURFACE_DESC old;
            if(!skip || FAILED(static_cast<IDirect3DTexture9*>(current)->GetLevelDesc(0,&old)) ||
               (old.Width>=w && old.Height>=h)){if (!use_warmed) FS.r_close(reader);return NULL;}
        }
        u8* reduced=NULL;
        if (skip) {
            length -= skip;
            reduced=xr_alloc<u8>(length);
            if (!reduced) {
                if (!use_warmed) FS.r_close(reader);
                if(!current) Debug.fatal(DEBUG_INFO,"R1_WORLD_MIP_FAILED name=%s reason=allocation bytes=%u",name,length);
                return NULL;
            }
            memcpy(reduced,data,128);
            memcpy(reduced+128,data+128+skip,length-128);
            write_dds_u32(reduced+12,h);
            write_dds_u32(reduced+16,w);
            write_dds_u32(reduced+20,dxt_level_bytes(w,h,block));
            write_dds_u32(reduced+28,info.MipLevels-dropped);
            if (!use_warmed) FS.r_close(reader);
            data=reduced;
        }
        const unsigned before_upload = trace_map ? available_texture_memory() : 0;
        {
            dds_timing::Scope cost(dds_timing::FallbackUpload,length);
            bool resized=false;
            if(ui_cap>0 && info.MipLevels<=1 && (info.Width>u32(ui_cap) || info.Height>u32(ui_cap))) {
                u32 sw=info.Width,sh=info.Height,nw=sw,nh=sh;
                while(nw>u32(ui_cap) || nh>u32(ui_cap)){nw=_max(1u,nw/2); nh=_max(1u,nh/2);}
                result=D3DXCreateTextureFromFileInMemoryEx(device,data,length,nw,nh,1,0,info.Format,D3DPOOL_DEFAULT,
                    D3DX_FILTER_BOX,D3DX_FILTER_NONE,0,NULL,NULL,&surface);
                D3DSURFACE_DESC actual;
                resized=SUCCEEDED(result) && surface && SUCCEEDED(surface->GetLevelDesc(0,&actual))
                    && actual.Width==nw && actual.Height==nh && actual.Format==info.Format;
                Msg("UI_RESAMPLE name=%s requested=%ux%u source=%ux%u hr=%08x accepted=%u",normalized,nw,nh,sw,sh,unsigned(result),unsigned(resized));
                if(resized) {
                    xr_ui_authored_dimensions(normalized,sw,sh,true);
                    length=128+dxt_level_bytes(nw,nh,info.Format==D3DFMT_DXT1?8:16);
                } else if(surface){surface->Release();surface=NULL;}
            }
            if(!resized) result = xr_r1_load_dds_xbox(device, data, length, &surface, NULL);
        }
        if (trace_map) {
            const unsigned after_upload = available_texture_memory();
            Msg("R1_MAP_UPLOAD name=%s width=%u height=%u levels=%u bytes=%u before_open=%u before_upload=%u after_upload=%u hr=%08x",
                normalized,w,h,info.MipLevels-dropped,length,before_open,before_upload,after_upload,unsigned(result));
        }
        if (result==E_OUTOFMEMORY) {
            MEMORYSTATUS memory={sizeof(MEMORYSTATUS)};
            GlobalMemoryStatus(&memory);
            Msg("R1_DDS_OUT_OF_MEMORY name=%s resident=%ux%u payload=%u available=%u texture_lod=%d",
                name,skip?w:info.Width,skip?h:info.Height,length,unsigned(memory.dwAvailPhys),psTextureLOD);
        }
        if (reduced) xr_free(reduced);
        if (skip) {
            D3DSURFACE_DESC desc;
            if (FAILED(result) || !surface || FAILED(surface->GetLevelDesc(0,&desc)) ||
                desc.Width != w || desc.Height != h ||
                surface->GetLevelCount() != info.MipLevels-dropped) {
                if (surface) surface->Release();
                if(!current) Debug.fatal(DEBUG_INFO,"R1_WORLD_MIP_FAILED name=%s reason=upload_or_layout hr=%08x",name,unsigned(result));
                return NULL;
            }
            static bool logged=false;
            if (!logged) {
                Msg("R1_WORLD_MIP name=%s source=%ux%u resident=%ux%u levels=%u texture_lod=%d",
                    name,info.Width,info.Height,desc.Width,desc.Height,surface->GetLevelCount(),quality);
                logged=true;
            }
        }
        texture = surface;
    } else if (SUCCEEDED(result) &&
        info.ResourceType == D3DRTYPE_CUBETEXTURE) {
        IDirect3DCubeTexture9* surface = NULL;
        result = xr_r1_load_dds_cube_xbox(device, reader->pointer(), length,
            &surface, NULL);
        texture = surface;
    } else if (SUCCEEDED(result)) result = E_INVALIDARG;
    if (reader) if (!use_warmed) FS.r_close(reader);
    if (trace_map) Msg("R1_MAP_READER_CLOSED available=%u hr=%08x",available_texture_memory(),unsigned(result));
    if (FAILED(result) || !texture) return NULL;
    source_bytes = length;
    return texture;
}
IDirect3DBaseTexture9* xr_r1_load_named_dds_xbox(IDirect3DDevice9* device,LPCSTR name,u32& bytes)
{
    const bool prof=name && (!_strnicmp(name,"pfx\\",4) || !_strnicmp(name,"pfx/",4));
    LARGE_INTEGER before,after,hz;
    if(prof) QueryPerformanceCounter(&before);
    IDirect3DBaseTexture9* result=load_named_dds(device,name,bytes,xr_auto_texture_lod ? 4 : psTextureLOD,NULL);
    if(prof) {
        QueryPerformanceCounter(&after); QueryPerformanceFrequency(&hz);
        Msg("PFX_UPLOAD name=%s kb=%u ready=%u us=%I64d",name,bytes/1024,result?1:0,(after.QuadPart-before.QuadPart)*1000000/hz.QuadPart);
    }
    return result;
}
IDirect3DBaseTexture9* xr_try_world_lod(IDirect3DDevice9* device,LPCSTR name,int quality,IDirect3DBaseTexture9* current,u32& bytes)
{
    return load_named_dds(device,name,bytes,quality,current);
}
unsigned xr_world_lod_cost(LPCSTR name,int quality,unsigned& scratch)
{
    scratch=0;
    if(!xr_is_world_material(name) || requested_mips(name,quality)>=2) return 0;
    string_path path;
    if (!(FS.path_exist("$level$") && FS.exist(path,"$level$",name,".dds")) &&
        !(FS.path_exist("$game_saves$") && FS.exist(path,"$game_saves$",name,".dds")) &&
        !FS.exist(path,"$game_textures$",name,".dds")) return 0;
    const CLocatorAPI::file* item=FS.exist(path);
    if(!item || item->size_real<32768 || item->size_real>64u*1024*1024) return 0;
    scratch=item->size_real*2;
    // One additional authored mip and device allocation rounding.
    return item->size_real/4+8192;
}


HRESULT xr_r1_load_dds_xbox(IDirect3DDevice9* device, const void* data,
    u32 size, IDirect3DTexture9** texture, D3DXIMAGE_INFO* image)
{
    if (!texture) return E_INVALIDARG;
    *texture = NULL;
    if (!device) return E_INVALIDARG;
    D3DXIMAGE_INFO info;
    HRESULT result = xr_r1_dds_info_xbox(data, size, info);
    if (FAILED(result)) return result;
    if (info.ResourceType != D3DRTYPE_TEXTURE) return E_INVALIDARG;

    result = D3DXCreateTextureFromFileInMemoryEx(device, data, size,
        info.Width, info.Height, info.MipLevels, 0, info.Format,
        D3DPOOL_DEFAULT, D3DX_FILTER_NONE, D3DX_FILTER_NONE,
        0, NULL, NULL, texture);
    if (FAILED(result)) {
        if (*texture) {
            (*texture)->Release();
            *texture = NULL;
        }
        return result;
    }
    if (image) *image = info;
    return result;
}

HRESULT xr_r1_load_dds_cube_xbox(IDirect3DDevice9* device, const void* data,
    u32 size, IDirect3DCubeTexture9** texture, D3DXIMAGE_INFO* image)
{
    if (!texture) return E_INVALIDARG;
    *texture = NULL;
    if (!device || size > 16 * 1024 * 1024) return E_INVALIDARG;
    D3DXIMAGE_INFO info;
    HRESULT result = xr_r1_dds_info_xbox(data, size, info);
    if (FAILED(result)) return result;
    if (info.ResourceType != D3DRTYPE_CUBETEXTURE ||
        info.Width != info.Height || info.Width > 2048 ||
        info.MipLevels > 12) return E_INVALIDARG;
    const u8* bytes = static_cast<const u8*>(data);
    const u32 caps2 = u32(bytes[112]) | (u32(bytes[113]) << 8) |
        (u32(bytes[114]) << 16) | (u32(bytes[115]) << 24);
    if ((caps2 & 0x0000FE00) != 0x0000FE00) return E_INVALIDARG;
    result = D3DXCreateCubeTextureFromFileInMemoryEx(device, data, size,
        info.Width, info.MipLevels, 0, info.Format, D3DPOOL_DEFAULT,
        D3DX_FILTER_NONE, D3DX_FILTER_NONE, 0, NULL, NULL, texture);
    if (FAILED(result)) {
        if (*texture) { (*texture)->Release(); *texture = NULL; }
        return result;
    }
    if (image) *image = info;
    return result;
}
#endif
