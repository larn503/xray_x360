#pragma once
#ifdef _XBOX
// Called by the genuine CApplication quit handler after its own event cleanup.
// Does not replace disconnect/quit events or tear down engine owners.
void xr_device_request_exit_xbox(const char* reason);
#endif
