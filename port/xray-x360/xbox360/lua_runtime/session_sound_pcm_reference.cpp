#include "../../xrCore/xrCore.h"

// This executes the unchanged real x86 iFloor used by the Windows sound source.
// It consumes already independently decoded float32 PCM, not native sound output.
int main(int argc,char** argv)
{
    if(argc!=3)return 2;
    FILE* input=fopen(argv[1],"rb");if(!input)return 3;
    FILE* output=fopen(argv[2],"wb");if(!output){fclose(input);return 4;}
    u32 count=0,differences=0;float value;
    while(fread(&value,sizeof(value),1,input)==1){
        const float scaled=value*32768.f;
        int sample=iFloor(scaled);clamp(sample,-32768,32767);
        int mathematical=int(floorf(scaled));clamp(mathematical,-32768,32767);
        if(sample!=mathematical)++differences;
        const u16 bits=u16(short(sample));fputc(bits&255,output);fputc(bits>>8,output);++count;
    }
    const bool good=!ferror(input) && !ferror(output);fclose(input);
    const int closed=fclose(output);
    printf("WINDOWS_SOUND_PCM samples=%u floor_differences=%u negative_integral=%d\n",count,differences,iFloor(-7946.f));
    return good && !closed?0:1;
}
