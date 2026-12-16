// Host-only diagnostic tool. Native Xbox engine code does not depend on it.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <audiopolicy.h>
#include <mmsystem.h>
#include <wrl/client.h>
#include <cstdio>
#include <cmath>
#include <vector>
#include <string>

using Microsoft::WRL::ComPtr;
static HRESULT failure=S_OK;
static bool good(HRESULT hr,const char* stage){
    if(FAILED(hr)){failure=hr;printf("ERROR stage=%s hr=%08lx\n",stage,(unsigned long)hr);fflush(stdout);return false;}return true;
}
static bool quiet(IAudioSessionManager2* manager,DWORD allowed,DWORD& other){
    ComPtr<IAudioSessionEnumerator> list;if(!good(manager->GetSessionEnumerator(&list),"sessions"))return false;
    int count=0;if(!good(list->GetCount(&count),"session_count"))return false;
    for(int i=0;i<count;++i){ComPtr<IAudioSessionControl> control;ComPtr<IAudioSessionControl2> details;AudioSessionState state;
        if(!good(list->GetSession(i,&control),"session")||!good(control.As(&details),"session_details")||!good(control->GetState(&state),"session_state"))return false;
        if(state!=AudioSessionStateActive)continue;DWORD pid=0;if(!good(details->GetProcessId(&pid),"session_pid"))return false;
        if(pid!=GetCurrentProcessId()&&(!allowed||pid!=allowed)){other=pid;return false;}
    }return true;
}
static void word(FILE* f,DWORD v){for(int i=0;i<4;++i)fputc((v>>(i*8))&255,f);}
static void short_word(std::vector<BYTE>& b,WORD v){b.push_back(BYTE(v));b.push_back(BYTE(v>>8));}
static void long_word(std::vector<BYTE>& b,DWORD v){for(int i=0;i<4;++i)b.push_back(BYTE(v>>(i*8)));}
static std::vector<BYTE> tone(){
    std::vector<BYTE> b;const DWORD frames=48000,data=frames*2;
    for(char c:std::string("RIFF"))b.push_back(BYTE(c));long_word(b,36+data);
    for(char c:std::string("WAVEfmt "))b.push_back(BYTE(c));long_word(b,16);short_word(b,1);short_word(b,1);long_word(b,48000);long_word(b,96000);short_word(b,2);short_word(b,16);
    for(char c:std::string("data"))b.push_back(BYTE(c));long_word(b,data);
    for(DWORD i=0;i<frames;++i)short_word(b,WORD(short(8192.0*sin(6.283185307179586*997.0*double(i)/48000.0))));return b;
}
int wmain(int argc,wchar_t** argv){
    if(argc!=5){printf("Usage: audio_loopback_capture output.wav allowed_pid seconds self_test_0_or_1\n");return 2;}
    const DWORD allowed=wcstoul(argv[2],NULL,10);const DWORD seconds=wcstoul(argv[3],NULL,10);const bool self=wcstoul(argv[4],NULL,10)!=0;
    if(!seconds||seconds>15||(!self&&!allowed))return 2;
    if(!good(CoInitializeEx(NULL,COINIT_MULTITHREADED),"COM"))return 3;
    int result=1;
    {ComPtr<IMMDeviceEnumerator> enumerator;ComPtr<IMMDevice> device;ComPtr<IAudioClient> client;ComPtr<IAudioCaptureClient> capture;ComPtr<IAudioSessionManager2> sessions;
    WAVEFORMATEX* format=NULL;FILE* file=NULL;bool started=false;std::vector<BYTE> authored;DWORD other=0;UINT64 frames=0;DWORD packets=0,silent=0,discontinuities=0;
    do{
        if(!good(CoCreateInstance(__uuidof(MMDeviceEnumerator),NULL,CLSCTX_ALL,IID_PPV_ARGS(&enumerator)),"enumerator"))break;
        if(!good(enumerator->GetDefaultAudioEndpoint(eRender,eConsole,&device),"default_render"))break;
        if(!good(device->Activate(__uuidof(IAudioSessionManager2),CLSCTX_ALL,NULL,reinterpret_cast<void**>(sessions.GetAddressOf())),"session_manager"))break;
        if(!quiet(sessions.Get(),allowed,other)){printf("BLOCKED other_active_session_pid=%lu\n",other);result=4;break;}
        if(!good(device->Activate(__uuidof(IAudioClient),CLSCTX_ALL,NULL,reinterpret_cast<void**>(client.GetAddressOf())),"audio_client"))break;
        if(!good(client->GetMixFormat(&format),"mix_format"))break;
        printf("FORMAT tag=%u channels=%u rate=%lu bits=%u align=%u extra=%u allowed_pid=%lu self_test=%u\n",format->wFormatTag,format->nChannels,format->nSamplesPerSec,format->wBitsPerSample,format->nBlockAlign,format->cbSize,allowed,self?1:0);fflush(stdout);
        if(!good(client->Initialize(AUDCLNT_SHAREMODE_SHARED,AUDCLNT_STREAMFLAGS_LOOPBACK,2000000,0,format,NULL),"initialize_loopback"))break;
        if(!good(client->GetService(IID_PPV_ARGS(&capture)),"capture_client"))break;
        if(_wfopen_s(&file,argv[1],L"wb")||!file){printf("ERROR stage=output_file\n");break;}
        const DWORD fmtbytes=sizeof(WAVEFORMATEX)+format->cbSize;
        fwrite("RIFF",1,4,file);word(file,0);fwrite("WAVEfmt ",1,8,file);word(file,fmtbytes);fwrite(format,1,fmtbytes,file);
        if(fmtbytes&1)fputc(0,file);fwrite("data",1,4,file);const long size_at=ftell(file);word(file,0);const long data_at=ftell(file);
        if(!good(client->Start(),"start_loopback"))break;started=true;
        if(self){authored=tone();if(!PlaySoundW(reinterpret_cast<LPCWSTR>(authored.data()),NULL,SND_MEMORY|SND_ASYNC|SND_NODEFAULT)){printf("ERROR stage=self_tone\n");break;}}
        const ULONGLONG until=GetTickCount64()+seconds*1000;bool valid=true;
        while(GetTickCount64()<until&&valid){
            Sleep(5);if(!quiet(sessions.Get(),allowed,other)){printf("BLOCKED other_active_session_pid=%lu\n",other);result=4;valid=false;break;}
            UINT32 pending=0;if(!good(capture->GetNextPacketSize(&pending),"packet_size")){valid=false;break;}
            while(pending&&valid){BYTE* bytes=NULL;UINT32 count=0;DWORD flags=0;
                if(!good(capture->GetBuffer(&bytes,&count,&flags,NULL,NULL),"get_packet")){valid=false;break;}
                const size_t size=size_t(count)*format->nBlockAlign;
                if(flags&AUDCLNT_BUFFERFLAGS_SILENT){std::vector<BYTE> zeros(size);fwrite(zeros.data(),1,size,file);++silent;}
                else if(!bytes||fwrite(bytes,1,size,file)!=size){valid=false;printf("ERROR stage=packet_write\n");}
                frames+=count;++packets;if(flags&AUDCLNT_BUFFERFLAGS_DATA_DISCONTINUITY)++discontinuities;
                if(!good(capture->ReleaseBuffer(count),"release_packet"))valid=false;
                if(!good(capture->GetNextPacketSize(&pending),"packet_size"))valid=false;
            }
        }
        if(started){good(client->Stop(),"stop_loopback");started=false;}
        const long end=ftell(file);fseek(file,4,SEEK_SET);word(file,DWORD(end-8));fseek(file,size_at,SEEK_SET);word(file,DWORD(end-data_at));
        if(valid&&SUCCEEDED(failure)&&frames)result=0;
    }while(false);
    if(self)PlaySoundW(NULL,NULL,0);if(started)client->Stop();if(file)fclose(file);if(format)CoTaskMemFree(format);
    printf("CAPTURE_RESULT code=%d frames=%llu packets=%lu silent_packets=%lu discontinuities=%lu guard_other_pid=%lu scope=digital_endpoint_loopback\n",result,(unsigned long long)frames,packets,silent,discontinuities,other);fflush(stdout);
    }CoUninitialize();return result;
}
