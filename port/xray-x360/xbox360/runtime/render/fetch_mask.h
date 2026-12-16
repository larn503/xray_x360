// Accept the XDK's semantic-patched listing. Every vertex fetch must also
// appear in its input declaration patch table. Unknown listing shapes fail closed.
#pragma once
#include <stdio.h>
#include <string.h>
static bool alpha_fetch_proof(const char* text) {
    if(!text || !strstr(text,"xvs_3_0") || !strstr(text,"Input declaration patch table:"))return false;
    struct Fetch {unsigned pc; char name[32]; bool matched;};
    Fetch fetch[64];unsigned used=0,matched=0;
    for(const char* line=text;*line;){
        const char* end=strchr(line,'\n');
        size_t n=end?size_t(end-line):strlen(line);
        if(n>=512)return false;
        char row[512];memcpy(row,line,n);row[n]=0;
        if(strstr(row,"*/") && strstr(row,"vfetch")){
            unsigned pc,reg;char spelling[32],dst[32],src[32],sem[32];
            if(used==64 || sscanf(row," /* %u */ %31s %31[^,], %31[^,], %31s",&pc,spelling,dst,src,sem)!=5 ||
               strcmp(spelling,"vfetch") || sscanf(dst,"r%u",&reg)!=1 || !strchr(src,'.'))return false;
            if(!strcmp(sem,"tangent") || !strcmp(sem,"binormal")){
                const char* mask=strchr(dst,'.');
                if(!mask || strlen(++mask)!=4 || strspn(mask,"w_")!=4)return false;
            }else if(strstr(sem,"tangent") || strstr(sem,"binormal"))return false;
            size_t len=strlen(sem);
            if(len && (sem[len-1]<'0'||sem[len-1]>'9')){
                if(len>=30)return false;
                sem[len]='0';sem[len+1]=0;
            }
            fetch[used].pc=pc;strcpy(fetch[used].name,sem);fetch[used++].matched=false;
        }else if(strstr(row,": dcl_")){
            char sem[32];unsigned number,pc;
            if(sscanf(row," // %u: dcl_%31s at %u",&number,sem,&pc)!=3)return false;
            unsigned i=0;
            while(i<used && fetch[i].pc!=pc)++i;
            if(i==used || strcmp(sem,fetch[i].name) || fetch[i].matched)return false;
            fetch[i].matched=true;++matched;
        }
        line=end?end+1:line+n;
    }
    return used>0 && matched==used;
}
