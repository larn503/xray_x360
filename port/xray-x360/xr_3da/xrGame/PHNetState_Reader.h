#ifndef XR_PHYSICS_STATE_READER_H
#define XR_PHYSICS_STATE_READER_H
#include "../../xrCore/xr_le_reader.h"
#include "PHNetState.h"

// Local decoder for SPHNetState's original 41-byte PC file representation.
// IReader's generic scalar API deliberately retains its existing semantics.
namespace xr_physics_state_input {
    inline const char* read(IReader& input,SPHNetState& state,bool load)
    {
        if(input.tell()<0||input.length()<input.tell()||input.elapsed()<41)
            return "physics_state_reader_bounds";
        const u8* data=static_cast<const u8*>(input.pointer());
        if(!data)return "physics_state_reader_pointer";
        float values[10];
        for(u32 i=0;i<10;++i) {
            const u32 bits=xr_read_le32(data+i*4);
            if((bits&0x7f800000u)==0x7f800000u)return "physics_state_reader_nonfinite";
            memcpy(&values[i],&bits,4);
        }
        // Publish only after the whole consumed range and every float passed.
        state.linear_vel.set(values[0],values[1],values[2]);
        state.angular_vel.set(0.f,0.f,0.f);
        state.force.set(0.f,0.f,0.f);
        state.torque.set(0.f,0.f,0.f);
        state.position.set(values[3],values[4],values[5]);
        // Fquaternion::set takes W first, while serialized fields are X,Y,Z,W.
        state.quaternion.set(values[9],values[6],values[7],values[8]);
        state.previous_quaternion.set(state.quaternion);
        if(load)state.previous_position.set(state.position);
        state.enabled=data[40]!=0;
        input.advance(41);
        return NULL;
    }
}
#endif
