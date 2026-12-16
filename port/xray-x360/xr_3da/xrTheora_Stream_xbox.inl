#include "stdafx.h"
#include "xrTheora_Stream.h"

namespace {
const u32 movie_file_limit = 256u * 1024u * 1024u;
const u32 movie_packet_limit = 1024u * 1024u;
const u32 movie_frame_limit = 1048576u;
const u32 movie_step_limit = 2097152u;
const u32 movie_deadline_ms = 30000u;
}

CTheoraStream::CTheoraStream()
{
    source = NULL; fpms = 0; d_frame = -1; tm_total = key_rate = 0;
    native_error = "not_loaded";
    native_serial = native_tail = native_frames = native_steps = native_started = 0;
    native_stream_live = native_decoder_live = native_ready = native_eos = false;
    ZeroMemory(&o_sync_state, sizeof(o_sync_state));
    ZeroMemory(&o_stream_state, sizeof(o_stream_state));
    ZeroMemory(&o_page, sizeof(o_page));
    ZeroMemory(&t_state, sizeof(t_state));
    ZeroMemory(&t_yuv_buffer, sizeof(t_yuv_buffer));
    theora_info_init(&t_info); theora_comment_init(&t_comment);
    ogg_sync_init(&o_sync_state);
}

CTheoraStream::~CTheoraStream()
{
    NativeClose();
    ogg_sync_clear(&o_sync_state);
    theora_comment_clear(&t_comment); theora_info_clear(&t_info);
}

void CTheoraStream::NativeClose()
{
    if (native_decoder_live) theora_clear(&t_state);
    if (native_stream_live) ogg_stream_clear(&o_stream_state);
    if (source) { FS.r_close(source); source = NULL; }
    native_decoder_live = native_stream_live = native_ready = native_eos = false;
    theora_comment_clear(&t_comment); theora_info_clear(&t_info);
    theora_info_init(&t_info); theora_comment_init(&t_comment);
    native_keys.clear(); native_tail = native_frames = 0;
    d_frame = -1; tm_total = key_rate = 0; fpms = 0;
    ZeroMemory(&t_state, sizeof(t_state));
    ZeroMemory(&o_stream_state, sizeof(o_stream_state));
    ZeroMemory(&t_yuv_buffer, sizeof(t_yuv_buffer));
    ogg_sync_reset(&o_sync_state);
}

bool CTheoraStream::NativeFail(const char* reason)
{
    native_error = reason;
    return false;
}

bool CTheoraStream::NativeAbort(const char* reason)
{
    NativeFail(reason); NativeClose(); return false;
}

int CTheoraStream::ReadData()
{
    if (!source || source->eof()) return 0;
    const u32 bytes = _min(4096u, source->elapsed());
    char* buffer = ogg_sync_buffer(&o_sync_state, bytes);
    if (!buffer) { NativeFail("sync_buffer"); return -1; }
    source->r(buffer, bytes);
    if (ogg_sync_wrote(&o_sync_state, bytes)) { NativeFail("sync_write"); return -1; }
    return int(bytes);
}

int CTheoraStream::NativePacket(ogg_packet& packet)
{
    while (++native_steps <= movie_step_limit) {
        if (u32(GetTickCount() - native_started) >= movie_deadline_ms) {
            NativeFail("deadline"); return -1;
        }
        if (native_stream_live) {
            const int count = ogg_stream_packetout(&o_stream_state, &packet);
            if (count < 0) { NativeFail("packet_hole"); return -1; }
            if (count == 1) {
                if (packet.bytes < 0 || u32(packet.bytes) > movie_packet_limit) {
                    NativeFail("packet_size"); return -1;
                }
                return 1;
            }
        }
        const int page = ogg_sync_pageout(&o_sync_state, &o_page);
        if (page < 0) { NativeFail("page_crc_or_sync"); return -1; }
        if (page == 1) {
            if (native_eos) { NativeFail("page_after_eos"); return -1; }
            if (!native_stream_live) {
                if (!ogg_page_bos(&o_page) || ogg_page_continued(&o_page)) {
                    NativeFail("missing_bos"); return -1;
                }
                native_serial = u32(ogg_page_serialno(&o_page));
                if (ogg_stream_init(&o_stream_state, int(native_serial))) {
                    NativeFail("stream_init"); return -1;
                }
                native_stream_live = true;
            } else if (u32(ogg_page_serialno(&o_page)) != native_serial || ogg_page_bos(&o_page)) {
                NativeFail("additional_or_chained_stream"); return -1;
            }
            // Reject a growing continued packet before libogg accumulates it.
            if (o_page.header_len < 27 || o_page.header_len != 27 + o_page.header[26]) {
                NativeFail("page_header_size"); return -1;
            }
            if (!!ogg_page_continued(&o_page) != (native_tail != 0)) {
                NativeFail("packet_continuation"); return -1;
            }
            for (unsigned i = 0; i < o_page.header[26]; ++i) {
                const u32 bytes = o_page.header[27 + i];
                if (bytes > movie_packet_limit - native_tail) {
                    NativeFail("packet_limit"); return -1;
                }
                native_tail += bytes;
                if (bytes < 255) native_tail = 0;
            }
            if (ogg_stream_pagein(&o_stream_state, &o_page)) {
                NativeFail("pagein"); return -1;
            }
            native_eos = !!ogg_page_eos(&o_page);
            continue;
        }
        const int bytes = ReadData();
        if (bytes < 0) return -1;
        if (!bytes) {
            if (!native_eos || native_tail || o_sync_state.fill != o_sync_state.returned) {
                NativeFail("truncated_stream"); return -1;
            }
            return 0;
        }
    }
    NativeFail("progress_limit"); return -1;
}

BOOL CTheoraStream::ParseHeaders()
{
    for (unsigned header = 0; header < 3; ++header) {
        ogg_packet packet;
        const int next = NativePacket(packet);
        if (next < 0) return FALSE;
        if (!next) return NativeFail("header_eof");
        if (packet.bytes < 7 || packet.packet[0] != 0x80 + header ||
            memcmp(packet.packet + 1, "theora", 6) ||
            theora_decode_header(&t_info, &t_comment, &packet) < 0)
            return NativeFail("theora_header");
        // Bound allocations before parsing the potentially larger setup header.
        if (!header && (!t_info.width || !t_info.height || t_info.width > 2048 ||
            t_info.height > 2048 || !t_info.frame_width || !t_info.frame_height ||
            t_info.frame_width > t_info.width || t_info.frame_height > t_info.height ||
            t_info.offset_x > t_info.width - t_info.frame_width ||
            t_info.offset_y > t_info.height - t_info.frame_height ||
            !t_info.fps_numerator || !t_info.fps_denominator ||
            u64(t_info.fps_numerator) > u64(t_info.fps_denominator) * 240 ||
            (t_info.pixelformat != OC_PF_420 && t_info.pixelformat != OC_PF_422 &&
             t_info.pixelformat != OC_PF_444)))
            return NativeFail("movie_metadata_bounds");
    }
    for (;;) {
        ogg_packet packet;
        const int next = NativePacket(packet);
        if (next < 0) return FALSE;
        if (!next) break;
        if (theora_packet_isheader(&packet)) return NativeFail("unexpected_header");
        if (native_frames == movie_frame_limit) return NativeFail("frame_limit");
        if (theora_packet_iskeyframe(&packet) == 1) {
            if (native_keys.size() == 65536) return NativeFail("key_index_limit");
            native_keys.push_back(native_frames);
        } else if (!native_frames) return NativeFail("first_frame_not_key");
        ++native_frames;
    }
    if (!native_frames || native_keys.empty()) return NativeFail("no_video_frames");
    const u64 duration = u64(native_frames) * t_info.fps_denominator * 1000 / t_info.fps_numerator;
    if (!duration || duration > 0x7fffffffu) return NativeFail("duration_bounds");
    tm_total = u32(duration);
    fpms = (float(t_info.fps_numerator) / float(t_info.fps_denominator)) / 1000.f;
    native_ready = true;
    Reset();
    return native_ready;
}

void CTheoraStream::Reset()
{
    if (!native_ready || !source) { NativeFail("not_loaded"); return; }
    if (native_decoder_live) theora_clear(&t_state);
    native_decoder_live = false;
    ZeroMemory(&t_state, sizeof(t_state));
    ZeroMemory(&t_yuv_buffer, sizeof(t_yuv_buffer));
    if (theora_decode_init(&t_state, &t_info)) {
        NativeAbort("decode_init"); return;
    }
    native_decoder_live = true;
    source->seek(0);
    if (native_stream_live) ogg_stream_clear(&o_stream_state);
    native_stream_live = false;
    ZeroMemory(&o_stream_state, sizeof(o_stream_state));
    ogg_sync_reset(&o_sync_state);
    native_tail = native_steps = 0; native_eos = false;
    native_started = GetTickCount(); d_frame = -1;
    native_error = "ok";
}

BOOL CTheoraStream::Decode(u32 tm_play)
{
    if (!native_ready || !native_decoder_live) return NativeFail("not_loaded");
    if (tm_play >= tm_total) return NativeFail("timestamp_range");
    const u32 target = u32(u64(tm_play) * t_info.fps_numerator / (u64(t_info.fps_denominator) * 1000));
    if (target >= native_frames) return NativeFail("target_range");
    if (d_frame == target) { native_error = "unchanged"; return FALSE; }
    if (d_frame > target) Reset();
    if (!native_ready) return FALSE;
    unsigned low = 0, high = native_keys.size();
    while (low + 1 < high) {
        const unsigned mid = low + (high - low) / 2;
        if (native_keys[mid] <= target) low = mid; else high = mid;
    }
    const u32 key = native_keys[low];
    native_steps = 0; native_started = GetTickCount();
    while (d_frame < target) {
        ogg_packet packet;
        if (NativePacket(packet) != 1) return NativeAbort(native_error);
        if (theora_packet_isheader(&packet)) {
            if (d_frame != -1) { return NativeAbort("decode_header"); }
            continue;
        }
        ++d_frame;
        if (d_frame < key) continue;
        if (d_frame == key && theora_packet_iskeyframe(&packet) != 1) {
            return NativeAbort("key_index_mismatch");
        }
        if (theora_decode_packetin(&t_state, &packet) < 0) {
            return NativeAbort("decode_packet");
        }
    }
    if (theora_decode_YUVout(&t_state, &t_yuv_buffer)) {
        return NativeAbort("decode_yuv");
    }
    const int uw = t_info.pixelformat == OC_PF_444 ? t_info.width : t_info.width / 2;
    const int uh = t_info.pixelformat == OC_PF_420 ? t_info.height / 2 : t_info.height;
    if (!t_yuv_buffer.y || !t_yuv_buffer.u || !t_yuv_buffer.v ||
        t_yuv_buffer.y_width != int(t_info.width) || t_yuv_buffer.y_height != int(t_info.height) ||
        t_yuv_buffer.uv_width != uw || t_yuv_buffer.uv_height != uh ||
        t_yuv_buffer.y_stride < -8192 || t_yuv_buffer.y_stride > 8192 ||
        t_yuv_buffer.uv_stride < -8192 || t_yuv_buffer.uv_stride > 8192 ||
        abs(t_yuv_buffer.y_stride) < t_yuv_buffer.y_width || abs(t_yuv_buffer.uv_stride) < uw) {
        return NativeAbort("yuv_bounds");
    }
    native_error = "ok"; return TRUE;
}

BOOL CTheoraStream::Load(const char* fname)
{
    if (native_ready || source) return NativeFail("already_loaded");
    if (!fname || !*fname || strlen(fname) >= sizeof(string_path)) return NativeFail("filename");
    theora_comment_clear(&t_comment); theora_info_clear(&t_info);
    theora_info_init(&t_info); theora_comment_init(&t_comment);
    native_started = GetTickCount(); native_steps = 0;
    native_error = "ok";
    source = FS.rs_open(NULL, fname);
    if (!source) return NativeFail("open");
    if (source->length() < 42 || source->length() > movie_file_limit) {
        NativeFail("file_size"); NativeClose(); return FALSE;
    }
    if (!ParseHeaders()) { NativeClose(); return FALSE; }
    return TRUE;
}
