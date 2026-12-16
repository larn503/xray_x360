#include <vector>

extern int xr_auto_texture_lod, xr_texture_reserve_mib, xr_texture_budget_mib;
bool xr_is_world_material(LPCSTR);
unsigned xr_world_lod_cost(LPCSTR name, int quality, unsigned& scratch);
IDirect3DBaseTexture9* xr_try_world_lod(IDirect3DDevice9* device, LPCSTR name,
    int quality, IDirect3DBaseTexture9* current, u32& size);
static xr_vector<ref_texture> promoted_surfaces;
static bool level_accepts_lod;
bool xr_alife_draw_material(LPCSTR name);
bool xr_preview_ui_on_first_bind(LPCSTR name);
static int late_quality=4;
static int late_reserve_mib=0;
static u64 late_budget=0;
static unsigned late_promotions=0;
static unsigned late_loads=0;
extern int xr_texture_best_lod,xr_texture_worst_lod;

void xr_world_lod_begin() { level_accepts_lod=true; }

void xr_world_lod_end()
{
    level_accepts_lod=false;
    if(late_loads) Msg("ALIFE_DDS_LOADED count=%u promoted=%u",late_loads,late_promotions);
    late_loads=late_promotions=0; late_quality=4; late_budget=0; late_reserve_mib=0;
    const unsigned count=promoted_surfaces.size();
    for (unsigned i=0; i<count; ++i)
        promoted_surfaces[i]->Unload();
    xr_vector<ref_texture>().swap(promoted_surfaces);
    if (count) Msg("R1_AUTO_LOD_RELEASE count=%u",count);
}

static unsigned free_texture_bytes()
{
    MEMORYSTATUS s={sizeof(s)};
    GlobalMemoryStatus(&s);
    return s.dwAvailPhys;
}

static void reset_changed_world_quality(CResourceManager::map_Texture& textures)
{
    static int lastMode=-1;
    const int mode=xr_auto_texture_lod ? 5 : psTextureLOD;
    if(lastMode!=-1 && lastMode!=mode){
        late_budget=0;late_quality=4;
        for(CResourceManager::map_TextureIt it=textures.begin();it!=textures.end();++it){
            CTexture* t=it->second;
            if(t->pSurface && !t->isUser() && t->seqDATA.empty() && !t->pAVI && !t->pTheora &&
               t->pSurface->GetType()==D3DRTYPE_TEXTURE && xr_is_world_material(it->first))
                t->Unload();
        }
    }
    lastMode=mode;
}
static bool promote_texture(CTexture* t,int quality,bool logFirst)
{
    u32 bytes=0;
    IDirect3DBaseTexture9* replacement=xr_try_world_lod(HW.pDevice,*t->cName,quality,t->pSurface,bytes);
    if(!replacement) return false;
    if(logFirst){
        D3DSURFACE_DESC original, improved;
        if(SUCCEEDED(static_cast<IDirect3DTexture9*>(t->pSurface)->GetLevelDesc(0,&original)) &&
           SUCCEEDED(static_cast<IDirect3DTexture9*>(replacement)->GetLevelDesc(0,&improved)))
            Msg("R1_AUTO_SURFACE name=%s from=%ux%u to=%ux%u",*t->cName,original.Width,original.Height,improved.Width,improved.Height);
    }
    t->surface_set(replacement);
    replacement->Release();
    t->desc_cache=NULL;
    t->flags.MemoryUsage=bytes;
    promoted_surfaces.push_back(ref_texture(t));
    return true;
}

void xr_alife_dds_loaded(CTexture* texture)
{
    if (!xr_alife_draw_material(*texture->cName)) return;
    ++late_loads;
    if (!xr_auto_texture_lod || late_quality>=4 || !late_budget ||
        !texture->pSurface || texture->pSurface->GetType()!=D3DRTYPE_TEXTURE) return;
    unsigned scratch=0;
    const unsigned cost=xr_world_lod_cost(*texture->cName,late_quality,scratch);
    if (!cost || cost>late_budget ||
        free_texture_bytes()<u64(_max(late_reserve_mib,xr_texture_reserve_mib))*1024*1024+scratch+cost) return;
    if (promote_texture(texture,late_quality,late_promotions==0)) {
        late_budget-=cost;
        ++late_promotions;
    }
}

static int world_lod_number(CInifile& ini, LPCSTR section, LPCSTR key, int maximum)
{
    if (!ini.section_exist(section) || !ini.line_exist(section,key)) return -1;
    LPCSTR s=ini.r_string(section,key);
    if (!s || !*s || strlen(s)>3 || strspn(s,"0123456789")!=strlen(s)) return -1;
    const int value=atoi(s);
    return value<=maximum ? value : -1;
}

// Resolve once per load. Do not write level settings to user.ltx or console state.
static void world_lod_profile(int& best, int& budget, int& reserve)
{
    if (best!=4 || !FS.path_exist("$level$")) return;
    LPCSTR folder=FS.get_path("$level$")->m_Add;
    string256 level;
    if (!folder || !*folder || strlen(folder)>=sizeof(level)) return;
    strcpy_s(level,sizeof(level),folder);
    const size_t last=strlen(level)-1;
    if (level[last]=='\\' || level[last]=='/') level[last]=0;
    if (!*level || strpbrk(level,"\\/")) return;
    LPCSTR file="xbox360_texture_lod.ltx";
    if (!FS.exist("$game_config$",file)) return;
    IReader* reader=FS.r_open("$game_config$",file);
    if (!reader) return;
    {
        CInifile ini(reader);
        const int lod=world_lod_number(ini,"levels",level,4);
        const int cap=world_lod_number(ini,"limits","budget_mb",128);
        const int keep=world_lod_number(ini,"limits","reserve_mb",512);
        if (lod>=2 && lod<4 && cap>=0 && keep>=0) {
            best=lod;
            budget=_min(budget,cap);
            reserve=_max(reserve,keep);
        }
        Msg("R1_LOD_LEVEL level=%s requested=%d best=%d budget_mb=%d reserve_mb=%d",
            level,lod,best,budget,reserve);
    }
    FS.r_close(reader);
}

static void select_world_lod(CResourceManager::map_Texture& textures)
{
    if (!level_accepts_lod || !xr_auto_texture_lod) return;
    // Run once, after mandatory textures and before the first presented frame.
    level_accepts_lod=false;
    int best=xr_texture_best_lod, cap=xr_texture_budget_mib, keep=xr_texture_reserve_mib;
    world_lod_profile(best,cap,keep);
    struct Candidate { CTexture* texture; unsigned cost[2], scratch; };
    std::vector<Candidate> candidates;
    u64 total[2]={0,0};
    unsigned largest=0;
    for (CResourceManager::map_TextureIt t=textures.begin(); t!=textures.end(); ++t) {
        CTexture* texture=t->second;
        if (!texture->pSurface) {
            if (texture->flags.bLoaded || !xr_is_world_material(t->first) ||
                !xr_alife_draw_material(t->first) || !xr_preview_ui_on_first_bind(t->first)) continue;
        } else if(texture->isUser() || !texture->seqDATA.empty() || texture->pAVI ||
            texture->pTheora || texture->pSurface->GetType()!=D3DRTYPE_TEXTURE) continue;
        Candidate c={texture};
        c.cost[0]=xr_world_lod_cost(t->first,2,c.scratch);
        if (!c.cost[0]) continue;
        unsigned ignored=0;
        c.cost[1]=xr_world_lod_cost(t->first,3,ignored);
        total[0]+=c.cost[0]; total[1]+=c.cost[1];
        largest=_max(largest,c.scratch); candidates.push_back(c);
    }
    const unsigned before=free_texture_bytes();
    // Keep room for first-frame resources and the temporary DDS/upload copy.
    const u64 reserve=u64(keep)*1024*1024+largest;
    const u64 available=before>reserve ? (before-reserve)/2 : 0;
    const u64 budget=_min(available,u64(cap)*1024*1024);
    int quality=4;
    for(int lod=best;lod<=xr_texture_worst_lod && lod<4;++lod){
        if(total[lod-2] && total[lod-2]<=budget){quality=lod;break;}
    }
    Msg("R1_LOD_POLICY best=%d worst=%d budget_mb=%d reserve_mb=%d safety_fallback=%u",
        best,xr_texture_worst_lod,cap,keep,
        unsigned(quality>xr_texture_worst_lod));
    if (strstr(Core.Params,"-session_alife_new")) {
        late_quality=quality;
        late_reserve_mib=keep;
        late_budget=budget;
    }
    unsigned upgraded=0, refused=0;
    if(quality<4) for(size_t i=0;i<candidates.size();++i){
        Candidate& c=candidates[i];
        const unsigned cost=c.cost[quality-2];
        if(!cost) continue;
        if(free_texture_bytes()<reserve+cost){++refused;break;}
        if (!c.texture->pSurface || !promote_texture(c.texture,quality,upgraded==0)) continue;
        if(late_budget>=cost) late_budget-=cost;
        ++upgraded;
    }
    Msg("R1_AUTO_LOD selected=%d candidates=%u upgraded=%u pressure=%u estimate2=%I64u estimate3=%I64u free_before=%u free_after=%u",
        quality,(unsigned)candidates.size(),upgraded,refused,total[0],total[1],before,free_texture_bytes());
}
