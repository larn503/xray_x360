#pragma once
// Eviction reload bytes observed in the most recent 16 gameplay frames.
struct VertexReloadWindow {
    enum { frames = 16, high = 8*1024*1024, low = high/2 };
    unsigned buckets[frames], frame, total, peak, starts, stops;
    bool started, enabled;
    unsigned long long bytes;
    VertexReloadWindow() : frame(0), total(0), peak(0), starts(0), stops(0),
                           started(false), enabled(false), bytes(0) {
        for(unsigned i=0;i<frames;++i)buckets[i]=0;
    }
    void advance(unsigned now) {
        if(started && now==frame)return;
        unsigned steps=started ? now-frame : frames;
        if(steps>frames)steps=frames;
        for(unsigned i=0;i<steps;++i) {
            unsigned& bucket=buckets[(now-i)%frames];
            total-=bucket;
            bucket=0;
        }
        started=true;
        frame=now;
        if(enabled && total<low){enabled=false;++stops;}
    }
    void reload(unsigned size) {
        bytes+=size;
        unsigned& bucket=buckets[frame%frames];
        // Values beyond the admission threshold in one frame need no extra weight.
        unsigned add=size<high-bucket ? size : high-bucket;
        bucket+=add;
        total+=add;
        if(total>peak)peak=total;
        if(!enabled && total>=high){enabled=true;++starts;}
    }
};
