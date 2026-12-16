#pragma once

#ifdef _XBOX
enum { xr_gamepad_action_key_base = 0x400 };

class IInputReceiver;
class IWriter;
void xr_gamepad_edit_bindings_xbox(const char* args);
void xr_gamepad_binding_status_xbox(char* status, size_t capacity);
void xr_gamepad_save_bindings_xbox(IWriter& writer);
void xr_gamepad_load_bindings_xbox(const char* record, bool legacy);
void xr_gamepad_cancel_sprint_xbox();
bool xr_gamepad_movement_xbox(IInputReceiver* level, float& right, float& forward, unsigned& crouch, bool& sprint);
int xr_gamepad_holster_action_xbox(const IInputReceiver* receiver);
extern u32 xr_pad_aim_assist;
extern float xr_pad_aim_range_hip, xr_pad_aim_range_ads;
void xr_gamepad_reset_aim_assist_xbox();
bool xr_gamepad_update_aim_assist_xbox(const IInputReceiver* receiver, float deflection, bool aiming,
                                      u32 milliseconds, float seconds);
#endif
