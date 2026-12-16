#include "stdafx.h"
#pragma hdrstop

#include "soundrender_target.h"
#include "soundrender_core.h"
#include "soundrender_emitter.h"
#include "soundrender_source.h"
#ifdef _XBOX
#include "sound_wave_xbox.h"
#include "SoundRender_CoreX360.h"
extern "C" bool xr_sound_performance(DWORD* latency,DWORD* glitches,DWORD* active,DWORD* rate)
{
    if (!SoundRender) return false;
    CSoundRender_CoreX360* core=static_cast<CSoundRender_CoreX360*>(SoundRender);
    if (!core->native_engine() || !core->native_master()) return false;
    XAUDIO2_VOICE_DETAILS master;
    core->native_master()->GetVoiceDetails(&master);
    XAUDIO2_PERFORMANCE_DATA p={};
    core->native_engine()->GetPerformanceData(&p);
    *latency=p.CurrentLatencyInSamples;
    *glitches=p.GlitchesSinceEngineStarted;
    *active=p.ActiveSourceVoiceCount;
    *rate=master.InputSampleRate;
    return true;
}
struct PressureMusicSample { DWORD key, free, heap, virt, phys; };
extern "C" bool xr_pressure_music_begin(LPCSTR,PressureMusicSample&);
extern "C" void xr_pressure_music_end(const PressureMusicSample&,const void*,DWORD);
#endif

CSoundRender_Target::CSoundRender_Target(void)
{
	pEmitter		= 0;
	rendering		= FALSE;
	wave			= 0;
}

CSoundRender_Target::~CSoundRender_Target(void)
{
	VERIFY				(wave==0);
}

BOOL CSoundRender_Target::_initialize()
{
	// Calc format
	wfx.wFormatTag			= WAVE_FORMAT_PCM;
	wfx.nChannels			= 1;
	wfx.nSamplesPerSec		= SoundRender->wfm.nSamplesPerSec;
	wfx.wBitsPerSample		= 16;
	wfx.nBlockAlign			= wfx.nChannels * wfx.wBitsPerSample / 8;
	wfx.nAvgBytesPerSec		= wfx.nSamplesPerSec * wfx.nBlockAlign;
	wfx.cbSize				= 0;
    return					TRUE;
}

void	CSoundRender_Target::start			(CSoundRender_Emitter* E)
{
	R_ASSERT		(E);

	// *** Initial buffer startup ***
	// 1. Fill parameters
	// 4. Load 2 blocks of data (as much as possible)
	// 5. Deferred-play-signal (emitter-exist, rendering-false)
	pEmitter		= E;
	rendering		= FALSE;
	//attach		();
}

void	CSoundRender_Target::render			()
{
	rendering		= TRUE;
}

void	CSoundRender_Target::stop			()
{
	dettach			();
	pEmitter		= NULL;
	rendering		= FALSE;
}

void	CSoundRender_Target::rewind			()
{
	R_ASSERT		(rendering);
}

void	CSoundRender_Target::update			()
{
	R_ASSERT		(pEmitter);
}

void	CSoundRender_Target::fill_parameters()
{
	VERIFY			(pEmitter);
//.	if (pEmitter->b2D){
//.		pEmitter->set_position(SoundRender->listener_position());
//.	}
}

extern int		ov_seek_func	(void *datasource, s64 offset, int whence);
extern size_t	ov_read_func	(void *ptr, size_t size, size_t nmemb, void *datasource);
extern int		ov_close_func	(void *datasource);
extern long		ov_tell_func	(void *datasource);

void	CSoundRender_Target::attach()
{
	VERIFY			(0==wave);
	VERIFY			(pEmitter);
#ifdef _XBOX
    wave=xr_new<xr_sound_wave>();
    const char* name=pEmitter->source->pname.c_str();
    PressureMusicSample before;
    const bool music=xr_pressure_music_begin(name,before);
    const bool opened=wave && wave->open(name,ovf,"target");
    if(music) xr_pressure_music_end(before,this,0);
    if (!opened) {
        xr_delete(wave);
        R_ASSERT3(false,"sound_native_target_open",name);
        return;
    }
    vorbis_info* info=ov_info(&ovf,-1);
    R_ASSERT3(info && info->channels==1 && info->rate==44100 && ov_streams(&ovf)==1,
        "sound_native_target_format",pEmitter->source->pname.c_str());
#else
	ov_callbacks ovc= {ov_read_func,ov_seek_func,ov_close_func,ov_tell_func};
	wave			= FS.r_open		(pEmitter->source->pname.c_str()); 
	R_ASSERT3		(wave&&wave->length(),"Can't open wave file:",pEmitter->source->pname.c_str());
 	ov_open_callbacks(wave,&ovf,NULL,0,ovc);
#endif
	VERIFY			(0!=wave);
}

void	CSoundRender_Target::dettach()
{
	if (wave)		{
#ifdef _XBOX
        PressureMusicSample before;
        const bool music=xr_pressure_music_begin(pEmitter && pEmitter->source ? pEmitter->source->pname.c_str() : NULL,before);
        ov_clear(&ovf);
        xr_delete(wave);
        if(music) xr_pressure_music_end(before,this,1);
#else
		ov_clear		(&ovf);
		FS.r_close		(wave);
#endif
	}
}

