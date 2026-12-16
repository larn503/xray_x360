#pragma once

#include <math.h>

namespace xr_gamepad {
struct Stick {
    float x, y;

    bool forward_cone() const
    {
        return y > 0.f && y + .0001f >= fabsf(x);
    }
};

inline Stick radial(short x, short y, int deadzone)
{
    const float dx = x, dy = y;
    const float length = sqrtf(dx*dx + dy*dy);
    Stick stick = {0.f, 0.f};
    if (length <= deadzone)
        return stick;
    const float extent = (length < 32767.f ? length : 32767.f) - deadzone;
    const float factor = extent / ((32767.f-deadzone)*length);
    stick.x = dx*factor;
    stick.y = dy*factor;
    return stick;
}

struct LookAcceleration {
    bool holding;
    unsigned started;

    void reset() { holding = false; }

    Stick sample(Stick stick, unsigned now)
    {
        const float start = .9f;
        const float radius_squared = stick.x*stick.x + stick.y*stick.y;
        if (radius_squared <= start*start) {
            reset();
            return stick;
        }
        if (!holding) {
            holding = true;
            started = now;
        }
        const unsigned ramp_ms = 1000;
        const unsigned elapsed = now-started;
        if (elapsed >= ramp_ms)
            started = now-ramp_ms;
        const float progress = elapsed < ramp_ms ? float(elapsed)/ramp_ms : 1.f;
        const float radius = radius_squared >= 1.f ? 1.f : sqrtf(radius_squared);
        const float deflection = (radius-start)/(1.f-start);
        // Keep fine aim below the outer ring and ease in the extra speed over one second.
        const float gain = 1.f + 2.f*smoothstep(deflection)*smoothstep(progress);
        stick.x *= gain;
        stick.y *= gain;
        return stick;
    }

private:
    static float smoothstep(float t) { return t*t*(3.f-2.f*t); }
};

struct TapHold {
    bool down, fired;
    unsigned start;

    enum Event { None, Tap, Hold };
    enum { hold_ms = 450 };

    void cancel() { down = fired = false; }

    Event sample(bool pressed, unsigned now)
    {
        if (pressed && !down) {
            down = true;
            fired = false;
            start = now;
        }
        if (down && !fired && now-start >= hold_ms) {
            fired = true;
            down = pressed;
            return Hold;
        }
        if (!pressed && down) {
            down = false;
            return fired ? None : Tap;
        }
        return None;
    }
};

inline int mouse_counts(float axis, float seconds, float& fraction)
{
    fraction += axis*800.f*seconds;
    const int counts = int(fraction);
    fraction -= counts;
    return counts;
}
}
