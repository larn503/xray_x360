#pragma once
#ifdef _XBOX
#include "SoundRender_Core.h"
#include <xaudio2.h>
#include <x3daudio.h>

struct SoundNativeStatistics {
    u32 targets,queued,completed,submitted;HRESULT voiceError;
};

class CSoundRender_CoreX360: public CSoundRender_Core {
    class EngineCallback: public IXAudio2EngineCallback {
    public:
        volatile LONG error;
        EngineCallback():error(0){}
        STDMETHOD_(void,OnProcessingPassStart)(){}
        STDMETHOD_(void,OnProcessingPassEnd)(){}
        STDMETHOD_(void,OnCriticalError)(HRESULT code){InterlockedCompareExchange(&error,LONG(code),0);}
    } engineCallback;
    IXAudio2* engine;
    IXAudio2MasteringVoice* master;
    X3DAUDIO_HANDLE spatial;
    X3DAUDIO_LISTENER listener;
    Fvector position;
public:
    CSoundRender_CoreX360();
    virtual ~CSoundRender_CoreX360();
    virtual void _initialize(u64 window);
    virtual void _clear();
    virtual void set_master_volume(float volume);
    virtual void update_listener(const Fvector&,const Fvector&,const Fvector&,float);
    virtual const Fvector& listener_position(){return position;}
    IXAudio2* native_engine(){return engine;}
    IXAudio2MasteringVoice* native_master(){return master;}
    void output_matrix(const CSoundRender_Emitter&,float matrix[2]);
    void native_statistics(SoundNativeStatistics&);
    u32 native_environment_count(){return s_environment?u32(s_environment->Library().size()):0;}
};
#endif
