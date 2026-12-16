#pragma once

class CellCamera : public CEffectorCam, public IInputReceiver {
    Fvector position;
    float yaw, pitch;
    bool flight_test;
public:
    explicit CellCamera(bool scripted) : CEffectorCam(cefDemo,1.f),
        position(Device.vCameraPosition), flight_test(scripted)
    {
        Device.vCameraDirection.getHP(yaw,pitch);
        if (!flight_test) IR_Capture();
    }
    virtual ~CellCamera() { if (!flight_test && pInput) IR_Release(); }

    static float stick(SHORT input, int dead_zone)
    {
        const int sample = int(input);
        if (sample > dead_zone) return float(sample-dead_zone)/float(32767-dead_zone);
        if (sample < -dead_zone) return float(sample+dead_zone)/float(32768-dead_zone);
        return 0.f;
    }

    virtual BOOL Process(Fvector& p, Fvector& d, Fvector& n, float&, float& far_plane, float&)
    {
        XINPUT_STATE state;
        ZeroMemory(&state,sizeof(state));
        if (!flight_test)
            for (DWORD pad = 0; pad < 4; ++pad) if (XInputGetState(pad,&state) == ERROR_SUCCESS) break;
        const XINPUT_GAMEPAD& input = state.Gamepad;
        const float dt = clampr(Device.fTimeDelta,0.f,.05f);
        yaw -= 2.1f * dt * stick(input.sThumbRX,XINPUT_GAMEPAD_RIGHT_THUMB_DEADZONE);
        pitch = clampr(pitch + 1.7f * dt * stick(input.sThumbRY,XINPUT_GAMEPAD_RIGHT_THUMB_DEADZONE),-1.48f,1.48f);
        if (flight_test) { position.y += 2.f; position.x += 1.f; pitch = -.59f; }
        d.setHP(yaw,pitch);
        Fvector right;
        right.set(-d.z,0.f,d.x).normalize();
        n.crossproduct(right,d).normalize();
        const float speed = 40.f * dt;
        const float forward = stick(input.sThumbLY,XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE);
        const float sideways = stick(input.sThumbLX,XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE);
        position.mad(position,d,speed*forward);
        position.mad(position,right,-speed*sideways);
        const int up = !!(input.wButtons & XINPUT_GAMEPAD_A);
        const int down = !!(input.wButtons & XINPUT_GAMEPAD_B);
        position.y += speed * float(up-down);
        p = position;
        far_plane = 1000.f;
        return TRUE;
    }
};
