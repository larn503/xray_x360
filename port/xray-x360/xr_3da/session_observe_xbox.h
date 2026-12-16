#pragma once
#ifdef _XBOX
// Read-only observations of real engine execution; no allocated state.
namespace xr_session_observe_xbox {
enum Event { level_frame, client_send, server_game, actor_physics, event_count };
struct Snapshot { u32 values[event_count]; };
void hit(Event event);
void reset();
Snapshot snapshot();
}
#endif
