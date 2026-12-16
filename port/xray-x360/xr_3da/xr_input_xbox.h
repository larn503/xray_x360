#pragma once
#ifdef _XBOX
#include "legacy_input_codes_xbox.h"
#include "IInputReceiver.h"

const int mouse_device_key=1, keyboard_device_key=2;
const int all_device_key=mouse_device_key|keyboard_device_key;
const int default_key=all_device_key;

// Native input implements the original receiver API; no DirectInput objects.
class ENGINE_API CInput:public pureFrame,public pureAppActivate,public pureAppDeactivate {
public:
    enum { COUNT_MOUSE_BUTTONS=3,COUNT_MOUSE_AXIS=3,COUNT_KB_BUTTONS=256 };
    struct sxr_mouse { u32 mouse_dt; } mouse_property;
    u32 dwCurTime;
    CInput(BOOL exclusive=TRUE,int devices=default_key);
    ~CInput();
    void SetAllAcquire(BOOL acquire=TRUE);
    void SetMouseAcquire(BOOL acquire);
    void SetKBDAcquire(BOOL acquire);
    void iCapture(IInputReceiver* receiver);
    void iRelease(IInputReceiver* receiver);
    BOOL iGetAsyncKeyState(int key);
    BOOL iGetAsyncBtnState(int button);
    void iGetLastMouseDelta(Ivector2& result) { result.set(offs[0],offs[1]); }
    IInputReceiver* CurrentIR();
    virtual void OnFrame();
    virtual void OnAppActivate();
    virtual void OnAppDeactivate();
    void exclusive_mode(const bool& exclusive);
    bool get_dik_name(int key,LPSTR destination,int capacity);
    void iGetMousePos_xbox(Ivector2& position) const;
    bool iSetMousePos_xbox(int x,int y);
    void cursor_mode_xbox(bool enabled);
    bool exit_requested_xbox() const { return exit_requested; }
    u32 controller_slot_xbox() const { return controller_slot; }
protected:
    // The real poller feeds this bounded sample path. Component tests may feed
    // declared samples here; that is not physical-controller acceptance.
    bool process_gamepad_xbox(const XINPUT_GAMEPAD* pad,u32 milliseconds,float seconds);
private:
    BOOL keys[COUNT_KB_BUTTONS],buttons[COUNT_MOUSE_BUTTONS];
    int offs[COUNT_MOUSE_AXIS];
    u32 stopped_at[2],generation,controller_slot;
    int initialized_devices;
    bool moving[2],keyboard_acquired,mouse_acquired,active,cursor_mode,exit_requested;
    bool notifying_deactivate;
    bool blocked_triggers[2],last_triggers[2];
    WORD blocked_buttons,last_buttons;
    float position[2],fraction[2];
    LARGE_INTEGER frequency,last_counter;
    xr_vector<IInputReceiver*> cbStack;
    void clear_state();
    void block_held();
    void notify_deactivate();
    bool viewport_valid() const;
};
extern ENGINE_API float xr_pad_look_x;
extern ENGINE_API float xr_pad_look_y;
extern ENGINE_API Flags32 xr_pad_look_acceleration;
extern ENGINE_API CInput* pInput;
void xr_input_cursor_mode_xbox(bool enabled);
#endif
