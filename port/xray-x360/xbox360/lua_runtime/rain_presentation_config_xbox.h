#pragma once

#include <string.h>

namespace xr_rain_config_xbox {
struct Settings {
    unsigned max_streaks;
    unsigned dynamic_radius_cm;
    unsigned streak_width_pct;
};

inline bool white(char ch) { return ch==' ' || ch=='\t' || ch=='\r'; }
inline void trim(const char*& start,const char*& end)
{
    while (start<end && white(*start)) ++start;
    while (start<end && white(end[-1])) --end;
}

inline bool equal(const char* start,const char* end,const char* expected)
{
    return size_t(end-start)==strlen(expected) && !memcmp(start,expected,end-start);
}

inline bool number(const char* start,const char* end,unsigned min,unsigned max,unsigned& value)
{
    trim(start,end);
    if (start==end) return false;
    unsigned parsed=0;
    while (start<end) {
        if (*start<'0' || *start>'9') return false;
        parsed=10u*parsed+unsigned(*start++-'0');
        if (parsed>max) return false;
    }
    if (parsed<min) return false;
    value=parsed;
    return true;
}

inline bool parse(const char* data,unsigned size,Settings& settings)
{
    bool rain=false;
    unsigned found=0;
    Settings parsed=settings;
    const char* p=data;
    const char* const finish=data+size;
    if (size>=3 && !memcmp(p,"\xef\xbb\xbf",3)) p+=3;
    while (p<finish) {
        const char* start=p;
        while (p<finish && *p!='\n') {
            if (!*p) return false;
            ++p;
        }
        const char* end=p;
        if (p<finish) ++p;
        for (const char* q=start;q<end;++q) {
            if (*q==';' || *q=='#' || (*q=='/' && q+1<end && q[1]=='/')) {
                end=q;
                break;
            }
        }
        trim(start,end);
        if (start==end) continue;
        if (*start=='[') {
            if (end[-1]!=']') return false;
            rain=equal(start,end,"[rain]");
            continue;
        }
        if (!rain) continue;
        const char* sep=start;
        while (sep<end && *sep!='=') ++sep;
        if (sep==end) return false;
        const char* key_end=sep;
        trim(start,key_end);
        if (equal(start,key_end,"max_streaks")) {
            if ((found&1) || !number(sep+1,end,2,2500,parsed.max_streaks)) return false;
            found|=1;
        } else if (equal(start,key_end,"dynamic_radius_cm")) {
            if ((found&2) || !number(sep+1,end,0,5000,parsed.dynamic_radius_cm)) return false;
            found|=2;
        } else if (equal(start,key_end,"streak_width_pct")) {
            if ((found&4) || !number(sep+1,end,50,200,parsed.streak_width_pct)) return false;
            found|=4;
        }
    }
    if (!found) return false;
    // Keep cap-only configurations compatible with earlier builds.
    if (!(found&2)) parsed.dynamic_radius_cm=0;
    if (!(found&4)) parsed.streak_width_pct=100;
    settings=parsed;
    return true;
}
}
