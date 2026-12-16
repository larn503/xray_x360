#pragma once
#include <stddef.h>
#include <string.h>

namespace voice_variants {
    enum { Limit = 128 };

    // The unnumbered file is slot zero. The name with suffix n is slot n+1.
    inline int slot(const char* tail,unsigned count)
    {
        if (count>Limit) return -1;
        if (!strcmp(tail,".ogg")) return 0;
        if (*tail<'0' || *tail>'9') return -1;
        if (*tail=='0' && tail[1]!='.') return -1;
        unsigned number=0;
        do {
            number=number*10+unsigned(*tail-'0');
            if (number>=count) return -1;
            ++tail;
        } while (*tail>='0' && *tail<='9');
        return !strcmp(tail,".ogg") ? int(number+1) : -1;
    }

    inline bool literal_stem(const char* name,size_t length)
    {
        if (!length) return false;
        for (size_t i=0;i<length;++i) {
            const char c=name[i];
            if ((c<'a' || c>'z') && (c<'0' || c>'9') && c!='_' && c!='-' && c!='.')
                return false;
        }
        return true;
    }
}
