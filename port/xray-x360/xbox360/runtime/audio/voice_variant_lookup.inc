#include "voice_variant_trace.h"
#include "voice_variant_catalog.h"

namespace {
    voice_variants::Counters frame_voice_counters;
    voice_variants::Counters total_voice_counters;

    u64 voice_variant_clock()
    {
        LARGE_INTEGER value;
        QueryPerformanceCounter(&value);
        return value.QuadPart;
    }

    void voice_variant_count(u64 voice_variants::Counters::* field,u64 amount=1)
    {
        frame_voice_counters.*field+=amount;
        total_voice_counters.*field+=amount;
    }

    bool voice_file_exists(LPCSTR name)
    {
        const u64 start=xr_asset_spawn_detail_begin();
        string_path file;
        const bool found=FS.exist(file,"$game_sounds$",name,".ogg")!=NULL;
        if (start) {
            voice_variant_count(&voice_variants::Counters::linear_ticks,voice_variant_clock()-start);
            voice_variant_count(&voice_variants::Counters::linear_probes);
            if (found) voice_variant_count(&voice_variants::Counters::linear_hits);
        }
        return found;
    }

    bool voice_catalog_mask(LPCSTR source,u32 count,bool* mask)
    {
        if (count>voice_variants::Limit || xr_strlen(source)>=252) return false;
        string_path path;
        FS.update_path(path,"$game_sounds$",source);
        char* separator=strrchr(path,'\\');
        if (!separator) return false;
        const char* stem=separator+1;
        const size_t length=xr_strlen(stem);
        if (!voice_variants::literal_stem(stem,length)) return false;

        string_path directory;
        const size_t directory_length=stem-path;
        memcpy(directory,path,directory_length);
        directory[directory_length]='\0';
        if (!FS.exist(directory)) return false;

        string_path pattern;
        strconcat(sizeof(pattern),pattern,stem,"*.ogg");
        FS_FileSet files;
        FS.file_list(files,directory,FS_ListFiles|FS_RootOnly,pattern);
        for (FS_FileSetIt it=files.begin();it!=files.end();++it) {
            const char* name=it->name.c_str();
            if (strncmp(name,stem,length)) continue;
            const int slot=voice_variants::slot(name+length,count);
            if (slot>=0) mask[slot]=true;
        }
        return true;
    }

    class VoiceVariants {
    public:
        VoiceVariants(LPCSTR prefix,u32 count):ready_(false) {
            if (!xr_voice_variants_mode) return;
            const u64 start=xr_asset_spawn_detail_begin();
            if (!start) return;
            ZeroMemory(present_,sizeof(present_));
            ready_=voice_catalog_mask(prefix,count,present_);
            voice_variant_count(&voice_variants::Counters::range_ticks,voice_variant_clock()-start);
            voice_variant_count(&voice_variants::Counters::range_queries);
            if (!ready_) {
                voice_variant_count(&voice_variants::Counters::fallback);
                return;
            }
            bool match=true;
            for (u32 i=0;i<=count;++i) {
                if (present_[i]) voice_variant_count(&voice_variants::Counters::range_hits);
                if (xr_voice_variants_mode!=2) continue;
                string256 candidate;
                if (i) sprintf_s(candidate,"%s%d",prefix,i-1);
                const bool old=voice_file_exists(i ? candidate : prefix);
                if (old!=present_[i]) match=false;
            }
            if (xr_voice_variants_mode==2) voice_variant_count(&voice_variants::Counters::checked);
            if (!match) {
                voice_variant_count(&voice_variants::Counters::different);
                ready_=false;
            }
        }

        bool ready() const {
            return ready_ && !FS.m_Flags.test(CLocatorAPI::flNeedRescan);
        }
        bool present(unsigned index) const { return present_[index]; }

    private:
        bool present_[voice_variants::Limit+1];
        bool ready_;
    };
}

extern "C" void xr_voice_collection_search(u64 start,bool hit)
{
    voice_variant_count(&voice_variants::Counters::collection_search_ticks,voice_variant_clock()-start);
    voice_variant_count(&voice_variants::Counters::collection_queries);
    if (hit) voice_variant_count(&voice_variants::Counters::collection_hits);
}

extern "C" void xr_voice_variants_take(voice_variants::Counters* out)
{
    *out=frame_voice_counters;
    ZeroMemory(&frame_voice_counters,sizeof(frame_voice_counters));
}

extern "C" void xr_voice_variants_total(voice_variants::Counters* out)
{
    *out=total_voice_counters;
}
