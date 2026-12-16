namespace scheduler_frame {
    bool check_each, measuring;
    Window window;

    void begin()
    {
        ZeroMemory(&window,sizeof(window));
        measuring = true;
    }

    const Window& end()
    {
        measuring = false;
        return window;
    }

    void record_realtime(u32 vtable, u64 ticks)
    {
        ++window.realtime_calls;
        if (ticks > window.realtime_max_ticks) {
            window.realtime_max_ticks = ticks;
            window.realtime_frame = Device.dwFrame;
            window.realtime_vtable = vtable;
        }
    }
}
