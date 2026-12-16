#include "../xrCore/xrCore.h"

#ifdef _XBOX
// Shared console/UI storage; the original Windows owner stays in GameSpy_GCD_Client.cpp.
typedef char xr_console_key_string64[(sizeof(string64)==64)?1:-1];
string64 gsCDKey = "";
#endif
