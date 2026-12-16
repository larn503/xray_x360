#pragma once

#ifdef _XBOX
#include "../../xr_3da/xrGame/session_preview_cycle_xbox.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>

namespace xr_session_preview_cycle {
    // The packaged automated title uses the complete registry. Test hosts can
    // supply a bounded subset without relinking, using the same known entries.
    class Route {
        const Anchor* visits[anchor_count+1];
        unsigned count;

    public:
        Route() : count(0) {}

        unsigned size() const { return count; }
        const Anchor& operator[](unsigned visit) const { return *visits[visit]; }
        void use_catalog()
        {
            count=0;
            for (unsigned i=0; i<anchor_count; ++i)
                visits[count++]=&anchors[i];
            visits[count++]=&anchors[0];
        }

        const char* load()
        {
            count=0;
            FILE* input=NULL;
            const errno_t opened=fopen_s(&input,"game:\\session_preview_cycle_route.txt","rb");
            if (opened==ENOENT) {
                use_catalog();
                return NULL;
            }
            if (opened || !input)
                return "open";

            char source[1024];
            const size_t bytes=fread(source,1,sizeof(source),input);
            const bool complete=bytes>0 && bytes<sizeof(source) && feof(input) && !ferror(input);
            const int close_result=fclose(input);
            if (!complete || close_result || memchr(source,0,bytes))
                return "extent";
            source[bytes]=0;

            for (char* line=source; *line; ) {
                char* newline=strchr(line,'\n');
                if (newline) {
                    *newline=0;
                    if (newline>line && newline[-1]=='\r')
                        newline[-1]=0;
                }
                if (count==anchor_count+1)
                    return "count";
                const Anchor* map=find(line);
                if (!map)
                    return "map";
                if (count && visits[count-1]==map)
                    return "duplicate";
                visits[count++]=map;
                if (!newline)
                    break;
                line=newline+1;
            }
            if (count<3 || visits[0]!=visits[count-1])
                return "return_trip";
            return NULL;
        }
    };
}
#endif
