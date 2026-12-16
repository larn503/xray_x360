namespace ui_resident {
    struct Entry { shared_str name; int cap; unsigned authorWidth,authorHeight; ref_texture texture; };
    struct Profile { xr_vector<Entry> entries; unsigned warm,late; bool preparing;
        Profile() : warm(0),late(0),preparing(true) {} };
    static Profile* current;
    static unsigned owners;
    void acquire() {
        if(++owners!=1) return;
        const char* file="xbox360_ui_residency.ltx";
        IReader* reader=FS.exist("$game_config$",file)?FS.r_open("$game_config$",file):NULL;
        if(!reader) return;
        current=xr_new<Profile>();
        {
            CInifile config(reader);
            if(config.section_exist("resident_ui")) {
                const CInifile::Sect& section=config.r_section("resident_ui");
                for(CInifile::SectCIt it=section.Data.begin();it!=section.Data.end();++it) {
                    const char* value=*it->second;
                    if(!value || !*value || strlen(value)>4 || strspn(value,"0123456789")!=strlen(value)) {
                        Msg("UI_RESIDENT invalid rule=%s",*it->first); continue;
                    }
                    int cap=atoi(value);
                    if(cap && (cap<32 || cap>4096 || (cap&(cap-1)))) {
                        Msg("UI_RESIDENT invalid limit name=%s cap=%d",*it->first,cap); continue;
                    }
                    Entry row; row.authorWidth=row.authorHeight=0; row.name=it->first;row.cap=cap;current->entries.push_back(row);
                }
            }
        }
        FS.r_close(reader);
        for(unsigned i=0;i<current->entries.size();++i) {
            Entry& row=current->entries[i];
            row.texture.create(*row.name);
            if(&*row.texture) row.texture->Load();
            CTexture* t=&*row.texture;
            if(t && t->pSurface && row.authorWidth && row.authorHeight) {
                t->desc_update();
                t->desc.Width=row.authorWidth;
                t->desc.Height=row.authorHeight;
            }
            Msg("UI_RESIDENT pin name=%s cap=%d ready=%u width=%u height=%u",*row.name,row.cap,
                unsigned(t && t->pSurface),t && t->pSurface?t->get_Width():0,t && t->pSurface?t->get_Height():0);
        }
        current->preparing=false;
        Msg("UI_RESIDENT warm_complete entries=%u requests=%u",current->entries.size(),current->warm);
    }
    void release() {
        VERIFY(owners);
        if(--owners || !current)return;
        Msg("UI_RESIDENT release entries=%u warm=%u late=%u",current->entries.size(),current->warm,current->late);
        xr_delete(current);
    }
}
extern "C" int xr_ui_texture_rule(LPCSTR name,bool request) {
    ui_resident::Profile* p=ui_resident::current;
    if(p)for(unsigned i=0;i<p->entries.size();++i) if(!_stricmp(*p->entries[i].name,name)) {
        if(request){if(p->preparing)++p->warm;else ++p->late;}
        return p->entries[i].cap;
    }
    return -1;
}

extern "C" void xr_ui_authored_dimensions(LPCSTR name,u32& w,u32& h,bool set) {
    ui_resident::Profile* p=ui_resident::current;
    if(!p)return;
    for(unsigned i=0;i<p->entries.size();++i) if(!_stricmp(*p->entries[i].name,name)) {
        ui_resident::Entry& e=p->entries[i];
        if(set) {e.authorWidth=w;e.authorHeight=h;}
        else {w=e.authorWidth;h=e.authorHeight;}
        return;
    }
}
