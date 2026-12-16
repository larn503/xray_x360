#pragma once
// Count previously seen geometry that could not be drawn from the GPU cache.
// A pressure episode can add at most one bank per frame. The trial keeps a level-wide cap.
extern "C" bool xr_pressure_trial();
struct TurnReserve {
    enum { bankBytes=2*1024*1024, maxExtra=2, freeFloor=100*1024*1024, margin=4*1024*1024 };
    unsigned frame, current, previous, attemptFrame, added, refused, failed;
    bool attempted,enabled,memoryDenied,expanded;
    void begin(bool allow) { *this=TurnReserve(); enabled=allow;expanded=allow && xr_pressure_trial(); }
    void miss(unsigned now,unsigned bytes) {
        if (frame!=now) {
            previous=now-frame==1 ? current : 0;
            current=0;frame=now;
        }
        if (current<128*1024*1024) current+=bytes;
    }
    unsigned extraLimit() const {return expanded ? 5u : unsigned(maxExtra);}
    bool ask(unsigned now,unsigned base) {
        if (!enabled || frame!=now || added>=extraLimit() || failed || (attempted && now==attemptFrame)) return false;
        if(expanded && memoryDenied && now-attemptFrame<60)return false;
        const unsigned threshold=expanded ? 256*1024 : base*(bankBytes/8);
        if (current<threshold || (previous<threshold && current<4*threshold)) return false;
        attemptFrame=now;attempted=true;return true;
    }
    bool protect() const { return enabled && (added==extraLimit() || failed || memoryDenied); }
    bool fits(unsigned freeBytes) const {
        const unsigned floor=expanded ? 80u*1024*1024 : unsigned(freeFloor);
        return freeBytes>=floor+margin+bankBytes;
    }
};
