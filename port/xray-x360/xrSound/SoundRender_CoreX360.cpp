#include "stdafx.h"
#include "SoundRender_CoreX360.h"
#include "SoundRender_TargetX360.h"
#include "SoundRender_Emitter.h"

#ifdef _XBOX
namespace {
void check(HRESULT code,const char* operation){
    if(FAILED(code))Msg("! sound: %s HRESULT=%08x",operation,unsigned(code));
    R_ASSERT2(SUCCEEDED(code),operation);
}
X3DAUDIO_VECTOR vector(const Fvector& v){X3DAUDIO_VECTOR result={v.x,v.y,v.z};return result;}
}
CSoundRender_CoreX360::CSoundRender_CoreX360():engine(NULL),master(NULL)
{
    ZeroMemory(&listener,sizeof(listener));position.set(0,0,0);
    listener.OrientFront.z=1;listener.OrientTop.y=1;
}
CSoundRender_CoreX360::~CSoundRender_CoreX360()
{
    VERIFY(!engine && !master && s_targets.empty());
}
void CSoundRender_CoreX360::_initialize(u64 window)
{
    R_ASSERT2(!engine && !master && !bReady,"sound_native_double_initialize");
    R_ASSERT2(psSoundFreq==sf_44K,"sound_native_22k_not_supported");
    R_ASSERT2(psSoundTargets>0 && psSoundTargets<=64,"sound_native_target_count");
    R_ASSERT2(psSoundCacheSizeMB>0 && psSoundCacheSizeMB<=128,"sound_native_cache_budget");
    check(XAudio2Create(&engine,0,XAUDIO2_DEFAULT_PROCESSOR),"sound_native_engine_create");
    engineCallback.error=0;
    check(engine->RegisterForCallbacks(&engineCallback),"sound_native_engine_callback_register");
    check(engine->CreateMasteringVoice(&master,2,48000),"sound_native_master_create");
    X3DAudioInitialize(SPEAKER_STEREO,X3DAUDIO_SPEED_OF_SOUND,spatial);
    ZeroMemory(&wfm,sizeof(wfm));wfm.wFormatTag=WAVE_FORMAT_PCM;
    wfm.nChannels=2;wfm.nSamplesPerSec=44100;wfm.wBitsPerSample=16;
    wfm.nBlockAlign=4;wfm.nAvgBytesPerSec=176400;
    Log("* sound: native XAudio2 stereo48000/PCM44100; X3DAudio");
    CSoundRender_Core::_initialize(window);cache.stats_clear();
    for(int i=0;i<psSoundTargets;++i){
        CSoundRender_TargetX360* target=xr_new<CSoundRender_TargetX360>(this);
        R_ASSERT2(target->_initialize(),"sound_native_target_initialize");
        target->priority=-1;s_targets.push_back(target);
    }
    check(engine->StartEngine(),"sound_native_engine_start");
}
void CSoundRender_CoreX360::_clear()
{
    if(!engine)return;
    // Stop while sources/cache and callback contexts are still alive.
    stop_emitters();s_events.clear();s_targets_defer.clear();
    for(u32 i=0;i<s_targets.size();++i){s_targets[i]->_destroy();xr_delete(s_targets[i]);}
    s_targets.clear();
    if(bReady)CSoundRender_Core::_clear();
    bPresent=FALSE;
    if(master){master->DestroyVoice();master=NULL;}
    engine->StopEngine();
    engine->UnregisterForCallbacks(&engineCallback);
    const ULONG references=engine->Release();engine=NULL;
    Msg("* sound: native engine released references=%u",unsigned(references));
    R_ASSERT2(references==0,"sound_native_engine_outstanding_reference");
}
void CSoundRender_CoreX360::set_master_volume(float volume)
{
    R_ASSERT2(master && _valid(volume) && volume>=0 && volume<=XAUDIO2_MAX_VOLUME_LEVEL,"sound_native_master_volume");
    check(master->SetVolume(volume),"sound_native_master_set_volume");
}
void CSoundRender_CoreX360::update_listener(const Fvector& p,const Fvector& direction,const Fvector& up,float dt)
{
    check(HRESULT(InterlockedCompareExchange(&engineCallback.error,0,0)),"sound_native_engine_critical_error");
    CSoundRender_Core::update_listener(p,direction,up,dt);
    R_ASSERT2(_valid(p) && _valid(direction) && _valid(up),"sound_native_listener_nonfinite");
    if(!position.similar(p)){position=p;bListenerMoved=TRUE;}
    listener.Position=vector(p);

    // Camera effects may leave the up vector shortened. X3DAudio needs an orthonormal pair.
    const float minimumLengthSquared=1e-8f;
    const float directionLengthSquared=direction.square_magnitude();
    if(directionLengthSquared<=minimumLengthSquared)return;
    Fvector front=direction;
    front.mul(_sqrt(1.f/directionLengthSquared));
    Fvector right;
    right.crossproduct(up,front);
    const float rightLengthSquared=right.square_magnitude();
    if(rightLengthSquared<=minimumLengthSquared)return; // Keep the last orientation without a usable up vector.
    right.mul(_sqrt(1.f/rightLengthSquared));
    Fvector top;
    top.crossproduct(front,right);
    listener.OrientFront=vector(front);
    listener.OrientTop=vector(top);
}
void CSoundRender_CoreX360::output_matrix(const CSoundRender_Emitter& source,float matrix[2])
{
    if(source.b2D){matrix[0]=matrix[1]=1.f;return;}
    const CSound_params& p=source.p_source;
    R_ASSERT2(_valid(p.position) && _valid(p.min_distance) && _valid(p.max_distance) &&
        p.min_distance>0 && p.max_distance>=p.min_distance && _valid(psSoundRolloff) && psSoundRolloff>=0,
        "sound_native_emitter_spatial_parameters");
    X3DAUDIO_DISTANCE_CURVE_POINT points[2]={{0,1},{1,1}};
    X3DAUDIO_DISTANCE_CURVE constant={points,2};
    X3DAUDIO_EMITTER emitter;ZeroMemory(&emitter,sizeof(emitter));
    emitter.Position=vector(p.position);emitter.ChannelCount=1;
    emitter.CurveDistanceScaler=1.f;emitter.pVolumeCurve=&constant;
    X3DAUDIO_DSP_SETTINGS dsp;ZeroMemory(&dsp,sizeof(dsp));
    dsp.SrcChannelCount=1;dsp.DstChannelCount=2;dsp.pMatrixCoefficients=matrix;
    X3DAudioCalculate(spatial,&listener,&emitter,X3DAUDIO_CALCULATE_MATRIX,&dsp);
    float distance=position.distance_to(p.position);clamp(distance,p.min_distance,p.max_distance);
    const float attenuation=p.min_distance/(p.min_distance+psSoundRolloff*(distance-p.min_distance));
    for(u32 i=0;i<2;++i){matrix[i]*=attenuation;R_ASSERT2(_valid(matrix[i]),"sound_native_matrix_nonfinite");}
}
void CSoundRender_CoreX360::native_statistics(SoundNativeStatistics& stats)
{
    ZeroMemory(&stats,sizeof(stats));stats.targets=s_targets.size();
    for(u32 i=0;i<s_targets.size();++i)static_cast<CSoundRender_TargetX360*>(s_targets[i])->native_statistics(stats);
    const HRESULT error=HRESULT(InterlockedCompareExchange(&engineCallback.error,0,0));if(FAILED(error))stats.voiceError=error;
}
#endif
