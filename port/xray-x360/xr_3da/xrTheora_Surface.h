#ifndef xrTheora_SurfaceH
#define xrTheora_SurfaceH
#pragma once

#ifdef SDL_OUTPUT
#include <SDL.h>
#pragma comment	(lib,"SDL.lib")
#endif

// refs
class CTheoraStream;

class ENGINE_API CTheoraSurface{
#ifdef SDL_OUTPUT
	// SDL Video playback structures 
	SDL_Surface*		sdl_screen;
	SDL_Overlay*		sdl_yuv_overlay;
	SDL_Rect			sdl_rect;
#endif
	CTheoraStream*		m_rgb;
	CTheoraStream*		m_alpha;

	u32					tm_start;
	u32					tm_play;
	u32					tm_total;
	BOOL				ready;
	BOOL				bShaderYUV2RGB;
#ifdef _XBOX
    bool native_paused, native_resume;
    const char* native_error;
    bool NativeAbort(const char* reason);
public:
    const char* NativeError() const { return native_error; }
    u32 NativeDuration() const { return tm_total; }
    bool NativePackedYUV() const { return true; }
    BOOL NativeDecompressChecked(u32* dst, u32 pitch_words, u32 capacity_words, int& count);
#endif
public:
	BOOL				playing;
	BOOL				looped;
protected:
	void				Reset				();

#ifdef SDL_OUTPUT
	void				open_sdl_video		();
	void				write_sdl_video		();
#endif
public:
						CTheoraSurface		();
	virtual				~CTheoraSurface	();

	BOOL				Valid				();
	BOOL				Load				(const char* fname);

	BOOL				Update				(u32 _time);
	void				DecompressFrame		(u32* dst, u32 _width, int& count);

	void				Play				(BOOL _looped, u32 _time);
#ifdef _XBOX
    void Pause(BOOL pause);
    void Stop();
#else
	void				Pause				(BOOL _pause)		{playing=!_pause;}
	void				Stop				()					{playing=FALSE;Reset();}
#endif
	BOOL				IsPlaying			()					{return playing;}

	u32					Width				(bool bRealSize);
	u32					Height				(bool bRealSize);
};

#endif //xrTheora_SurfaceH
