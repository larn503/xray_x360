#pragma once
#include "skeleton_motion_reader.h"
#include "../xrCore/stream_reader.h"
#include "../xrCore/xr_loose_reader_policy.h"

namespace XrSkeletonMotions {
// External motion banks are resolved through the same level/mesh aliases as
// CKinematicsAnimated. Small files and compressed chunks retain the IReader path.
class ExternalBank {
    struct Range { u32 offset, size; };
    IReader* resident;
    CStreamReader* file;
    Range paramsRange, motionsRange;
    xr_vector<Range> chunks;
    xr_vector<u8> paramsBytes, recordBytes;
    Params checked;
    ExternalBank(const ExternalBank&);
    ExternalBank& operator=(const ExternalBank&);
public:
    ExternalBank(): resident(NULL), file(NULL) {}
    ~ExternalBank() {
        if(file)FS.r_close(file);
        if(resident)FS.r_close(resident);
    }
    bool streaming() const { return file!=NULL; }
    bool open(LPCSTR name,IReader*& model,LPCSTR& error) {
        string_path path;
        const CLocatorAPI::file* entry=FS.exist(path,"$level$",name);
        if(!entry)entry=FS.exist(path,"$game_meshes$",name);
        if(!entry)return fail(error,"external_motion_missing");
        if(entry->size_real>XrLooseReaderPolicy::limit(path))return fail(error,"external_motion_size");
        if(entry->size_real>XrLooseReaderPolicy::ordinary_bytes){
            file=FS.rs_open(NULL,path);
            if(!file)return fail(error,"external_motion_stream_open");
            BOOL packedParams=FALSE,packedMotions=FALSE;
            paramsRange.size=file->find_chunk(15,&packedParams);
            paramsRange.offset=file->tell();
            motionsRange.size=file->find_chunk(14,&packedMotions);
            motionsRange.offset=file->tell();
            if(!paramsRange.size||!motionsRange.size)return fail(error,"motion_required_chunk_missing");
            if(!packedParams&&!packedMotions)return true;
            FS.r_close(file);
            file=NULL;
        }
        model=resident=FS.r_open(path);
        return resident!=NULL || fail(error,"external_motion_reader_open");
    }
    bool prepare(LPCSTR const* bones,u32 boneCount,LPCSTR& error) {
        paramsBytes.resize(paramsRange.size);
        file->seek(paramsRange.offset);
        file->r(&paramsBytes[0],paramsRange.size);
        if(!params(&paramsBytes[0],paramsRange.size,bones,boneCount,checked,error))return false;

        const u32 count=u32(checked.definitions.size());
        Range empty={0,0};
        chunks.assign(count+1,empty);
        const u32 end=motionsRange.offset+motionsRange.size;
        file->seek(motionsRange.offset);
        while(file->tell()<end){
            const u32 remaining=end-file->tell();
            u8 bytes[8];
            if(remaining<sizeof(bytes))return fail(error,"motion_chunk_header");
            file->r(bytes,sizeof(bytes));
            xr_chunk_header header;
            if(!xr_decode_chunk_header(bytes,remaining,&header)||header.raw_id>count||
                !header.size||chunks[header.raw_id].size)return fail(error,"motion_chunk_bounds_or_id");
            Range& chunk=chunks[header.raw_id];
            chunk.offset=file->tell();
            chunk.size=header.size;
            file->advance(chunk.size);
        }
        for(u32 i=0;i<=count;++i)if(!chunks[i].size)return fail(error,"motion_chunk_missing");
        if(chunks[0].size!=4)return fail(error,"motion_chunk_count");
        u8 countBytes[4];
        file->seek(chunks[0].offset);
        file->r(countBytes,4);
        return xr_read_le32(countBytes)==count || fail(error,"motion_chunk_count");
    }
    IReader* params_reader() { return xr_new<IReader>(&paramsBytes[0],paramsRange.size); }
    u32 count() const { return u32(checked.definitions.size()); }
    bool read_record(u32 index,IReader& reader,LPCSTR& error){
        const Range& chunk=chunks[index+1];
        recordBytes.resize(chunk.size);
        file->seek(chunk.offset);
        file->r(&recordBytes[0],chunk.size);
        if(!validate_record(&recordBytes[0],chunk.size,checked,index,error))return false;
        reader=IReader(&recordBytes[0],chunk.size);
        return true;
    }
};
}
