#pragma once
#ifdef _XBOX
#include "SoundRender_Target.h"
#include <xaudio2.h>

class CSoundRender_CoreX360;
struct SoundNativeStatistics;
class CSoundRender_TargetX360: public CSoundRender_Target {
    struct Block {u8* bytes;volatile LONG available;};
    class Callback: public IXAudio2VoiceCallback {
    public:
        volatile LONG completed,error;
        Callback():completed(0),error(0){}
        STDMETHOD_(void,OnVoiceProcessingPassStart)(UINT32){}
        STDMETHOD_(void,OnVoiceProcessingPassEnd)(){}
        STDMETHOD_(void,OnStreamEnd)(){}
        STDMETHOD_(void,OnBufferStart)(void*){}
        STDMETHOD_(void,OnBufferEnd)(void* context){
            Block* block=static_cast<Block*>(context);
            InterlockedExchange(&block->available,1);InterlockedIncrement(&completed);
        }
        STDMETHOD_(void,OnLoopEnd)(void*){}
        STDMETHOD_(void,OnVoiceError)(void*,HRESULT code){InterlockedCompareExchange(&error,LONG(code),0);}
    } callback;
    CSoundRender_CoreX360& core;
    IXAudio2SourceVoice* voice;
    Block blocks[sdef_target_count];
    u32 blockBytes,submitted,nextBlock;
    void create_voice();
    void destroy_voice();
    void queue_blocks(u32 limit);
    void submit(Block&, u32 bytes, bool last);
    void check_voice();
public:
    explicit CSoundRender_TargetX360(CSoundRender_CoreX360*);
    virtual ~CSoundRender_TargetX360();
    virtual BOOL _initialize();
    virtual void _destroy();
    virtual void start(CSoundRender_Emitter*);
    virtual void render();
    virtual void rewind();
    virtual void stop();
    virtual void update();
    virtual void fill_parameters();
    void native_statistics(SoundNativeStatistics&);
};
#endif
