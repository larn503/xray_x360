//---------------------------------------------------------------------------
#include "stdafx.h"
#pragma hdrstop

#include "particle_manager.h"
#include "particle_effect.h"
#include "particle_actions_collection.h"
#ifdef _XBOX
#include "particle_action_reader.h"
#endif

using namespace PAPI;
#ifdef _XBOX

#include "../xbox360/runtime/spatial/particle_action_sample.inc"
extern "C" bool xr_color_size_enabled;
extern "C" void xr_particle_color_size(ParticleEffect*,const PATargetColor&,const PATargetSize&,float);
__declspec(thread) static u64 fusedPairs;
__declspec(thread) static u64 fusedParticles;

extern "C" void xr_reset_color_size_counters()
{
    fusedPairs=fusedParticles=0;
}

extern "C" void xr_get_color_size_counters(u64* values)
{
    values[0]=fusedPairs;
    values[1]=fusedParticles;
}
#endif

// system
CParticleManager PM;
PARTICLES_API IParticleManager* PAPI::ParticleManager(){	return &PM; }

// 
CParticleManager::CParticleManager	()
{
}

CParticleManager::~CParticleManager	()
{
}
#ifdef _XBOX
void CParticleManager::storage_xbox(u32& effects, u32& effect_capacity,
    u32& actions, u32& action_capacity) const
{
    effects = u32(effect_vec.size()); effect_capacity = u32(effect_vec.capacity());
    actions = u32(alist_vec.size()); action_capacity = u32(alist_vec.capacity());
}

bool CParticleManager::shutdown_xbox(LPCSTR& error)
{
    error = "papi_core_inactive";
    if (!mem_initialized) return false;
    // Device's worker must be joined and all actual visuals destroyed first.
    // Diagnose leaks without silently deleting their owners or changing slots.
    error = "papi_live_effect";
    for (u32 i = 0; i < effect_vec.size(); ++i) if (effect_vec[i]) return false;
    error = "papi_live_action_list";
    for (u32 i = 0; i < alist_vec.size(); ++i) if (alist_vec[i]) return false;
    const u32 effects = u32(effect_vec.size()), actions = u32(alist_vec.size());
    ParticleEffectVec().swap(effect_vec);
    ParticleActionsVec().swap(alist_vec);
    Msg("XBOX_PAPI_SHUTDOWN effect_slots=%u action_slots=%u", effects, actions);
    error = "ok";
    return true;
}

bool xr_particles_shutdown_xbox(LPCSTR& error)
{
    return PM.shutdown_xbox(error);
}
#endif

ParticleEffect*	CParticleManager::GetEffectPtr(int effect_id)
{
	R_ASSERT(effect_id>=0&&effect_id<(int)effect_vec.size());
	return effect_vec[effect_id];
}

ParticleActions* CParticleManager::GetActionListPtr(int a_list_num)
{
	R_ASSERT(a_list_num>=0&&a_list_num<(int)alist_vec.size());
	return alist_vec[a_list_num];
}

// create
int CParticleManager::CreateEffect(u32 max_particles)
{
	int eff_id 		= -1;
	for(int i=0; i<(int)effect_vec.size(); i++)
		if(!effect_vec[i]){ eff_id=i; break;}
	
    if (eff_id<0){
        // Couldn't find a big enough gap. Reallocate.
        eff_id 		= effect_vec.size();
        effect_vec.push_back	(0);
    }

    effect_vec[eff_id]	= xr_new<ParticleEffect>(max_particles);
	
	return eff_id;
}
void CParticleManager::DestroyEffect(int effect_id)
{
	R_ASSERT(effect_id>=0&&effect_id<(int)effect_vec.size());
    xr_delete(effect_vec[effect_id]);
}
int	CParticleManager::CreateActionList()
{
	int list_id 		= -1;
	for(int i=0; i<(int)alist_vec.size(); i++)
		if(!alist_vec[i]){ list_id=i; break;}
	
    if (list_id<0){
        // Couldn't find a big enough gap. Reallocate.
        list_id		= alist_vec.size();
        alist_vec.push_back	(0);
    }

    alist_vec[list_id]	= xr_new<ParticleActions>();
	
	return list_id;
}
void CParticleManager::DestroyActionList(int alist_id)
{
	R_ASSERT(alist_id>=0&&alist_id<(int)alist_vec.size());
    xr_delete(alist_vec[alist_id]);
}

// control
void CParticleManager::PlayEffect(int effect_id, int alist_id)
{
	// effect
//    ParticleEffect* pe		= GetEffectPtr(effect_id);
	// Execute the specified action list.
	ParticleActions* pa	= GetActionListPtr(alist_id);
	if(pa == NULL)		return; // ERROR
	// Step through all the actions in the action list.
	for(PAVecIt it=pa->begin(); it!=pa->end(); it++){
		switch((*it)->type){
		case PASourceID: 	static_cast<PASource*>(*it)->m_Flags.set(PASource::flSilent,FALSE); break;
		case PAExplosionID: static_cast<PAExplosion*>(*it)->age = 0.f; break;
		case PATurbulenceID:static_cast<PATurbulence*>(*it)->age = 0.f; break;
		}
	}
}

void CParticleManager::StopEffect(int effect_id, int alist_id, BOOL deffered)
{
    // Execute the specified action list.
    ParticleActions* pa	= GetActionListPtr(alist_id);
    if(pa == NULL)		return; // ERROR
    // Step through all the actions in the action list.
    for(PAVecIt it=pa->begin(); it!=pa->end(); it++){
        switch((*it)->type){
        case PASourceID: static_cast<PASource*>(*it)->m_Flags.set(PASource::flSilent,TRUE);		break;
        }
    }
	if (!deffered){
    	// effect
        ParticleEffect* pe		= GetEffectPtr(effect_id);
        pe->p_count				= 0;
    }
}

// update&render
void CParticleManager::Update(int effect_id, int alist_id, float dt)
{
    ParticleEffect* pe	= GetEffectPtr(effect_id);
    ParticleActions* pa	= GetActionListPtr(alist_id);
#ifdef _XBOX
    if (sample_cordon_particle_actions()) {
        execute_sampled_particle_actions(*pe,*pa,dt);
        return;
    }
    if (xr_color_size_enabled) {
        unsigned pairs=0, particles=0;
        for(PAVecIt it=pa->begin();it!=pa->end();++it){
            ParticleAction* action=*it;
            if(action->type==PATargetColorID && it+1!=pa->end() && (*(it+1))->type==PATargetSizeID){
                const PATargetColor& color=*static_cast<PATargetColor*>(action);
                const PATargetSize& size=*static_cast<PATargetSize*>(*++it);
                ++pairs;
                particles+=pe->p_count;
                xr_particle_color_size(pe,color,size,dt);
            }else action->Execute(pe,dt);
        }
        if(pairs){fusedPairs+=pairs;fusedParticles+=particles;}
        return;
    }
#endif
	// Step through all the actions in the action list.
	for(PAVecIt it=pa->begin(); it!=pa->end(); it++)
    	(*it)->Execute	(pe,dt);
}
void CParticleManager::Render(int effect_id)
{
//    ParticleEffect* pe	= GetEffectPtr(effect_id);
}
void CParticleManager::Transform(int alist_id, const Fmatrix& full, const Fvector& vel)
{
	// Execute the specified action list.
	ParticleActions* pa	= GetActionListPtr(alist_id);

	if(pa == NULL)		return; // ERROR

	Fmatrix mT;			mT.translate(full.c);

	// Step through all the actions in the action list.
	for(PAVecIt it=pa->begin(); it!=pa->end(); it++){
		BOOL r 			= (*it)->m_Flags.is(ParticleAction::ALLOW_ROTATE);
		const Fmatrix& m = r?full:mT;
        (*it)->Transform(m);
		switch((*it)->type)
		{
		case PASourceID:
			static_cast<PASource*>(*it)->parent_vel = pVector(vel.x,vel.y,vel.z)*static_cast<PASource*>(*it)->parent_motion;
			break;
		}
	}
}

// effect
void CParticleManager::RemoveParticle(int effect_id, u32 p_id)
{
	ParticleEffect *pe = GetEffectPtr(effect_id);
	pe->Remove		(p_id);
}
void CParticleManager::SetMaxParticles(int effect_id, u32 max_particles)
{
	ParticleEffect *pe = GetEffectPtr(effect_id);
	pe->Resize		(max_particles);
}
void CParticleManager::SetCallback(int effect_id, OnBirthParticleCB b, OnDeadParticleCB d, void* owner, u32 param)
{
	ParticleEffect *pe = GetEffectPtr(effect_id);
	pe->b_cb		= b;
	pe->d_cb		= d;
    pe->owner		= owner;
    pe->param		= param;
}
void CParticleManager::GetParticles(int effect_id, Particle*& particles, u32& cnt)
{
	ParticleEffect *pe = GetEffectPtr(effect_id);
    particles		= pe->particles;
    cnt				= pe->p_count;
}
u32	CParticleManager::GetParticlesCount	(int effect_id)
{
	ParticleEffect *pe = GetEffectPtr(effect_id);
    return 			pe->p_count;
}

// action
ParticleAction* CParticleManager::CreateAction(PActionEnum type)
{
	ParticleAction* pa			= 0;
    switch(type){
    case PAAvoidID:				pa = xr_new<PAAvoid>();				break;
    case PABounceID:    		pa = xr_new<PABounce>();			break;
    case PACopyVertexBID:    	pa = xr_new<PACopyVertexB>();		break;
    case PADampingID:    		pa = xr_new<PADamping>();			break;
    case PAExplosionID:    		pa = xr_new<PAExplosion>();			break;
    case PAFollowID:    		pa = xr_new<PAFollow>();			break;
    case PAGravitateID:    		pa = xr_new<PAGravitate>();			break;
    case PAGravityID:    		pa = xr_new<PAGravity>();			break;
    case PAJetID:    			pa = xr_new<PAJet>();				break;
    case PAKillOldID:    		pa = xr_new<PAKillOld>();			break;
    case PAMatchVelocityID:    	pa = xr_new<PAMatchVelocity>();		break;
    case PAMoveID:    			pa = xr_new<PAMove>();				break;
    case PAOrbitLineID:    		pa = xr_new<PAOrbitLine>();			break;
    case PAOrbitPointID:    	pa = xr_new<PAOrbitPoint>();		break;
    case PARandomAccelID:    	pa = xr_new<PARandomAccel>();		break;
    case PARandomDisplaceID:    pa = xr_new<PARandomDisplace>();	break;
    case PARandomVelocityID:    pa = xr_new<PARandomVelocity>();	break;
    case PARestoreID:    		pa = xr_new<PARestore>();			break;
    case PASinkID:    			pa = xr_new<PASink>();				break;
    case PASinkVelocityID:    	pa = xr_new<PASinkVelocity>();		break;
    case PASourceID:    		pa = xr_new<PASource>();			break;
    case PASpeedLimitID:    	pa = xr_new<PASpeedLimit>();		break;
    case PATargetColorID:    	pa = xr_new<PATargetColor>();		break;
    case PATargetSizeID:    	pa = xr_new<PATargetSize>();		break;
    case PATargetRotateID:    	pa = xr_new<PATargetRotate>();		break;
    case PATargetRotateDID:    	pa = xr_new<PATargetRotate>();		break;
    case PATargetVelocityID:    pa = xr_new<PATargetVelocity>(); 	break;
    case PATargetVelocityDID:   pa = xr_new<PATargetVelocity>();	break;
    case PAVortexID:    		pa = xr_new<PAVortex>();			break;
    case PATurbulenceID:		pa = xr_new<PATurbulence>();		break;
    case PAScatterID:  			pa = xr_new<PAScatter>();			break;
    default: NODEFAULT;
    }
    pa->type					= type;
    return pa;
}
u32 CParticleManager::LoadActions(int alist_id, IReader& R)
{
#ifdef _XBOX
    typedef char domain_size[(sizeof(pDomain)==68 && offsetof(pDomain,p1)==4 &&
        offsetof(pDomain,p2)==16 && offsetof(pDomain,u)==28 && offsetof(pDomain,v)==40 &&
        offsetof(pDomain,radius1)==52 && offsetof(pDomain,radius2)==56 &&
        offsetof(pDomain,radius1Sqr)==60 && offsetof(pDomain,radius2Sqr)==64) ? 1 : -1];
    typedef char scalar_sizes[(sizeof(PActionEnum)==4 && sizeof(PDomainEnum)==4 &&
        sizeof(BOOL)==4 && sizeof(pVector)==12 && sizeof(float)==4) ? 1 : -1];
    if (alist_id < 0 || u32(alist_id) >= alist_vec.size() || !alist_vec[alist_id]) {
        Msg("! PAPI action load rejected: action_list_id"); return u32(-1);
    }
    XrParticleActions::View view;
    LPCSTR error = "action_stream";
    if (!XrParticleActions::validate(R, view, error)) {
        Msg("! PAPI action load rejected: %s", error); return u32(-1);
    }
    xr_vector<u32> words;
    words.resize(view.bytes / 4);
    void* storage = words.empty() ? NULL : &words[0];
    if (!XrParticleActions::convert(view.data, view.bytes, storage, view.bytes, error)) {
        Msg("! PAPI action conversion rejected: %s", error); return u32(-1);
    }
    // All spans/types/scalars are checked before touching the actual old list.
    ParticleActions* pa = alist_vec[alist_id];
    IReader decoded(storage, view.bytes);
    if (view.bytes) decoded.r_u32(); // The validated count, in native scalar order.
    pa->clear();
    for (u32 i = 0; i < view.count; ++i) {
        ParticleAction* action = CreateAction((PActionEnum)decoded.r_u32());
        action->Load(decoded);
        pa->append(action);
    }
    R_ASSERT2(decoded.eof(), "PAPI scalar descriptor disagrees with original action Load");
    R.advance(R.length());
    return pa->size();
#else
	// Execute the specified action list.
	ParticleActions* pa		= GetActionListPtr(alist_id);
    pa->clear				();
    if (R.length()){
        u32 cnt					= R.r_u32();
        for (u32 k=0; k<cnt; k++){
            ParticleAction* act	= CreateAction	((PActionEnum)R.r_u32());
            act->Load			(R);
            pa->append			(act);
        }
    }
    return pa->size();
#endif
}
void CParticleManager::SaveActions(int alist_id, IWriter& W)
{
	// Execute the specified action list.
	ParticleActions* pa		= GetActionListPtr(alist_id);
    W.w_u32					(pa->size());
    for (PAVecIt it=pa->begin(); it!=pa->end(); it++)
        (*it)->Save			(W);
}








