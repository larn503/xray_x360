#include "script_ini_reuse.h"

extern "C" { bool xr_script_ini_observing=false; }

namespace script_ini_reuse {
enum { MaxFiles=4, MaxSources=8, MaxBytes=65536 };
typedef unsigned __int64 Tick;

struct Source {
    shared_str name;
    u32 archive, offset, crc, storedBytes, bytes;
    bool matches(const CLocatorAPI::file& file) const {
        return archive==file.vfs && offset==file.ptr && crc==file.crc &&
               storedBytes==file.size_compressed && bytes==file.size_real;
    }
};

struct Entry {
    shared_str name;
    CInifile::Root sections;
    Source sources[MaxSources];
    unsigned count;
};

static Stats stats;
static DWORD thread;
static bool enabled;
static Entry entries[MaxFiles];
static unsigned used;
static const CInifile* pending;
static const Entry* hit;
static Source sources[MaxSources];
static unsigned sourceCount;
static bool immutable;
static Tick started;

static Tick clock()
{
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    return now.QuadPart;
}

static void clone(const CInifile::Root& from,CInifile::Root& into)
{
    into.reserve(from.size());
    for (CInifile::Root::const_iterator it=from.begin();it!=from.end();++it) {
        CInifile::Sect* section=xr_new<CInifile::Sect>();
        into.push_back(section);
        section->Name=(*it)->Name;
        section->Data=(*it)->Data;
    }
}

static unsigned storage(const CInifile::Root& sections)
{
    unsigned bytes=0;
    for (CInifile::Root::const_iterator it=sections.begin();it!=sections.end();++it) {
        bytes+=sizeof(CInifile::Sect*)+sizeof(CInifile::Sect)+32;
        if (bytes>MaxBytes || (*it)->Data.size()>(MaxBytes-bytes)/sizeof(CInifile::Item))
            return MaxBytes+1;
        bytes+=unsigned((*it)->Data.size()*sizeof(CInifile::Item));
    }
    return bytes;
}

static const Entry* find(LPCSTR name)
{
    for (unsigned i=0;i<used;++i) {
        const Entry& entry=entries[i];
        if (strcmp(*entry.name,name)) continue;
        string_path resolved;
        FS.update_path(resolved,"$game_config$",name);
        if (strcmp(resolved,*entry.sources[0].name)) return NULL;
        for (unsigned j=0;j<entry.count;++j) {
            const Source& source=entry.sources[j];
            const CLocatorAPI::file* file=FS.exist(*source.name);
            if (!file || !source.matches(*file)) return NULL;
        }
        return &entry;
    }
    return NULL;
}

static BOOL load(CInifile* ini,LPCSTR name,BOOL readOnly,BOOL loadAtStart)
{
    if (!thread || thread!=GetCurrentThreadId() || pending || !readOnly || !loadAtStart || !name)
        return loadAtStart;
    started=clock();
    pending=ini;
    ++stats.requests;
    hit=enabled ? find(name) : NULL;
    if (hit) return FALSE;
    ++stats.reads;
    immutable=true;
    sourceCount=0;
    xr_script_ini_observing=true;
    return TRUE;
}

static void finish(CInifile& ini,LPCSTR name)
{
    if (pending!=&ini || thread!=GetCurrentThreadId()) return;
    xr_script_ini_observing=false;
    if (hit) {
        clone(hit->sections,ini.sections());
        ++stats.copies;
        stats.copyTicks+=clock()-started;
    } else {
        stats.readTicks+=clock()-started;
        if (immutable && sourceCount && !ini.sections().empty()) {
            ++stats.eligible;
            const unsigned bytes=storage(ini.sections());
            if (enabled && used<MaxFiles && bytes<=MaxBytes-stats.bytes) {
                Entry& entry=entries[used++];
                entry.name=name;
                entry.count=sourceCount;
                for (unsigned i=0;i<entry.count;++i) entry.sources[i]=sources[i];
                clone(ini.sections(),entry.sections);
                stats.bytes+=bytes;
            }
        } else {
            ++stats.rejected;
        }
    }
    for (unsigned i=0;i<sourceCount;++i) sources[i].name=0;
    sourceCount=0;
    stats.ticks+=clock()-started;
    pending=NULL;
    hit=NULL;
}
}

extern "C" void xr_script_ini_source(const CInifile* ini,LPCSTR path)
{
    using namespace script_ini_reuse;
    if (pending!=ini || thread!=GetCurrentThreadId() || !immutable) return;
    const CLocatorAPI::file* file=FS.exist(path);
    if (!file || file->vfs==u32(-1) || sourceCount==MaxSources) {
        immutable=false;
        return;
    }
    Source& source=sources[sourceCount++];
    source.name=path;
    source.archive=file->vfs;
    source.offset=file->ptr;
    source.crc=file->crc;
    source.storedBytes=file->size_compressed;
    source.bytes=file->size_real;
}

extern "C" void xr_script_ini_begin(bool reuse)
{
    using namespace script_ini_reuse;
    ZeroMemory(&stats,sizeof(stats));
    thread=GetCurrentThreadId();
    enabled=reuse;
}

extern "C" script_ini_reuse::Stats xr_script_ini_end()
{
    using namespace script_ini_reuse;
    thread=0;
    xr_script_ini_observing=false;
    pending=NULL;
    hit=NULL;
    for (unsigned i=0;i<sourceCount;++i) sources[i].name=0;
    sourceCount=0;
    for (unsigned i=0;i<used;++i) {
        Entry& entry=entries[i];
        for (CInifile::RootIt it=entry.sections.begin();it!=entry.sections.end();++it) xr_delete(*it);
        CInifile::Root empty;
        entry.sections.swap(empty);
        entry.name=0;
        for (unsigned j=0;j<entry.count;++j) entry.sources[j].name=0;
    }
    used=0;
    return stats;
}

extern "C" bool xr_script_ini_fixture()
{
    using namespace script_ini_reuse;
    static const char name[]="misc\\trade_generic.ltx";
    xr_script_ini_begin(false);
    CScriptIniFile original(name);
    const Stats baseline=xr_script_ini_end();
    xr_script_ini_begin(true);
    CScriptIniFile first(name), second(name);
    const Stats reused=xr_script_ini_end();
    if (baseline.requests!=1 || !baseline.reads || !baseline.eligible ||
        reused.requests!=2 || reused.reads!=1 || reused.copies!=1 || !reused.bytes)
        return false;
    const CInifile::Root& originalSections=original.sections();
    const CInifile::Root& secondSections=second.sections();
    if (originalSections.empty() || originalSections.size()!=secondSections.size()) return false;
    for (unsigned i=0;i<originalSections.size();++i) {
        const CInifile::Sect& a=*originalSections[i];
        const CInifile::Sect& b=*secondSections[i];
        if (&a==&b || first.sections()[i]==secondSections[i] || !a.Name.equal(b.Name) || a.Data.size()!=b.Data.size())
            return false;
        for (unsigned j=0;j<a.Data.size();++j)
            if (!a.Data[j].first.equal(b.Data[j].first) || !a.Data[j].second.equal(b.Data[j].second))
                return false;
    }
    return true;
}
