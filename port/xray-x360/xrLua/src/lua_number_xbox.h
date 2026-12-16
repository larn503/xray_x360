#ifndef LUA_NUMBER_XBOX_H
#define LUA_NUMBER_XBOX_H
#ifndef _XBOX
#error Xbox number conversion requires Xenon
#endif
#include <string.h>
#include <ppcintrinsics.h>
typedef char luai_xbox_number_widths[(sizeof(double)==8&&sizeof(int)==4)?1:-1];
/* Match the original MSVC x87 fistp profile after Core selects round-to-nearest.
** Explicit invalid/overflow result avoids PPC's different saturation behavior.
** __fctiw stores its integer result in the low word of an FP register encoding;
** Xenon's big-endian double memory representation places that word at byte4.
*/
__forceinline int luai_xbox_number2int(double value)
{
  double encoded;int result;
  if(!(value<2147483647.5&&value>=-2147483648.5))return (-2147483647-1);
  encoded=__fctiw(value);
  memcpy(&result,(const char*)&encoded+4,4);
  return result;
}
#endif
