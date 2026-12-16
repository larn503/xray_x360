#include "../spatial/sector_finite.h"

namespace heli_transform {
    enum Stage { Reinit, Spawn, Save, Load, StepIn, PathAngles, Position, BodyAngles,
                 StepOut, ClientIn, AfterBase, AfterPhysics, AfterMovement,
                 AfterWeapons, AfterBones, Count };

    static const char* const stages[] = { "reinit", "spawn", "save", "load", "step_in", "path_angles", "position", "body_angles",
        "step_out", "client_in", "after_base", "after_physics", "after_movement", "after_weapons", "after_bones" };
    static unsigned seen[Count];

    static void note(Stage stage, CHelicopter& heli, const SHeliMovementState& movement, const SHeliBodyState& body)
    {
        if (seen[stage]==3) return;
        const Fmatrix& transform=heli.XFORM();
        const Fvector* vectors[]={ &transform.c, &transform.i, &transform.j, &transform.k, &movement.currP,
                                   &body.currBodyHPB, &movement.desiredPoint };
        u32 words[_countof(vectors)][3], finite=0;
        for (unsigned i=0;i<_countof(vectors);++i) {
            CopyMemory(words[i],vectors[i],sizeof(words[i]));
            if (xr_sector_point::finite(words[i])) finite|=1u<<i;
        }
        u32 motion[3], acc;
        CopyMemory(motion+0,&movement.currPathH,sizeof(u32));
        CopyMemory(motion+1,&movement.currPathP,sizeof(u32));
        CopyMemory(motion+2,&movement.curLinearSpeed,sizeof(u32));
        CopyMemory(&acc,&movement.curLinearAcc,sizeof(acc));
        if (xr_sector_point::finite(motion)) finite|=1u<<7;
        if ((acc&0x7f800000u)!=0x7f800000u) finite|=1u<<8;
        const unsigned bucket=finite==0x1ff ? 1 : 2;
        if (seen[stage]&bucket) return;
        seen[stage]|=bucket;
        Msg("CORDON_HELI stage=%s frame=%u id=%u move=%u finite=%03x c=%08x,%08x,%08x curr=%08x,%08x,%08x look=%08x,%08x,%08x dest=%08x,%08x,%08x angles_speed=%08x,%08x,%08x acc=%08x",
            stages[stage],Device.dwFrame,unsigned(heli.ID()),unsigned(movement.type),finite,
            words[0][0],words[0][1],words[0][2],words[4][0],words[4][1],words[4][2],
            words[5][0],words[5][1],words[5][2],words[6][0],words[6][1],words[6][2],motion[0],motion[1],motion[2],acc);
    }
}
