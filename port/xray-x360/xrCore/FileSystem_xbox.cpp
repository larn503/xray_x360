#include "stdafx.h"

#ifdef _XBOX
XRCORE_API EFS_Utils* xr_EFS = 0;

EFS_Utils::EFS_Utils() {}
EFS_Utils::~EFS_Utils() {}

xr_string EFS_Utils::ChangeFileExt(LPCSTR src, LPCSTR ext)
{
    xr_string result(src);
    const char* dot = strrchr(src, '.');
    if (dot) result.resize(dot - src);
    result += ext;
    return result;
}

xr_string EFS_Utils::ChangeFileExt(const xr_string& src, LPCSTR ext)
{
    return ChangeFileExt(src.c_str(), ext);
}
#endif
