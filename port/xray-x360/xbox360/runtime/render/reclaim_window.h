#pragma once
// Observe actual repeated uploads. One turn may have pressure in a single frame.
struct ReclaimWindow {
    unsigned lastFrame,repeatBytes,triggerFrame;
    bool triggered;
    bool active(unsigned frame,bool play,bool lost,unsigned bytes,unsigned banks,unsigned bytesPerBank) {
        if(!play)return 0;
        if(frame!=lastFrame){lastFrame=frame;repeatBytes=0;}
        if(lost && repeatBytes<64*1024*1024)repeatBytes+=bytes;
        const unsigned limit=banks*bytesPerBank;
        if(repeatBytes>=limit){triggered=true;triggerFrame=frame;}
        return triggered && frame-triggerFrame<=8;
    }
};

