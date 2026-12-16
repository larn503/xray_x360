#pragma once

// Keep the original maximum draw size available in slot zero. Smaller slots
// change the number of ranges discarded on reuse without raising the byte cap.
struct VertexBankLayout {
    unsigned fullBytes, smallBytes, slots, mediumSlots;

    void configure(unsigned bytes,unsigned originalSlots,bool split) {
        configure_parts(bytes,originalSlots,split ? 2u : 1u);
    }
    void configure_parts(unsigned bytes,unsigned originalSlots,unsigned parts) {
        fullBytes=bytes;
        smallBytes=bytes/parts;
        slots=1+(originalSlots-1)*parts;
        mediumSlots=0;
    }
    void configure_mixed(unsigned bytes,unsigned originalSlots) {
        configure_parts(bytes,originalSlots,4);
        mediumSlots=(slots-1)/2 < 4 ? (slots-1)/2 : 4;
        slots-=mediumSlots;
    }
    unsigned capacity(unsigned slot) const {
        if (!slot) return fullBytes;
        return slot<=mediumSlots ? fullBytes/2 : smallBytes;
    }
    unsigned allocated(unsigned count) const {
        if (!count) return 0;
        const unsigned medium=count-1<mediumSlots ? count-1 : mediumSlots;
        return fullBytes+medium*(fullBytes/2)+(count-1-medium)*smallBytes;
    }
    template<class Bank>
    unsigned victim(const Bank* banks,unsigned active,unsigned bytes) const {
        unsigned oldest=0;
        for(unsigned i=1;i<active;++i)
            if(bytes<=capacity(i) && banks[i].access<banks[oldest].access) oldest=i;
        return oldest;
    }
};
