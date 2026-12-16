#pragma once
// Source-only optical pose metadata; see SESSION_MATERIAL_EFFECTOR_CONTRACT.md.
struct MaterialPose {float position[3],direction[3],fov;};
static const MaterialPose material_poses[4]={
    {{12.1534901f,-43.2489853f,32.9045372f},{-0.707106781f,-0.0f,0.707106781f},30.0f},
    {{-8.91274738f,-33.7727242f,14.2679834f},{0.000975597288f,0.000165770119f,0.99999951f},30.0f},
    {{-10.1417732f,-31.6297493f,23.3912468f},{0.999999987f,6.63470701e-05f,-0.00014774133f},30.0f},
    {{-24.1299286f,-31.2183247f,-13.6023741f},{-0.0f,0.0f,1.0f},30.0f},
};
static u32 material_pose_index(u32 step){return step<80?0:(step<280?1:(step<480?2:3));}
