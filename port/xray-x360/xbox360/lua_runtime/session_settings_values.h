#pragma once

// Canonical diagnostic over actual parsed CInifile records, shared by fixtures.
struct SettingsValues { u32 sections, items, digest; };
static void settings_hash(u32& hash, LPCSTR text) {
    hash = (hash ^ (text ? 1u : 0u))*16777619u;
    if (text) for (const unsigned char* p=(const unsigned char*)text; *p; ++p)
        hash = (hash ^ *p)*16777619u;
    hash = (hash ^ 0u)*16777619u;
}
static SettingsValues settings_values(CInifile& ini) {
    SettingsValues v={u32(ini.sections().size()),0,2166136261u};
    for (CInifile::RootIt s=ini.sections().begin();s!=ini.sections().end();++s) {
        settings_hash(v.digest,*(*s)->Name);
        for(CInifile::SectIt_ i=(*s)->Data.begin();i!=(*s)->Data.end();++i) {
            ++v.items;settings_hash(v.digest,*i->first);settings_hash(v.digest,*i->second);
        }
    }
    return v;
}
