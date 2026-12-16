#ifndef xrTheora_StreamH
#define xrTheora_StreamH
#pragma once

#include <theora/theora.h>
#include "../xrCore/Stream_Reader.h"

class ENGINE_API CTheoraStream{
	friend	class		CTheoraSurface;

	ogg_sync_state		o_sync_state;
	ogg_page			o_page;
	ogg_stream_state	o_stream_state;
	theora_info			t_info;
	theora_comment		t_comment;
	theora_state		t_state;

#ifdef _EDITOR
	IReader		        *source;
#else
	CStreamReader		*source;
#endif
	yuv_buffer			t_yuv_buffer;

	ogg_int64_t			d_frame;
	u32					tm_total;
	u32					key_rate;			// theora have const key rate
	float				fpms;
#ifdef _XBOX
    const char* native_error;
    u32 native_serial, native_tail, native_frames, native_steps, native_started;
    bool native_stream_live, native_decoder_live, native_ready, native_eos;
    xr_vector<u32> native_keys;
    int NativePacket(ogg_packet& packet);
    void NativeClose();
    bool NativeFail(const char* reason);
    bool NativeAbort(const char* reason);
public:
    const theora_info& NativeInfo() const { return t_info; }
    u32 NativeFrames() const { return native_frames; }
    u32 NativeDuration() const { return tm_total; }
    const char* NativeError() const { return native_error; }
#endif
protected:
	int					ReadData			();
	BOOL				ParseHeaders		();
public:
						CTheoraStream		();
	virtual				~CTheoraStream		();

	BOOL				Load				(const char* fname);

	void				Reset				();

	BOOL				Decode				(u32 tm_play);

	yuv_buffer*			CurrentFrame		()					{return &t_yuv_buffer;}
};

#endif //xrTheora_StreamH
