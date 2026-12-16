#pragma once

#include "xr_gamepad_math_xbox.h"

namespace xr_gamepad {
enum Button {
    A, B, X, Y, LB, RB, LT, RT, Back, Start, LS, RS, Left, Right, Up, Down,
    ButtonCount
};

enum Action {
    Jump, Sprint, Crouch, Use, Reload, Holster, Fire, Aim, Previous, Next,
    Ammo, FireMode, Launcher, Grenade, Torch, NightVision, Inventory, Pda, Menu,
    QuickSave, QuickLoad, LeanLeft, LeanRight, Medkit, Bandage, Drop, Screenshot,
    Map, Contacts, ZoomIn, ZoomOut,
    ActionCount
};

enum { HoldBit = 32, Unbound = 255, LegacyActionCount = Menu + 1 };

inline bool valid_gesture(unsigned gesture)
{
    return (gesture & ~HoldBit) < ButtonCount && gesture != (HoldBit | Back);
}

inline unsigned pressed_bit(unsigned button) { return 1u << button; }

struct Layout {
    unsigned code[ActionCount];

    bool assign(unsigned action, unsigned gesture)
    {
        if (gesture == Unbound) {
            if (action != Menu) code[action] = Unbound;
            return false;
        }
        for (unsigned i=0; i<ActionCount; ++i) {
            if (i != action && code[i] == gesture) {
                if (i == Menu && code[action] == Unbound) return false;
                code[i] = code[action];
                code[action] = gesture;
                return true;
            }
        }
        code[action] = gesture;
        return false;
    }

    bool valid() const
    {
        for (unsigned i=0; i<ActionCount; ++i) {
            const unsigned gesture = code[i];
            if (gesture == Unbound && i != Menu) continue;
            if (!valid_gesture(gesture))
                return false;
            for (unsigned j=0; j<i; ++j)
                if (code[j] == gesture)
                    return false;
        }
        return true;
    }
};

inline Layout default_layout()
{
    const Layout layout = {{A, LS, RS, X, B, B | HoldBit, RT, LT, Left, Right,
        Up, Down, Down | HoldBit, RB, LB, LB | HoldBit, Y, Back, Start,
        Unbound, Unbound, Unbound, Unbound, Unbound, Unbound, Unbound, Unbound,
        Unbound, Unbound, Unbound, Unbound}};
    return layout;
}

struct ActionSamples {
    bool down[ActionCount];
    bool pulse[ActionCount];

    bool pressed(Action action, const bool* previous) const
    {
        return pulse[action] || (down[action] && !previous[action]);
    }
};

class Routing {
    unsigned actions[ButtonCount][2];
    TapHold timers[ButtonCount];

public:
    void set_layout(const Layout& layout)
    {
        for (unsigned i=0; i<ButtonCount; ++i)
            actions[i][0] = actions[i][1] = ActionCount;
        for (unsigned i=0; i<ActionCount; ++i) {
            const unsigned code = layout.code[i];
            if (code == Unbound) continue;
            actions[code & ~HoldBit][(code & HoldBit) != 0] = i;
        }
        reset();
    }

    void reset()
    {
        for (unsigned i=0; i<ButtonCount; ++i)
            timers[i].cancel();
    }

    ActionSamples sample(unsigned buttons, unsigned now)
    {
        ActionSamples sample = {};
        for (unsigned i=0; i<ButtonCount; ++i) {
            const bool pressed = (buttons & pressed_bit(i)) != 0;
            const unsigned tap = actions[i][0], hold = actions[i][1];
            if (hold == ActionCount) {
                if (tap != ActionCount)
                    sample.down[tap] = pressed;
                continue;
            }

            const TapHold::Event event = timers[i].sample(pressed,now);
            if (tap != ActionCount)
                sample.pulse[tap] = event == TapHold::Tap;
            sample.down[hold] = pressed && timers[i].fired;
            sample.pulse[hold] = !pressed && event == TapHold::Hold;
        }
        return sample;
    }
};

class Capture {
    enum { ReleaseToArm, Ready, Measuring };
    unsigned phase, button, started;

public:
    enum { Pending = -1, Cancelled = -2 };

    void begin() { phase = ReleaseToArm; }

    int sample(unsigned buttons, unsigned now)
    {
        if (phase == ReleaseToArm) {
            if (!buttons)
                phase = Ready;
            return Pending;
        }

        if (phase == Ready) {
            if (buttons && !(buttons & (buttons-1))) {
                button = 0;
                while (!(buttons & pressed_bit(button)))
                    ++button;
                started = now;
                phase = Measuring;
            } else if (buttons) {
                phase = ReleaseToArm;
            }
            return Pending;
        }

        const unsigned bit = pressed_bit(button);
        if (buttons & ~bit) {
            phase = ReleaseToArm;
            return Pending;
        }
        if (now-started >= TapHold::hold_ms)
            return button == Back ? Cancelled : int(button | HoldBit);
        return (buttons & bit) ? Pending : int(button);
    }
};
}
