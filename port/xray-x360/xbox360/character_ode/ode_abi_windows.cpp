#include <stdint.h>
#include <stdio.h>
#include <ode/ode.h>

int main()
{
    union {float value;unsigned bits;} single;
    union {double value;unsigned words[2];} dbl;
    single.value=dInfinity;dbl.value=_INFINITY8;
    const unsigned order=0x01020304u;
    const bool valid=sizeof(dReal)==4 && sizeof(void*)==4 && sizeof(intP)==4 &&
        sizeof(dVector3)==16 && sizeof(dMatrix3)==48 && single.bits==0x7f800000u &&
        dbl.words[0]==0 && dbl.words[1]==0x7ff00000u && *reinterpret_cast<const unsigned char*>(&order)==4;
    printf("CHARACTER_ODE_WINDOWS_ABI %s real=%u pointer=%u intP=%u vector=%u matrix=%u infinity=%08x double_inf=%08x,%08x first_byte=%u\n",
        valid?"PASS":"FAIL",unsigned(sizeof(dReal)),unsigned(sizeof(void*)),unsigned(sizeof(intP)),
        unsigned(sizeof(dVector3)),unsigned(sizeof(dMatrix3)),single.bits,dbl.words[0],dbl.words[1],unsigned(*reinterpret_cast<const unsigned char*>(&order)));
    return valid?0:1;
}
