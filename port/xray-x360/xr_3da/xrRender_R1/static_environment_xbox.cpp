#include "stdafx.h"
#include "static_environment_xbox.h"

#if defined(_XBOX) && defined(XR_R1_STATIC_SCENE)
bool xrR1StaticEnvironment::load(LPCSTR filename,LPCSTR section)
{
    if (ready || !filename || !section || !FS.exist(filename)) return false;
    CInifile ini(filename);
    const char* fields[]={"ambient","hemi_color","sun_color","sun_dir","fog_color","fog_density","fog_distance","far_plane"};
    for (unsigned i=0;i<8;++i) if (!ini.line_exist(section,fields[i])) return false;
    ambient=ini.r_fvector3(section,"ambient");
    hemi_color=ini.r_fvector4(section,"hemi_color");
    sun_color=ini.r_fvector3(section,"sun_color");
    fog_color=ini.r_fvector3(section,"fog_color");
    const Fvector2 direction=ini.r_fvector2(section,"sun_dir");
    sun_direction.setHP(deg2rad(direction.y),deg2rad(direction.x));
    const float density=ini.r_float(section,"fog_density"),distance=ini.r_float(section,"fog_distance");
    view_far=ini.r_float(section,"far_plane");
    // Same unmodified-descriptor formulas as CEnvDescriptorMixer::lerp.
    fog_near=(1.0f-density)*0.85f*distance;fog_far=0.99f*distance;
    if (!_valid(ambient) || !_valid(hemi_color) || !_valid(sun_color) || !_valid(fog_color) ||
        !_valid(sun_direction) || sun_direction.y>=0 || !_valid(density) || density<0 || density>1 ||
        !_valid(distance) || distance<=0 || !_valid(view_far) || view_far<=0 || fog_far<=fog_near) return false;
    ready=true;
    Msg("R1_STATIC_ENVIRONMENT_READY fog_near=%f fog_far=%f far=%f",fog_near,fog_far,view_far);
    return true;
}

bool xrR1StaticEnvironment::bind(CResourceManager& manager)
{
    if (!ready) return false;
    const char* names[]={"fog_plane","fog_params","fog_color","timers","eye_position","eye_direction","eye_normal",
        "L_sun_color","L_sun_dir_w","L_sun_dir_e","L_hemi_color","L_ambient"};
    for (unsigned i=0;i<12;++i) {
        for (unsigned j=0;j<manager.v_constant_setup.size();++j)
            if (!strcmp(*manager.v_constant_setup[j].first,names[i])) return false;
    }
    for (unsigned i=0;i<12;++i) manager.v_constant_setup.push_back(mk_pair(shared_str(names[i]),static_cast<R_constant_setup*>(this)));
    return true;
}

void xrR1StaticEnvironment::unbind(CResourceManager& manager)
{
    for (unsigned i=0;i<manager.v_constant_setup.size();)
        if (manager.v_constant_setup[i].second==this) manager.v_constant_setup.erase(manager.v_constant_setup.begin()+i);
        else ++i;
}

void xrR1StaticEnvironment::setup(R_constant* constant)
{
    R_ASSERT(ready && constant);
    const char* name=*constant->name;
    Fvector4 value;
    if (!strcmp(name,"fog_plane")) {
        const Fmatrix& m=Device.mFullTransform;
        value.set(-(m._14+m._13),-(m._24+m._23),-(m._34+m._33),-(m._44+m._43));
        const float factor=-1.0f/_sqrt(value.x*value.x+value.y*value.y+value.z*value.z);
        value.mul(factor);
        const float inverse=1.0f/(fog_far-fog_near);
        value.set(-value.x*inverse,-value.y*inverse,-value.z*inverse,1-(value.w-fog_near)*inverse);
    } else if (!strcmp(name,"fog_params")) {
        const float inverse=1.0f/(fog_far-fog_near);value.set(-fog_near*inverse,inverse,inverse,inverse);
    } else if (!strcmp(name,"fog_color")) value.set(fog_color.x,fog_color.y,fog_color.z,0);
    else if (!strcmp(name,"timers")) { const float t=Device.fTimeGlobal;value.set(t,t*10,t/10,_sin(t)); }
    else if (!strcmp(name,"eye_position")) value.set(Device.vCameraPosition.x,Device.vCameraPosition.y,Device.vCameraPosition.z,1);
    else if (!strcmp(name,"eye_direction")) value.set(Device.vCameraDirection.x,Device.vCameraDirection.y,Device.vCameraDirection.z,0);
    else if (!strcmp(name,"eye_normal")) value.set(Device.vCameraTop.x,Device.vCameraTop.y,Device.vCameraTop.z,0);
    else if (!strcmp(name,"L_sun_color")) value.set(sun_color.x,sun_color.y,sun_color.z,0);
    else if (!strcmp(name,"L_sun_dir_w")) value.set(sun_direction.x,sun_direction.y,sun_direction.z,0);
    else if (!strcmp(name,"L_sun_dir_e")) { Fvector direction;Device.mView.transform_dir(direction,sun_direction);direction.normalize();value.set(direction.x,direction.y,direction.z,0); }
    else if (!strcmp(name,"L_hemi_color")) value=hemi_color;
    else if (!strcmp(name,"L_ambient")) value.set(ambient.x,ambient.y,ambient.z,0);
    else { FATAL("Unregistered static environment constant");return; }
    RCache.set_c(constant,value);
}
#endif
