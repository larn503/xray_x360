#include "stdafx.h"
#include "original_material_library_xbox.h"
#include "../blenders/blender_description_le.h"
#include "../../xrCore/xr_chunk_header.h"
#include "BlenderDefault.h"
#include "Blender_default_aref.h"
#include "Blender_Vertex.h"
#include "../xrRender/Blender_Screen_SET.h"

#if defined(_XBOX) && defined(XR_R1_STATIC_SCENE)
namespace {
    struct chunk_span { unsigned id, offset, size; };
    bool spans(IReader& reader, xr_vector<chunk_span>& result, bool consecutive) {
        reader.rewind();
        const u8* bytes=static_cast<const u8*>(reader.pointer());
        unsigned at=0;
        while (at<reader.length()) {
            xr_chunk_header header;
            if (result.size()==4096 || !xr_decode_chunk_header(bytes+at,reader.length()-at,&header) ||
                (header.raw_id&CFS_CompressMark) || (consecutive && header.raw_id!=result.size())) return false;
            for (unsigned i=0;i<result.size();++i) if (result[i].id==header.raw_id) return false;
            chunk_span span={header.raw_id,at+8,header.size};result.push_back(span);
            at+=8+header.size;
        }
        return true;
    }
    int family(const xr_blender_description_fields& desc) {
        const CLASS_ID cls=(CLASS_ID(desc.class_high)<<32)|desc.class_low;
        if (cls==B_DEFAULT && desc.version==0) return 0;
        if (cls==B_DEFAULT_AREF && desc.version==1) return 1;
        if (cls==B_VERT && desc.version==0) return 2;
        if (cls==B_SCREEN_SET && desc.version==4) return 3;
        return -1;
    }
    IBlender* create(int kind) {
        switch(kind) {
        case 0:return xr_new<CBlender_default>();
        case 1:return xr_new<CBlender_default_aref>();
        case 2:return xr_new<CBlender_Vertex>();
        case 3:return xr_new<CBlender_Screen_SET>();
        default:return NULL;
        }
    }
    void hash_byte(unsigned& hash,unsigned value) { hash=(hash^u8(value))*16777619u; }
    void hash_word(unsigned& hash,unsigned value) {
        for (unsigned i=0;i<4;++i) hash_byte(hash,value>>(8*i));
    }
    // Canonical property digest excludes labels, token-option captions/count
    // and padding. Save() upgrades S_SET's editor option count; selected ID
    // and every actual material parameter must survive genuine Load()/Save().
    bool properties(IReader& reader,int kind,bool native,unsigned& hash) {
        static const unsigned types[]={0,4,6,0,3,1,4,6,7,6,4,6,6,6,6};
        const unsigned count=kind==3?13u:(kind==1?8u:6u);
        hash=2166136261u;
        for (unsigned i=0;i<count;++i) {
            unsigned type=types[kind==3 && i>=6?i+2:i];
            unsigned size=type==0?0:(type==4?12:(type==6?4:(type==7?8:64)));
            u8 data[64];
            if (!native) {
                if (!xr_read_property_le(reader,type,data,size)) return false;
            } else {
                if (reader.elapsed()<5) return false;
                unsigned actual;reader.r(&actual,4);
                if (actual!=type) return false;
                bool ended=false;
                for (unsigned n=0;n<256 && reader.elapsed()>0;++n) { u8 ch;reader.r(&ch,1);if (!ch) { ended=true;break; } }
                if (!ended || reader.elapsed()<int(size)) return false;
                if (size) reader.r(data,size);
                if (type==7) {
                    unsigned items;memcpy(&items,data+4,4);
                    if (items>1024 || items>unsigned(reader.elapsed())/68) return false;
                    reader.advance(items*68);
                }
            }
            hash_word(hash,type);
            if (type==1 || type==3) {
                const u8* end=static_cast<const u8*>(memchr(data,0,64));
                if (!end || (type==1 && strcmp(reinterpret_cast<char*>(data),"$null"))) return false;
                for (const u8* p=data;p<=end;++p) hash_byte(hash,*p);
            } else {
                const unsigned words=type==7?1:size/4;
                for (unsigned n=0;n<words;++n) { unsigned value;memcpy(&value,data+4*n,4);hash_word(hash,value); }
            }
        }
        return reader.eof();
    }
}

xrOriginalMaterialStats::xrOriginalMaterialStats() : library_entries(0),required_entries(0),
    loaded_entries(0),semantic_hash(2166136261u),failure(NULL) { ZeroMemory(families,sizeof(families)); }

bool xr_r1_load_original_materials(CResourceManager& manager,IReader& library,
    const xr_vector<xr_r1_shader_name>& names,xrOriginalMaterialStats& stats)
{
    stats=xrOriginalMaterialStats();
    if (!manager._GetBlenders().empty()) { stats.failure="material_manager_not_empty";return false; }
    const unsigned start=library.tell();
    xr_vector<chunk_span> top,definitions;
    xr_vector<IBlender*> pending;
    xr_vector<shared_str> required;
    bool valid=false;
    do {
        if (!spans(library,top,false)) { stats.failure="library_chunks";break; }
        const chunk_span* body=NULL;
        for (unsigned i=0;i<top.size();++i) if (top[i].id==2) body=&top[i];
        if (!body) { stats.failure="library_blenders_missing";break; }
        IReader table(static_cast<u8*>(library.pointer())+body->offset,body->size);
        if (!spans(table,definitions,true)) { stats.failure="library_definition_chunks";break; }
        stats.library_entries=definitions.size();
        for (unsigned i=0;i<names.size();++i) if (!names[i].reserved) {
            bool found=false;
            for (unsigned j=0;j<required.size();++j) if (!stricmp(*required[j],names[i].shader)) found=true;
            if (!found) required.push_back(names[i].shader);
        }
        stats.required_entries=required.size();
        xr_vector<xr_blender_description_fields> descriptions(definitions.size());
        bool good=true;
        for (unsigned i=0;i<definitions.size();++i) {
            IReader record(static_cast<u8*>(table.pointer())+definitions[i].offset,definitions[i].size);
            if (!xr_read_blender_description_le(record,&descriptions[i])) { good=false;break; }
            for (unsigned j=0;j<i;++j) if (!stricmp(descriptions[i].name,descriptions[j].name)) good=false;
        }
        if (!good) { stats.failure="library_descriptions";break; }
        for (unsigned i=0;i<required.size();++i) {
            unsigned index=definitions.size();
            for (unsigned j=0;j<definitions.size();++j) if (!stricmp(*required[i],descriptions[j].name)) index=j;
            if (index==definitions.size()) { stats.failure="required_material_missing";good=false;break; }
            const int kind=family(descriptions[index]);
            if (kind<0) { stats.failure="required_material_class_or_version";good=false;break; }
            IReader record(static_cast<u8*>(table.pointer())+definitions[index].offset,definitions[index].size);
            record.seek(176);unsigned before=0;
            if (!properties(record,kind,false,before)) { stats.failure="required_material_properties";good=false;break; }
            record.rewind();IBlender* blender=create(kind);
            pending.push_back(blender);
            blender->Load(record,descriptions[index].version);
            if (!record.eof()) { stats.failure="material_load_consumption";good=false;break; }
            CMemoryWriter saved;blender->Save(saved);
            if (saved.size()<sizeof(CBlender_DESC)) { stats.failure="material_save_description";good=false;break; }
            IReader check(saved.pointer(),saved.size());check.seek(sizeof(CBlender_DESC));unsigned after=0;
            if (!properties(check,kind,true,after) || before!=after) { stats.failure="material_semantics";good=false;break; }
            hash_word(stats.semantic_hash,before);++stats.families[kind];
            Msg("R1_ORIGINAL_MATERIAL index=%u family=%u property_hash=%08x",i,unsigned(kind),before);
        }
        if (!good) break;
        for (unsigned i=0;i<pending.size();++i) manager.ED_UpdateBlender(pending[i]->getName(),pending[i]);
        stats.loaded_entries=pending.size();pending.clear();valid=true;
    } while(false);
    for (unsigned i=0;i<pending.size();++i) xr_delete(pending[i]);
    library.seek(start);
    return valid;
}

namespace {
bool navigation_material_capability(IReader& record)
{
    static const unsigned types[]={0,4,6,0,3,1,7,6,4,6,6,6,6};
    record.seek(176);
    for(u32 i=0;i<13;++i){
        const u32 type=types[i],size=type==0?0:type==4?12:type==7?8:(type==1||type==3)?64:4;
        u8 data[64];if(!xr_read_property_le(record,type,data,size))return false;
        if((i==4||i==5)&&strcmp((LPCSTR)data,"$null"))return false;
        if(i==6||i==11||i==12){u32 value;CopyMemory(&value,data,4);if(value)return false;}
    }
    return record.eof();
}
}
bool xr_r1_require_navigation_material(CResourceManager& manager,IReader& library,LPCSTR& error)
{
    error="navigation_library_position";if(library.tell()!=0)return false;
    xr_vector<chunk_span> top,definitions;IBlender* pending=NULL;bool valid=false;
    do {
        if(!spans(library,top,false)){error="navigation_library_chunks";break;}
        const chunk_span* body=NULL;for(u32 i=0;i<top.size();++i)if(top[i].id==2)body=&top[i];
        if(!body){error="navigation_library_definitions";break;}
        IReader table((u8*)library.pointer()+body->offset,body->size);
        if(!spans(table,definitions,true)){error="navigation_library_records";break;}
        xr_vector<xr_blender_description_fields> desc(definitions.size());bool good=true;u32 selected=definitions.size();
        for(u32 i=0;i<definitions.size();++i){
            IReader record((u8*)table.pointer()+definitions[i].offset,definitions[i].size);
            if(!xr_read_blender_description_le(record,&desc[i])){good=false;break;}
            for(u32 j=0;j<i;++j)if(!stricmp(desc[i].name,desc[j].name))good=false;
            if(!stricmp(desc[i].name,"debug\\ai_nodes"))selected=i;
        }
        if(!good||selected==definitions.size()||family(desc[selected])!=3){error="navigation_material_definition";break;}
        IReader record((u8*)table.pointer()+definitions[selected].offset,definitions[selected].size);record.seek(176);unsigned before=0;
        if(!properties(record,3,false,before)){error="navigation_material_properties";break;}
        if(!navigation_material_capability(record)){error="navigation_material_capability";break;}
        IBlender* existing=manager._FindBlender("debug\\ai_nodes");
        if(existing){
            const CLASS_ID cls=(CLASS_ID(desc[selected].class_high)<<32)|desc[selected].class_low;
            if(existing->getDescription().CLS!=cls){error="navigation_material_existing_class";break;}
            pending=NULL;
        }else{record.rewind();pending=create(3);pending->Load(record,desc[selected].version);if(!record.eof()){error="navigation_material_consumption";break;}}
        CMemoryWriter saved;(existing?existing:pending)->Save(saved);
        if(saved.size()<sizeof(CBlender_DESC)){error="navigation_material_saved_bounds";break;}
        IReader check(saved.pointer(),saved.size());check.seek(sizeof(CBlender_DESC));unsigned after=0;
        if(!properties(check,3,true,after)||before!=after){error="navigation_material_existing_or_loaded_semantics";break;}
        if(pending){manager.ED_UpdateBlender(pending->getName(),pending);pending=NULL;}
        error="ok";valid=true;
    }while(false);
    if(pending)xr_delete(pending);library.seek(0);return valid;
}

void xr_r1_release_original_materials(CResourceManager& manager)
{
    CResourceManager::map_Blender& blenders=manager._GetBlenders();
    for (CResourceManager::map_BlenderIt it=blenders.begin();it!=blenders.end();++it) {
        xr_free((char*&)it->first);xr_delete(it->second);
    }
    blenders.clear();
}
#endif
