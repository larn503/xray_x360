#include "stdafx.h"
#include "SoundRender_CoreX360.h"
#include "SoundRender_TargetX360.h"
#include "SoundRender_Emitter.h"
#include "SoundRender_Source.h"

#ifdef _XBOX
// Kept as the single common Core scratch owner; native voices never borrow it.
xr_vector<u8> g_target_temp_data;
namespace {
void check(HRESULT code,const char* operation){
    if(FAILED(code))Msg("! sound: %s HRESULT=%08x",operation,unsigned(code));
    R_ASSERT2(SUCCEEDED(code),operation);
}
}
CSoundRender_TargetX360::CSoundRender_TargetX360(CSoundRender_CoreX360* owner):core(*owner),voice(NULL),blockBytes(0),submitted(0),nextBlock(0)
{
    ZeroMemory(blocks,sizeof(blocks));
}
CSoundRender_TargetX360::~CSoundRender_TargetX360(){VERIFY(!voice && !blocks[0].bytes);}
BOOL CSoundRender_TargetX360::_initialize()
{
    CSoundRender_Target::_initialize();
    blockBytes=sdef_target_block*wfx.nAvgBytesPerSec/1000;
    R_ASSERT2(blockBytes && !(blockBytes%wfx.nBlockAlign),"sound_native_block_format");
    for(u32 i=0;i<sdef_target_count;++i){
        blocks[i].bytes=static_cast<u8*>(XPhysicalAlloc(blockBytes,MAXULONG_PTR,16,PAGE_READWRITE));
        R_ASSERT2(blocks[i].bytes,"sound_native_block_allocation");blocks[i].available=1;
    }
    create_voice();return TRUE;
}
void CSoundRender_TargetX360::create_voice()
{
    VERIFY(!voice);
    // No callback can survive DestroyVoice; reset only after that fence.
    callback.error=0;
    check(core.native_engine()->CreateSourceVoice(&voice,&wfx,0,2.f,&callback),"sound_native_voice_create");
    check(voice->SetVolume(0),"sound_native_initial_gain");
}
void CSoundRender_TargetX360::destroy_voice()
{
    if(voice){voice->DestroyVoice();voice=NULL;}
    for(u32 i=0;i<sdef_target_count;++i)InterlockedExchange(&blocks[i].available,1);
}
void CSoundRender_TargetX360::_destroy()
{
    stop();
    for(u32 i=0;i<sdef_target_count;++i)if(blocks[i].bytes){XPhysicalFree(blocks[i].bytes);blocks[i].bytes=NULL;}
}
void CSoundRender_TargetX360::start(CSoundRender_Emitter* emitter)
{
    R_ASSERT2(!pEmitter,"sound_native_target_already_attached");
    CSoundRender_Target::start(emitter);if(!voice)create_voice();
}
void CSoundRender_TargetX360::check_voice()
{
    const HRESULT error=HRESULT(InterlockedCompareExchange(&callback.error,0,0));
    check(error,"sound_native_async_voice_error");
}
void CSoundRender_TargetX360::queue_blocks(u32 limit)
{
    for (u32 i = 0; i < limit; ++i) {
        Block& block = blocks[nextBlock];
        if (!InterlockedCompareExchange(&block.available, 1, 1)) break;
        u32 bytes = blockBytes;
        bool last = false;
        if (pEmitter->state == CSoundRender_Emitter::stPlaying) {
            const u32 end = pEmitter->source->dwBytesTotal;
            // A virtual one-shot can become audible during its silent footer.
            if (pEmitter->position >= end) break;
            const u32 remaining = end - pEmitter->position;
            last = remaining <= blockBytes;
            if (last) bytes = remaining;
        }
        submit(block, bytes, last);
        nextBlock = (nextBlock + 1) % sdef_target_count;
    }
}
void CSoundRender_TargetX360::submit(Block& block, u32 bytes, bool last)
{
    R_ASSERT2(voice && pEmitter && InterlockedCompareExchange(&block.available,0,1)==1,"sound_native_block_ownership");
    pEmitter->fill_block(block.bytes, bytes);
    XAUDIO2_BUFFER buffer = {};
    buffer.AudioBytes = bytes;
    buffer.pAudioData = block.bytes;
    buffer.pContext = &block;
    if (last) buffer.Flags = XAUDIO2_END_OF_STREAM;
    check(voice->SubmitSourceBuffer(&buffer),"sound_native_submit_actual_emitter_block");
    ++submitted;
}
void CSoundRender_TargetX360::render()
{
    R_ASSERT2(!rendering,"sound_native_double_render");
    nextBlock = 0;
    queue_blocks(sdef_target_count);
    check(voice->Start(),"sound_native_voice_start");CSoundRender_Target::render();
}
void CSoundRender_TargetX360::stop()
{
    check_voice();destroy_voice();CSoundRender_Target::stop();priority=-1;
}
void CSoundRender_TargetX360::rewind()
{
    CSoundRender_Target::rewind();check_voice();destroy_voice();create_voice();fill_parameters();
    nextBlock = 0;
    queue_blocks(sdef_target_count);
    check(voice->Start(),"sound_native_voice_rewind");
}
void CSoundRender_TargetX360::update()
{
    CSoundRender_Target::update();check_voice();
    // Preserve queue order even when several callbacks complete across ring wrap.
    queue_blocks(sdef_target_count);
}
void CSoundRender_TargetX360::fill_parameters()
{
    CSoundRender_Target::fill_parameters();check_voice();
    float gain=pEmitter->smooth_volume,pitch=pEmitter->p_source.freq;
    R_ASSERT2(_valid(gain) && _valid(pitch),"sound_native_gain_pitch_nonfinite");
    clamp(gain,EPS_S,1.f);clamp(pitch,EPS_L,2.f);
    float matrix[2];core.output_matrix(*pEmitter,matrix);
    check(voice->SetOutputMatrix(core.native_master(),1,2,matrix),"sound_native_spatial_matrix");
    check(voice->SetVolume(gain),"sound_native_source_gain");
    check(voice->SetFrequencyRatio(pitch),"sound_native_source_pitch");
}
void CSoundRender_TargetX360::native_statistics(SoundNativeStatistics& stats)
{
    if(voice){XAUDIO2_VOICE_STATE state;voice->GetState(&state);stats.queued+=state.BuffersQueued;}
    stats.completed+=u32(InterlockedCompareExchange(&callback.completed,0,0));stats.submitted+=submitted;
    const HRESULT error=HRESULT(InterlockedCompareExchange(&callback.error,0,0));if(FAILED(error))stats.voiceError=error;
}
#endif
