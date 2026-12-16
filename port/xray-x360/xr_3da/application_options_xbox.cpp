#include "../xrCore/xrCore.h"

#ifdef _XBOX
// Original engine option/initializer from x_ray.cpp; one native monolithic owner.
// Factory and engine consumers share this real state, including later updates.
bool g_dedicated_server = false;
#endif
