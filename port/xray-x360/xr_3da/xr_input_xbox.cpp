#include "stdafx.h"
#pragma hdrstop
#ifdef _XBOX
#include "xr_input.h"
#include "xr_gamepad_bindings_xbox.h"
#include "xr_gamepad_gameplay_xbox.h"
#include "xr_gamepad_tutorial_xbox.h"
#include "xr_user_input_xbox.h"
#include "xrGame/xr_level_controller.h"
#include "xr_ioconsole.h"
#include "IGame_Persistent.h"
#include "IGame_Level.h"
#include <xam.h>
#include "xr_preview_selection_gesture_xbox.h"

bool xr_ui_move_gamepad_cursor(IInputReceiver* receiver, int dx, int dy);
bool xr_ui_gamepad_take_all(IInputReceiver* receiver);
bool xr_ui_gamepad_pda(IInputReceiver* receiver, int tab, int zoom, float x, float y, float seconds);

CInput* pInput=NULL;
IInputReceiver dummyController;
ENGINE_API float psMouseSens=1.f,psMouseSensScale=1.f;
ENGINE_API Flags32 psMouseInvert={FALSE};
ENGINE_API float xr_pad_look_x=1.f;
ENGINE_API float xr_pad_look_y=1.f;
ENGINE_API Flags32 xr_pad_look_acceleration={FALSE};
u32 xr_pad_aim_assist=1;
namespace {
bool exclusive_policy=true;
bool preview_selection_enabled=false;
bool preview_next_pending=false;
xr_preview_selection_gesture_xbox preview_back;
struct TutorialRoute {
    IInputReceiver* tutorial;
    IInputReceiver* receiver;
};
TutorialRoute tutorial_routes[4];

IInputReceiver* gameplay_receiver(IInputReceiver* receiver)
{
    for (unsigned step=0; step<_countof(tutorial_routes); ++step) {
        IInputReceiver* parent=NULL;
        for (unsigned i=0; i<_countof(tutorial_routes); ++i)
            if (tutorial_routes[i].tutorial==receiver){parent=tutorial_routes[i].receiver;break;}
        if (!parent) return receiver;
        receiver=parent;
    }
    return receiver;
}

bool gameplay_layout;
bool gameplay_actions[kLASTACTION];
bool gamepad_motion;
xr_gamepad::Stick movement;
xr_gamepad::LookAcceleration look_acceleration;
unsigned stance;
bool sprint_requested;
xr_gamepad::Layout gameplay_bindings, edited_bindings;
xr_gamepad::Routing binding_router;
xr_gamepad::Capture binding_capture;
bool pad_actions_down[xr_gamepad::ActionCount];
bool editing_bindings;
int capture_action = -1;
IInputReceiver* capture_receiver;
const char* capture_status = "idle";

const unsigned pad_masks[] = {
    XINPUT_GAMEPAD_A, XINPUT_GAMEPAD_B, XINPUT_GAMEPAD_X, XINPUT_GAMEPAD_Y,
    XINPUT_GAMEPAD_LEFT_SHOULDER, XINPUT_GAMEPAD_RIGHT_SHOULDER,
    0x10000, 0x20000, // Trigger bits are separate from XINPUT_GAMEPAD::wButtons.
    XINPUT_GAMEPAD_BACK, XINPUT_GAMEPAD_START, XINPUT_GAMEPAD_LEFT_THUMB, XINPUT_GAMEPAD_RIGHT_THUMB,
    XINPUT_GAMEPAD_DPAD_LEFT, XINPUT_GAMEPAD_DPAD_RIGHT, XINPUT_GAMEPAD_DPAD_UP, XINPUT_GAMEPAD_DPAD_DOWN
};

unsigned pad_bits(WORD buttons, bool left_trigger, bool right_trigger)
{
    const unsigned raw = buttons | (left_trigger ? 0x10000u : 0u) | (right_trigger ? 0x20000u : 0u);
    unsigned bits = 0;
    for (unsigned i=0; i<_countof(pad_masks); ++i)
        if (raw & pad_masks[i])
            bits |= xr_gamepad::pressed_bit(i);
    return bits;
}

void finish_capture(const char* status)
{
    capture_action = -1;
    capture_receiver = NULL;
    capture_status = status;
}

void append_binding_codes(char* text, size_t capacity, const xr_gamepad::Layout& layout)
{
    for (unsigned i=0; i<xr_gamepad::ActionCount; ++i) {
        const size_t offset = strlen(text);
        sprintf_s(text+offset,capacity-offset," %u",layout.code[i]);
    }
}

struct NativeKeyboard {
    WCHAR text[CConsole::MAX_LEN];
    WCHAR initial[CConsole::MAX_LEN];
    XOVERLAPPED operation;
    bool pending;
    IInputReceiver* receiver;
    void* owner;
    xr_xbox_save_name_callback callback;

    bool open(DWORD user, const char* current, unsigned capacity, void* context,
              xr_xbox_save_name_callback on_save_name)
    {
        if (pending || user >= 4 || capacity < 2)
            return false;

        ZeroMemory(initial,sizeof(initial));
        for (unsigned i = 0; i + 1 < capacity && current[i]; ++i) {
            const unsigned char code = current[i];
            if (code < 32 || code > 126) {
                initial[0] = 0;
                break;
            }
            initial[i] = WCHAR(code);
        }

        receiver = pInput->CurrentIR();
        owner = context;
        callback = on_save_name;
        ZeroMemory(text,sizeof(text));
        ZeroMemory(&operation,sizeof(operation));
        const DWORD status = XShowKeyboardUI(user,VKBD_LATIN_FULL,initial,
            callback ? L"Save game" : L"X-Ray Console",
            callback ? L"Enter a save name" : L"Enter a console command",
            text,capacity,&operation);
        pending = status == ERROR_IO_PENDING;
        if (!pending)
            complete(status);
        return status == ERROR_IO_PENDING || status == ERROR_SUCCESS;
    }

    void complete(DWORD status)
    {
        pending = false;
        xr_xbox_save_name_callback on_save_name = callback;
        void* context = owner;
        callback = NULL;
        owner = NULL;
        if (status != ERROR_SUCCESS || !pInput || pInput->CurrentIR() != receiver)
            return;
        char value[CConsole::MAX_LEN];
        unsigned i = 0;
        for (; i+1 < _countof(value) && text[i]; ++i) {
            if (text[i] < 32 || text[i] > 126)
                return;
            value[i] = char(text[i]);
        }
        value[i] = 0;
        if (on_save_name) {
            if (context)
                on_save_name(context,value);
        } else if (Console && Console->bVisible && receiver == Console && i) {
            Console->Execute(value);
        }
    }

    void cancel(void* context)
    {
        if (pending && owner == context) {
            owner = NULL;
            receiver = NULL;
            XCancelOverlapped(&operation);
        }
    }

    void close()
    {
        if (pending) {
            XCancelOverlapped(&operation);
            XGetOverlappedResult(&operation,NULL,TRUE);
            pending = false;
        }
        receiver = NULL;
        callback = NULL;
        owner = NULL;
    }
} keyboard_ui;

void reset_gamepad()
{
    look_acceleration.reset();
    movement.x = movement.y = 0.f;
    gamepad_motion = false;
    sprint_requested = false;
    binding_router.reset();
    ZeroMemory(pad_actions_down,sizeof(pad_actions_down));
    if (capture_action >= 0)
        finish_capture("cancelled");
}
float axis(SHORT value,int deadzone) {
    const int n=int(value),m=n<0?-n:n;
    if(m<=deadzone)return 0.f;
    const float extent=float((n<0?32768:32767)-deadzone);
    return (n<0?-1.f:1.f)*float(m-deadzone)/extent;
}
}
bool xr_xbox_request_save_name(void* owner, const char* current, unsigned capacity,
                              xr_xbox_save_name_callback callback)
{
    if (!gameplay_layout || !pInput || !owner || !current || !callback)
        return false;
    return keyboard_ui.open(pInput->controller_slot_xbox(),current,
        _min(capacity,unsigned(CConsole::MAX_LEN)),owner,callback);
}

void xr_xbox_cancel_save_name(void* owner)
{
    keyboard_ui.cancel(owner);
}

void xr_xbox_autosave_name(char* result, size_t capacity)
{
    char profile[33] = {};
    const u32 user = pInput ? pInput->controller_slot_xbox() : u32(-1);
    if (user < 4 && XUserGetSigninState(user) != eXUserSigninState_NotSignedIn) {
        if (XUserGetName(user,profile,_countof(profile)) != ERROR_SUCCESS)
            profile[0] = 0;
        profile[_countof(profile)-1] = 0;
        for (char* c=profile; *c; ++c) {
            const unsigned char ch=*c;
            if (ch<32 || ch>126 || strchr("/\\:*?\"<>|",ch))
                *c='_';
        }
    }
    strconcat(capacity,result,profile[0] ? profile : "player","_autosave");
}

void xr_gamepad_edit_bindings_xbox(const char* args)
{
    if (!strcmp(args,"begin")) {
        editing_bindings = true;
        edited_bindings = gameplay_bindings;
        finish_capture("idle");
    } else if (editing_bindings && !strcmp(args,"apply")) {
        gameplay_bindings = edited_bindings;
        binding_router.set_layout(gameplay_bindings);
        editing_bindings = false;
        finish_capture("idle");
    } else if (!strcmp(args,"discard")) {
        editing_bindings = false;
        finish_capture("idle");
    } else if (editing_bindings && !strcmp(args,"defaults")) {
        edited_bindings = xr_gamepad::default_layout();
        finish_capture("idle");
    } else if (editing_bindings && !strcmp(args,"stop")) {
        finish_capture("idle");
    } else if (editing_bindings && !strncmp(args,"clear ",6)) {
        char* end = NULL;
        const unsigned long action = strtoul(args+6,&end,10);
        if (end != args+6 && !*end && action < xr_gamepad::ActionCount && action != xr_gamepad::Menu) {
            edited_bindings.assign(unsigned(action),xr_gamepad::Unbound);
            finish_capture("idle");
        }
    } else if (editing_bindings && !strncmp(args,"capture ",8) && pInput) {
        char* end = NULL;
        const unsigned long action = strtoul(args+8,&end,10);
        if (end != args+8 && !*end && action < xr_gamepad::ActionCount) {
            capture_action = int(action);
            capture_receiver = pInput->CurrentIR();
            capture_status = "capture";
            binding_capture.begin();
        }
    }
}

void xr_gamepad_binding_status_xbox(char* status, size_t capacity)
{
    strcpy_s(status,capacity,capture_status);
    append_binding_codes(status,capacity,editing_bindings ? edited_bindings : gameplay_bindings);
}

void xr_gamepad_save_bindings_xbox(IWriter& writer)
{
    char record[192] = "pad_bindings_v2";
    append_binding_codes(record,sizeof(record),gameplay_bindings);
    writer.w_string(record);
}

void xr_gamepad_load_bindings_xbox(const char* record, bool legacy)
{
    xr_gamepad::Layout layout=xr_gamepad::default_layout();
    const unsigned count=legacy ? unsigned(xr_gamepad::LegacyActionCount) : unsigned(xr_gamepad::ActionCount);
    for (unsigned i=0; i<count; ++i) {
        if (*record++ != ' ' || *record < '0' || *record > '9')
            return;
        char* end = NULL;
        const unsigned long gesture = strtoul(record,&end,10);
        if (gesture > xr_gamepad::Unbound || (legacy && gesture == xr_gamepad::Unbound))
            return;
        layout.code[i] = unsigned(gesture);
        record = end;
    }
    if (!*record && layout.valid()) {
        gameplay_bindings = layout;
        binding_router.set_layout(gameplay_bindings);
    }
}

void xr_gamepad_tutorial_forward_xbox(IInputReceiver* tutorial, IInputReceiver* receiver)
{
    TutorialRoute* unused=NULL;
    for (unsigned i=0;i<_countof(tutorial_routes);++i) {
        TutorialRoute& route=tutorial_routes[i];
        if (route.tutorial==tutorial) {
            route.tutorial=receiver?tutorial:NULL;
            route.receiver=receiver;
            return;
        }
        if (!route.tutorial && !unused) unused=&route;
    }
    if (receiver && unused) {
        unused->tutorial=tutorial;
        unused->receiver=receiver;
    }
}

void xr_gamepad_cancel_sprint_xbox()
{
    sprint_requested = false;
}

bool xr_gamepad_movement_xbox(IInputReceiver* level, float& right, float& forward, unsigned& crouch, bool& sprint)
{
    if (!gameplay_layout || !pInput || pInput->CurrentIR() == NULL || gameplay_receiver(pInput->CurrentIR()) != level)
        return false;
    right = gamepad_motion ? movement.x : 0.f;
    forward = gamepad_motion ? movement.y : 0.f;
    crouch = stance;
    sprint = gamepad_motion && sprint_requested;
    return true;
}

void xr_input_enable_preview_selection_xbox(bool enabled) {
    preview_selection_enabled=enabled;
    preview_next_pending=false;
    preview_back.reset();
}
bool xr_input_take_preview_next_xbox() {
    const bool pending=preview_next_pending;
    preview_next_pending=false;
    return pending;
}
void on_error_dialog(bool before) {
    if(pInput&&exclusive_policy)pInput->exclusive_mode(!before);
}
CInput::CInput(BOOL exclusive,int devices):dwCurTime(0),generation(0),
    controller_slot(u32(-1)),initialized_devices(devices&all_device_key),keyboard_acquired(!!(devices&keyboard_device_key)),
    mouse_acquired(!!(devices&mouse_device_key)),active(true),cursor_mode(false),
    exit_requested(false),notifying_deactivate(false),blocked_buttons(0),last_buttons(0) {
    R_ASSERT2(!pInput,"Only one native input owner may be active");
    exclusive_policy=!!exclusive;
    ZeroMemory(tutorial_routes,sizeof(tutorial_routes));
    gameplay_layout = strstr(Core.Params,"-session_gamepad_layout") != NULL;
    stance = 0;
    gameplay_bindings = xr_gamepad::default_layout();
    binding_router.set_layout(gameplay_bindings);
    editing_bindings = false;
    finish_capture("idle");
    mouse_property.mouse_dt=25;
    position[0]=float(Device.dwWidth)/2.f;position[1]=float(Device.dwHeight)/2.f;
    last_triggers[0]=last_triggers[1]=blocked_triggers[0]=blocked_triggers[1]=false;
    clear_state();
    R_ASSERT(QueryPerformanceFrequency(&frequency)&&frequency.QuadPart>0);
    R_ASSERT(QueryPerformanceCounter(&last_counter));
    pInput=this;cbStack.push_back(&dummyController);
    Debug.set_on_dialog(&on_error_dialog);
    Device.seqFrame.Add(this,REG_PRIORITY_HIGH);
    Device.seqAppActivate.Add(this);Device.seqAppDeactivate.Add(this);
    Msg("INPUT_XBOX_READY profile=%s devices=%d",gameplay_layout?"gameplay_gamepad":"default_key_bridge",devices);
}
CInput::~CInput() {
    Device.seqFrame.Remove(this);Device.seqAppActivate.Remove(this);Device.seqAppDeactivate.Remove(this);
    keyboard_ui.close();
    OnAppDeactivate();cbStack.clear();
    if(Debug.get_on_dialog()==&on_error_dialog)Debug.set_on_dialog(NULL);
    if(pInput==this)pInput=NULL;
    Msg("INPUT_XBOX_STOPPED");
}
bool CInput::viewport_valid() const {
    return Device.dwWidth>0&&Device.dwHeight>0&&Device.dwWidth<=16384&&Device.dwHeight<=16384;
}
void CInput::clear_state() {
    ZeroMemory(keys,sizeof(keys));ZeroMemory(buttons,sizeof(buttons));ZeroMemory(offs,sizeof(offs));
    ZeroMemory(moving,sizeof(moving));ZeroMemory(stopped_at,sizeof(stopped_at));
    fraction[0]=fraction[1]=0.f;
    reset_gamepad();
    ZeroMemory(gameplay_actions,sizeof(gameplay_actions));
}
void CInput::block_held() {
    blocked_buttons|=last_buttons;
    for(unsigned i=0;i<2;++i)blocked_triggers[i]=blocked_triggers[i]||last_triggers[i];
}
void CInput::notify_deactivate() {
    // A release callback may change focus again. The old receiver must be
    // notified once; the nested transition owns the resulting focus.
    if(notifying_deactivate)return;
    notifying_deactivate=true;
    IInputReceiver* receiver = CurrentIR();
    const u32 token = generation;
    if (receiver && gameplay_layout) {
        for (int index=0; index<kLASTACTION && token==generation; ++index) {
            if (!gameplay_actions[index]) continue;
            gameplay_actions[index] = false;
            receiver->IR_OnKeyboardRelease(xr_gamepad_action_key_base+index);
        }
    }
    if (receiver && token==generation) receiver->IR_OnDeactivate();
    notifying_deactivate=false;
}
IInputReceiver* CInput::CurrentIR() { return cbStack.empty()?NULL:cbStack.back(); }
BOOL CInput::iGetAsyncKeyState(int key) { return key>=0&&key<COUNT_KB_BUTTONS?keys[key]:FALSE; }
BOOL CInput::iGetAsyncBtnState(int button) { return button>=0&&button<COUNT_MOUSE_BUTTONS?buttons[button]:FALSE; }
void CInput::iCapture(IInputReceiver* receiver) {
    R_ASSERT2(receiver,"Cannot capture a null receiver");
    if(!receiver||CurrentIR()==receiver)return;
    const u32 token=++generation;
    notify_deactivate();
    if(token!=generation)return;
    clear_state();block_held();
    xr_vector<IInputReceiver*>::iterator old=std::find(cbStack.begin(),cbStack.end(),receiver);
    if(old!=cbStack.end())cbStack.erase(old);
    cbStack.push_back(receiver);receiver->IR_OnActivate();
}
void CInput::iRelease(IInputReceiver* receiver) {
    if(!receiver||receiver==&dummyController)return;
    xr_vector<IInputReceiver*>::iterator found=std::find(cbStack.begin(),cbStack.end(),receiver);
    if(found==cbStack.end())return;
    if(receiver!=CurrentIR()){cbStack.erase(found);return;}
    const u32 token=++generation;notify_deactivate();
    if(token!=generation)return;
    cbStack.pop_back();
    clear_state();block_held();
    if(CurrentIR())CurrentIR()->IR_OnActivate();
}
void CInput::OnAppDeactivate() {
    const bool checkpoint = active && gameplay_layout;
    ++generation;active=false;
    preview_back.reset();preview_next_pending=false;
    notify_deactivate();
    clear_state();block_held();
    if (checkpoint)
        xr_checkpoint_log_xbox();
}
void CInput::OnAppActivate() {
    ++generation;active=true;clear_state();block_held();
    keyboard_acquired=!!(initialized_devices&keyboard_device_key);
    mouse_acquired=!!(initialized_devices&mouse_device_key);
    R_ASSERT(QueryPerformanceCounter(&last_counter));
    if(CurrentIR())CurrentIR()->IR_OnActivate();
}
void CInput::SetKBDAcquire(BOOL acquire) {
    acquire=acquire&&(initialized_devices&keyboard_device_key);
    if(keyboard_acquired==!!acquire)return;
    ++generation;keyboard_acquired=!!acquire;
    blocked_buttons|=WORD(last_buttons&(gameplay_layout?0xffff:(cursor_mode?XINPUT_GAMEPAD_START:WORD(~XINPUT_GAMEPAD_BACK))));
    if (gameplay_layout && !acquire) { notify_deactivate(); reset_gamepad(); }
    const u32 token=generation;
    for(unsigned i=0;i<COUNT_KB_BUTTONS;++i)if(keys[i]){
        keys[i]=FALSE;if(CurrentIR())CurrentIR()->IR_OnKeyboardRelease(i);
        if(token!=generation)break;
    }
    ZeroMemory(keys,sizeof(keys));
}
void CInput::SetMouseAcquire(BOOL acquire) {
    acquire=acquire&&(initialized_devices&mouse_device_key);
    if(mouse_acquired==!!acquire)return;
    ++generation;mouse_acquired=!!acquire;
    look_acceleration.reset();
    if(cursor_mode)blocked_buttons|=WORD(last_buttons&(XINPUT_GAMEPAD_A|XINPUT_GAMEPAD_B));
    if(!cursor_mode || gameplay_layout)for(unsigned i=0;i<2;++i)blocked_triggers[i]=blocked_triggers[i]||last_triggers[i];
    const u32 token=generation;
    for(unsigned i=0;i<COUNT_MOUSE_BUTTONS;++i)if(buttons[i]){
        buttons[i]=FALSE;if(CurrentIR())CurrentIR()->IR_OnMouseRelease(i);
        if(token!=generation)break;
    }
    ZeroMemory(buttons,sizeof(buttons));ZeroMemory(offs,sizeof(offs));
    moving[0]=moving[1]=false;fraction[0]=fraction[1]=0;
}
void CInput::SetAllAcquire(BOOL acquire) { SetKBDAcquire(acquire);SetMouseAcquire(acquire); }
void CInput::exclusive_mode(const bool& exclusive) { SetAllAcquire(exclusive); }
void CInput::cursor_mode_xbox(bool enabled) {
    if(cursor_mode==enabled)return;
    const u32 token=++generation;
    cursor_mode=enabled;
    notify_deactivate();
    if(token!=generation)return;
    clear_state();block_held();
    if(CurrentIR())CurrentIR()->IR_OnActivate();
}
void xr_input_cursor_mode_xbox(bool enabled) {
    R_ASSERT2(pInput,"UI cursor requires the actual native input service");
    if(pInput)pInput->cursor_mode_xbox(enabled);
}
void CInput::iGetMousePos_xbox(Ivector2& result) const { result.set(int(position[0]),int(position[1])); }
bool CInput::iSetMousePos_xbox(int x,int y) {
    if(!viewport_valid()){Msg("! INPUT_XBOX reason=invalid_viewport");return false;}
    position[0]=float(x);position[1]=float(y);
    clamp(position[0],0.f,float(Device.dwWidth));clamp(position[1],0.f,float(Device.dwHeight));
    fraction[0]=fraction[1]=0.f;return true;
}
bool CInput::get_dik_name(int key,LPSTR destination,int capacity) {
    if(!destination||capacity<=0||key<0||key>=COUNT_KB_BUTTONS)return false;
    destination[0]=0;
    const unsigned codes[]={DIK_W,DIK_S,DIK_A,DIK_D,DIK_SPACE,DIK_LCONTROL,DIK_F,DIK_I,
        DIK_L,DIK_R,DIK_X,DIK_LSHIFT,DIK_ESCAPE,DIK_1,DIK_2,DIK_3,DIK_4};
    const char* names[]={"Left stick up","Left stick down","Left stick left","Left stick right",
        "A","B","X","Y","LB","RB","Left stick click","Right stick click","Start",
        "D-pad up","D-pad down","D-pad left","D-pad right"};
    for(unsigned i=0;i<sizeof(codes)/sizeof(codes[0]);++i)if(codes[i]==unsigned(key)){
        if(strlen(names[i])>=unsigned(capacity))return false;
        strcpy(destination,names[i]);return true;
    }
    return false;
}
bool CInput::process_gamepad_xbox(const XINPUT_GAMEPAD* pad,u32 milliseconds,float seconds) {
    if(!_finite(seconds)||seconds<0.f||seconds>1.f||!viewport_valid()){
        look_acceleration.reset();
        xr_gamepad_reset_aim_assist_xbox();
        Msg("! INPUT_XBOX reason=invalid_sample_or_viewport");return false;
    }
    XINPUT_GAMEPAD sample;ZeroMemory(&sample,sizeof(sample));if(pad)sample=*pad;
    const WORD previous_pad=last_buttons;
    const bool previous_right_trigger=last_triggers[0], previous_left_trigger=last_triggers[1];
    last_buttons=sample.wButtons;
    last_triggers[0]=sample.bRightTrigger>XINPUT_GAMEPAD_TRIGGER_THRESHOLD;
    last_triggers[1]=sample.bLeftTrigger>XINPUT_GAMEPAD_TRIGGER_THRESHOLD;
    blocked_buttons&=last_buttons;
    for(unsigned i=0;i<2;++i)blocked_triggers[i]=blocked_triggers[i]&&last_triggers[i];
    const WORD pressed=WORD(sample.wButtons&~blocked_buttons);
    const WORD edges=WORD(pressed&~previous_pad);

    const bool main_menu = gameplay_layout && g_pGamePersistent && g_pGamePersistent->m_pMainMenu &&
        g_pGamePersistent->m_pMainMenu->IsActive();
    const bool console_visible = gameplay_layout && Console && Console->bVisible && CurrentIR() == Console;
    const bool accelerate_look = gameplay_layout && xr_pad_look_acceleration.test(1) &&
        active && pad && mouse_acquired && !cursor_mode && !main_menu && !console_visible && !keyboard_ui.pending;
    if (!accelerate_look)
        look_acceleration.reset();
    if (!active || !pad || !mouse_acquired || !keyboard_acquired || cursor_mode ||
        main_menu || console_visible || keyboard_ui.pending || capture_action >= 0 || !gameplay_layout ||
        CurrentIR() != g_pGameLevel)
        xr_gamepad_reset_aim_assist_xbox();
    bool next_actions[kLASTACTION] = {};
    bool pulse_actions[kLASTACTION] = {};
    xr_gamepad::ActionSamples pad_actions = {};
    bool route_gameplay = false;
    if (gameplay_layout) {
        gamepad_motion = false;
        movement.x = movement.y = 0.f;
        if (keyboard_ui.pending) {
            if (XHasOverlappedIoCompleted(&keyboard_ui.operation))
                keyboard_ui.complete(XGetOverlappedResult(&keyboard_ui.operation,NULL,FALSE));
            block_held();
            return true;
        }
        if (capture_action >= 0) {
            if (!active || !pad || !main_menu || CurrentIR() != capture_receiver) {
                finish_capture("cancelled");
            } else {
                const int gesture = binding_capture.sample(pad_bits(last_buttons,last_triggers[1],
                    last_triggers[0]),milliseconds);
                if (gesture != xr_gamepad::Capture::Pending) {
                    if (gesture == xr_gamepad::Capture::Cancelled)
                        finish_capture("cancelled");
                    else
                        if (edited_bindings.code[capture_action]==xr_gamepad::Unbound &&
                            edited_bindings.code[xr_gamepad::Menu]==unsigned(gesture))
                            finish_capture("reserved");
                        else
                            finish_capture(edited_bindings.assign(capture_action,unsigned(gesture)) ? "swapped" : "assigned");
                }
            }
            block_held();
            return true;
        }
        if (active && pad && Console && main_menu && (edges & XINPUT_GAMEPAD_BACK)) {
            if (Console->bVisible) Console->Hide();
            else Console->Show();
            return true;
        }
        if (active && pad && console_visible && (edges & XINPUT_GAMEPAD_A)) {
            keyboard_ui.open(controller_slot,"",CConsole::MAX_LEN,NULL,NULL);
            block_held();
            return true;
        }
        if (!active || !pad || cursor_mode || console_visible || main_menu || !keyboard_acquired) {
            sprint_requested = false;
            binding_router.reset();
            ZeroMemory(pad_actions_down,sizeof(pad_actions_down));
        } else {
            movement = xr_gamepad::radial(sample.sThumbLX,sample.sThumbLY,XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE);
            gamepad_motion = true;
            route_gameplay = true;
            pad_actions = binding_router.sample(pad_bits(pressed,
                last_triggers[1]&&!blocked_triggers[1],last_triggers[0]&&!blocked_triggers[0]),milliseconds);
            if (pad_actions.pressed(xr_gamepad::Crouch,pad_actions_down))
                stance = (stance+1)%3;
            if (stance || !movement.forward_cone() || pad_actions.down[xr_gamepad::Fire] ||
                pad_actions.down[xr_gamepad::Aim] || pad_actions.pulse[xr_gamepad::Fire] ||
                pad_actions.pulse[xr_gamepad::Aim])
                sprint_requested = false;
            else if (pad_actions.pressed(xr_gamepad::Sprint,pad_actions_down))
                sprint_requested = !sprint_requested;
            const EGameActions actions[] = {kJUMP, kNOTBINDED, kNOTBINDED, kUSE, kWPN_RELOAD,
                kNOTBINDED, kWPN_FIRE, kWPN_ZOOM, kPREV_SLOT, kNEXT_SLOT, kWPN_NEXT, kWPN_FIREMODE_NEXT,
                kWPN_FUNC, kWPN_4, kTORCH, kNIGHT_VISION, kINVENTORY, kACTIVE_JOBS, kNOTBINDED,
                kQUICK_SAVE, kQUICK_LOAD, kL_LOOKOUT, kR_LOOKOUT, kUSE_MEDKIT, kUSE_BANDAGE,
                kDROP, kSCREENSHOT, kMAP, kCONTACTS, kWPN_ZOOM_INC, kWPN_ZOOM_DEC};
            static_assert(_countof(actions) == xr_gamepad::ActionCount, "Every bindable action needs a key");
            for (unsigned i=0; i<_countof(actions); ++i) {
                const EGameActions action = actions[i];
                if (action == kNOTBINDED)
                    continue;
                if (mouse_acquired || (action != kWPN_FIRE && action != kWPN_ZOOM)) {
                    next_actions[action] = pad_actions.down[i];
                    pulse_actions[action] = pad_actions.pulse[i];
                }
            }
            if (pad_actions.pressed(xr_gamepad::Holster,pad_actions_down)) {
                const int action = xr_gamepad_holster_action_xbox(gameplay_receiver(CurrentIR()));
                if (action >= 0 && action < kLASTACTION)
                    pulse_actions[action] = true;
            }
            CopyMemory(pad_actions_down,pad_actions.down,sizeof(pad_actions_down));
        }
    }
    BOOL next_keys[COUNT_KB_BUTTONS]={FALSE},next_buttons[COUNT_MOUSE_BUTTONS]={FALSE};
    float x=0,y=0;
    if(preview_selection_enabled && !gameplay_layout){
        const bool connected=active&&pad;
        const xr_preview_selection_gesture_xbox::action choice=preview_back.sample(connected,
            (last_buttons&XINPUT_GAMEPAD_BACK)!=0,!cursor_mode&&keyboard_acquired,milliseconds);
        if(!connected || choice==xr_preview_selection_gesture_xbox::quit_title)preview_next_pending=false;
        if(choice==xr_preview_selection_gesture_xbox::next_location)preview_next_pending=true;
        if(choice==xr_preview_selection_gesture_xbox::quit_title)exit_requested=true;
    }
    if(active&&pad){
        if(!gameplay_layout && !preview_selection_enabled && (pressed&XINPUT_GAMEPAD_BACK)!=0)exit_requested=true;
        if(keyboard_acquired){
            next_keys[DIK_ESCAPE]=route_gameplay ?
                (pad_actions.down[xr_gamepad::Menu] || pad_actions.pulse[xr_gamepad::Menu]) :
                !!(pressed&XINPUT_GAMEPAD_START);
            if(!cursor_mode && !gameplay_layout){
                next_keys[DIK_W]=sample.sThumbLY>XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE;
                next_keys[DIK_S]=sample.sThumbLY<-XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE;
                next_keys[DIK_D]=sample.sThumbLX>XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE;
                next_keys[DIK_A]=sample.sThumbLX<-XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE;
                const WORD masks[]={XINPUT_GAMEPAD_A,XINPUT_GAMEPAD_B,XINPUT_GAMEPAD_X,XINPUT_GAMEPAD_Y,
                    XINPUT_GAMEPAD_LEFT_SHOULDER,XINPUT_GAMEPAD_RIGHT_SHOULDER,
                    XINPUT_GAMEPAD_LEFT_THUMB,XINPUT_GAMEPAD_RIGHT_THUMB,
                    XINPUT_GAMEPAD_DPAD_UP,XINPUT_GAMEPAD_DPAD_DOWN,XINPUT_GAMEPAD_DPAD_LEFT,XINPUT_GAMEPAD_DPAD_RIGHT};
                const unsigned codes[]={DIK_SPACE,DIK_LCONTROL,DIK_F,DIK_I,DIK_L,DIK_R,DIK_X,DIK_LSHIFT,DIK_1,DIK_2,DIK_3,DIK_4};
                for(unsigned i=0;i<12;++i)next_keys[codes[i]]=!!(pressed&masks[i]);
            }
        }
        if(mouse_acquired && !console_visible){
            if(cursor_mode){
                bool pda_map=false;
                if (gameplay_layout && !main_menu) {
                    const xr_gamepad::Stick right=xr_gamepad::radial(sample.sThumbRX,sample.sThumbRY,
                        XINPUT_GAMEPAD_RIGHT_THUMB_DEADZONE);
                    const int tab=int(!!(edges&XINPUT_GAMEPAD_RIGHT_SHOULDER))-int(!!(edges&XINPUT_GAMEPAD_LEFT_SHOULDER));
                    const int zoom=int(last_triggers[0]&&!blocked_triggers[0]&&!previous_right_trigger)-
                        int(last_triggers[1]&&!blocked_triggers[1]&&!previous_left_trigger);
                    pda_map=xr_ui_gamepad_pda(CurrentIR(),tab,zoom,right.x,right.y,seconds);
                }
                next_buttons[0]=(pressed&XINPUT_GAMEPAD_A) || (!pda_map && gameplay_layout && last_triggers[0]&&!blocked_triggers[0]);
                next_buttons[1]=(pressed&XINPUT_GAMEPAD_B) || (!pda_map && gameplay_layout && last_triggers[1]&&!blocked_triggers[1]);
                x=axis(sample.sThumbLX,XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE);
                y=-axis(sample.sThumbLY,XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE);
            }else{
                if (!gameplay_layout)
                    for(unsigned i=0;i<2;++i)next_buttons[i]=last_triggers[i]&&!blocked_triggers[i];
                if (gameplay_layout) {
                    xr_gamepad::Stick look = xr_gamepad::radial(sample.sThumbRX,sample.sThumbRY,XINPUT_GAMEPAD_RIGHT_THUMB_DEADZONE);
                    const float deflection = sqrtf(look.x * look.x + look.y * look.y);
                    const bool aim_locked = route_gameplay && xr_gamepad_update_aim_assist_xbox(
                        CurrentIR(), deflection, pad_actions.down[xr_gamepad::Aim], milliseconds, seconds);
                    if (aim_locked)
                        look_acceleration.reset();
                    else if (accelerate_look)
                        look = look_acceleration.sample(look,milliseconds);
                    x=look.x*xr_pad_look_x;
                    y=-look.y*xr_pad_look_y;
                } else {
                    x=axis(sample.sThumbRX,XINPUT_GAMEPAD_RIGHT_THUMB_DEADZONE);
                    y=-axis(sample.sThumbRY,XINPUT_GAMEPAD_RIGHT_THUMB_DEADZONE);
                }
            }
        }
    }
    dwCurTime=milliseconds;offs[0]=offs[1]=offs[2]=0;
    const float velocity[2]={x*800.f*seconds,y*800.f*seconds};
    for(unsigned i=0;i<2;++i){
        offs[i]=xr_gamepad::mouse_counts(i?y:x,seconds,fraction[i]);
        // Gameplay look is relative. Keep the last UI pointer position while it is hidden.
        if(cursor_mode){
            position[i]+=velocity[i];
            clamp(position[i],0.f,float(i?Device.dwHeight:Device.dwWidth));
        }
    }
    const u32 token=generation;
    for(unsigned i=0;i<COUNT_KB_BUTTONS;++i){
        const BOOL previous=keys[i];keys[i]=next_keys[i];
        if(previous!=keys[i]){
            if(keys[i])CurrentIR()->IR_OnKeyboardPress(i);else CurrentIR()->IR_OnKeyboardRelease(i);
            if(token!=generation)return true;
        }
        if(keys[i]){CurrentIR()->IR_OnKeyboardHold(i);if(token!=generation)return true;}
    }

    if (gameplay_layout) {
        for (int index=0; index<kLASTACTION; ++index) {
            if (gameplay_actions[index] == next_actions[index])
                continue;
            gameplay_actions[index] = next_actions[index];
            if (next_actions[index]) CurrentIR()->IR_OnKeyboardPress(xr_gamepad_action_key_base+index);
            else CurrentIR()->IR_OnKeyboardRelease(xr_gamepad_action_key_base+index);
            if (token != generation) return true;
        }
        for (int action=kWPN_FIRE; action<=kWPN_ZOOM; ++action) {
            if (gameplay_actions[action]) {
                CurrentIR()->IR_OnKeyboardHold(xr_gamepad_action_key_base+action);
                if (token != generation) return true;
            }
        }
        for (int action=0; action<kLASTACTION; ++action) {
            if (!pulse_actions[action] || gameplay_actions[action]) continue;
            const int key = xr_gamepad_action_key_base+action;
            CurrentIR()->IR_OnKeyboardPress(key);
            if (token != generation) return true;
            CurrentIR()->IR_OnKeyboardRelease(key);
            if (token != generation) return true;
        }
    }
    if (gameplay_layout && active && pad && cursor_mode && mouse_acquired && !console_visible &&
        !buttons[0] && !buttons[1] && !next_buttons[0] && !next_buttons[1]) {
        int dx = 0, dy = 0;
        switch (edges & (XINPUT_GAMEPAD_DPAD_LEFT | XINPUT_GAMEPAD_DPAD_RIGHT |
                        XINPUT_GAMEPAD_DPAD_UP | XINPUT_GAMEPAD_DPAD_DOWN)) {
        case XINPUT_GAMEPAD_DPAD_LEFT:  dx = -1; break;
        case XINPUT_GAMEPAD_DPAD_RIGHT: dx =  1; break;
        case XINPUT_GAMEPAD_DPAD_UP:    dy = -1; break;
        case XINPUT_GAMEPAD_DPAD_DOWN:  dy =  1; break;
        }
        if ((edges & XINPUT_GAMEPAD_Y) && xr_ui_gamepad_take_all(CurrentIR()))
            offs[0] = offs[1] = 0;
        else if ((dx || dy) && xr_ui_move_gamepad_cursor(CurrentIR(), dx, dy))
            offs[0] = offs[1] = 0;
        if (token != generation) return true;
    }
    for(unsigned i=0;i<COUNT_MOUSE_BUTTONS;++i){
        const BOOL previous=buttons[i];buttons[i]=next_buttons[i];
        if(previous!=buttons[i]){
            if(buttons[i])CurrentIR()->IR_OnMousePress(i);else CurrentIR()->IR_OnMouseRelease(i);
        }else if(buttons[i])CurrentIR()->IR_OnMouseHold(i);
        if(token!=generation)return true;
    }
    if(offs[0]||offs[1]){CurrentIR()->IR_OnMouseMove(offs[0],offs[1]);if(token!=generation)return true;}
    for(unsigned i=0;i<2;++i){
        if(offs[i]){moving[i]=true;stopped_at[i]=milliseconds;}
        else if(moving[i]&&u32(milliseconds-stopped_at[i])>=mouse_property.mouse_dt){
            moving[i]=false;CurrentIR()->IR_OnMouseStop(i?4:0,0);
            if(token!=generation)return true;
        }
    }
    return true;
}
void CInput::OnFrame() {
    LARGE_INTEGER now;R_ASSERT(QueryPerformanceCounter(&now));
    double elapsed=double(now.QuadPart-last_counter.QuadPart)/double(frequency.QuadPart);
    last_counter=now;
    const double max_span=gameplay_layout?.25:.1;
    if(elapsed<0)elapsed=0;if(elapsed>max_span)elapsed=max_span;
    XINPUT_STATE state;bool connected=false;
    if(controller_slot<4)connected=XInputGetState(controller_slot,&state)==ERROR_SUCCESS;
    if(controller_slot<4&&!connected){
        controller_slot=u32(-1);
        R_ASSERT(process_gamepad_xbox(NULL,GetTickCount(),float(elapsed)));
        return;
    }
    if(!connected){
        controller_slot=u32(-1);
        for(DWORD i=0;i<4;++i)if(XInputGetState(i,&state)==ERROR_SUCCESS){controller_slot=i;connected=true;break;}
    }
    R_ASSERT(process_gamepad_xbox(connected?&state.Gamepad:NULL,GetTickCount(),float(elapsed)));
}
#endif
