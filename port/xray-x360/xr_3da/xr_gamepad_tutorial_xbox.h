#pragma once

#ifdef _XBOX
class IInputReceiver;
void xr_gamepad_tutorial_forward_xbox(IInputReceiver* tutorial, IInputReceiver* receiver);
#endif
