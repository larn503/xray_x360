#pragma once

struct IniDwellFrames {
    enum { Bins=1001, BinTicksDivisor=4000 };
    u32 intervals, above33, above67, above100, minimumFree;
    u32 bins[Bins];
    u64 total, worst, previous;

    void start(u64 now)
    {
        ZeroMemory(this,sizeof(*this));
        previous=now;
        minimumFree=u32(-1);
    }

    void add(u64 now,u64 frequency)
    {
        if (now<=previous) return;
        const u64 elapsed=now-previous;
        previous=now;
        ++intervals;
        total+=elapsed;
        if (elapsed>worst) worst=elapsed;
        if (elapsed*30>frequency) ++above33;
        if (elapsed*15>frequency) ++above67;
        if (elapsed*10>frequency) ++above100;
        const u64 bin=(elapsed*BinTicksDivisor+frequency-1)/frequency;
        ++bins[bin<Bins ? unsigned(bin) : Bins-1];
        MEMORYSTATUS memory={sizeof(memory)};
        GlobalMemoryStatus(&memory);
        if (memory.dwAvailPhys<minimumFree) minimumFree=memory.dwAvailPhys;
    }

    unsigned quantile(unsigned percent) const
    {
        if (!intervals) return 0;
        const unsigned wanted=(intervals*percent+99)/100;
        unsigned accumulated=0;
        for (unsigned i=0;i<Bins;++i) {
            accumulated+=bins[i];
            if (accumulated>=wanted) return i;
        }
        return Bins-1;
    }
};
