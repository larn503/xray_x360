#pragma once
// Cumulative per-frame counters shared by both level geometry streams.
static u64 groupWork[12];
extern "C" void geometry_group_work(u64* out){CopyMemory(out,groupWork,sizeof(groupWork));}
struct GroupTimer {
    u64& ticks;
    LARGE_INTEGER begin;
    bool active;
    GroupTimer(u64& target):ticks(target),active(true){QueryPerformanceCounter(&begin);}
    void stop(){
        if(!active)return;
        LARGE_INTEGER now;QueryPerformanceCounter(&now);
        ticks+=now.QuadPart-begin.QuadPart;active=false;
    }
    ~GroupTimer(){stop();}
};
