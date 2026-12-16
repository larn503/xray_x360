#include "stdafx.h"
#ifdef _XBOX
#include "../legacy_input_codes_xbox.h"
#include "../xr_gamepad_gameplay_xbox.h"
namespace {
void preserve_gamepad_aim_offset(const CActor& actor, float yaw_delta, float pitch_delta);
}
#else
#include <dinput.h>
#endif
#include "Actor.h"
#include "Torch.h"
#include "trade.h"
#include "../CameraBase.h"
#ifdef DEBUG
#include "PHDebug.h"
#endif
#include "hit.h"
#include "PHDestroyable.h"
#include "Car.h"
#include "HudManager.h"
#include "UIGameSP.h"
#include "inventory.h"
#include "level.h"
#include "game_cl_base.h"
#include "xr_level_controller.h"
#include "UsableScriptObject.h"
#include "clsid_game.h"
#include "actorcondition.h"
#include "actor_input_handler.h"
#include "string_table.h"
#include "UI/UIStatic.h"
#include "CharacterPhysicsSupport.h"
#include "InventoryBox.h"

bool g_bAutoClearCrouch = true;

#ifdef _XBOX
int xr_gamepad_holster_action_xbox(const IInputReceiver* receiver)
{
    if (!g_pGameLevel || receiver != g_pGameLevel || !IsGameTypeSingle())
        return kNOTBINDED;
    CActor* actor = smart_cast<CActor*>(g_pGameLevel->CurrentEntity());
    if (!actor || !actor->inventory().ActiveItem())
        return kNOTBINDED;

    // Single-player already holsters an item when its active slot is selected again.
    const u32 slot = actor->inventory().GetActiveSlot();
    if (slot <= BOLT_SLOT)
        return kWPN_1 + slot;
    return slot == ARTEFACT_SLOT ? kARTEFACT : kNOTBINDED;
}
#endif

void CActor::IR_OnKeyboardPress(int cmd)
{
	if (Remote())		return;

//	if (conditions().IsSleeping())	return;
	if (IsTalking())	return;
	if (m_input_external_handler && !m_input_external_handler->authorized(cmd))	return;
	
	switch (cmd)
	{
	case kWPN_FIRE:
		{
			mstate_wishful &=~mcSprint;
			//-----------------------------
			if (OnServer())
			{
				NET_Packet P;
				P.w_begin(M_PLAYER_FIRE); 
				P.w_u16(ID());
				u_EventSend(P);
			}
		}break;
	default:
		{
		}break;
	}

	if (!g_Alive()) return;

	if(m_holder && kUSE != cmd)
	{
		m_holder->OnKeyboardPress			(cmd);
		if(m_holder->allowWeapon() && inventory().Action(cmd, CMD_START))		return;
		return;
	}else
		if(inventory().Action(cmd, CMD_START))					return;

	switch(cmd){
	case kJUMP:		
		{
			mstate_wishful |= mcJump;
			{
//				NET_Packet	P;
//				u_EventGen(P, GE_ACTOR_JUMPING, ID());
//				u_EventSend(P);
			}
		}break;
	case kCROUCH_TOGGLE:
		{
			g_bAutoClearCrouch = !g_bAutoClearCrouch;
			if (!g_bAutoClearCrouch)
				mstate_wishful |= mcCrouch;

		}break;
	case kSPRINT_TOGGLE:	
		{
			if (mstate_wishful & mcSprint)
				mstate_wishful &=~mcSprint;
			else
				mstate_wishful |= mcSprint;					
		}break;
	case kCAM_1:	cam_Set			(eacFirstEye);				break;
	case kCAM_2:	cam_Set			(eacLookAt);				break;
	case kCAM_3:	cam_Set			(eacFreeLook);				break;
	case kNIGHT_VISION:
		{
			const xr_vector<CAttachableItem*>& all = CAttachmentOwner::attached_objects();
			xr_vector<CAttachableItem*>::const_iterator it = all.begin();
			xr_vector<CAttachableItem*>::const_iterator it_e = all.end();
			for(;it!=it_e;++it){
				CTorch* torch = smart_cast<CTorch*>(*it);
				if (torch){		
					torch->SwitchNightVision();
					break;
				}
			}
		}break;
	case kTORCH:{ 
		const xr_vector<CAttachableItem*>& all = CAttachmentOwner::attached_objects();
		xr_vector<CAttachableItem*>::const_iterator it = all.begin();
		xr_vector<CAttachableItem*>::const_iterator it_e = all.end();
		for(;it!=it_e;++it){
				CTorch* torch = smart_cast<CTorch*>(*it);
				if (torch){		
					torch->Switch();
					break;
				}
		}
		}break;
	case kWPN_1:	
	case kWPN_2:	
	case kWPN_3:	
	case kWPN_4:	
	case kWPN_5:	
	case kWPN_6:	
	case kWPN_RELOAD:
		//Weapons->ActivateWeaponID	(cmd-kWPN_1);			
		break;
	case kUSE:
		ActorUse();
		break;
	case kDROP:
		b_DropActivated			= TRUE;
		f_DropPower				= 0;
		break;
	case kNEXT_SLOT:
		{
			OnNextWeaponSlot();
		}break;
	case kPREV_SLOT:
		{
			OnPrevWeaponSlot();
		}break;

	case kUSE_BANDAGE:
	case kUSE_MEDKIT:
		{
			if(IsGameTypeSingle())
			{
				PIItem itm = inventory().item((cmd==kUSE_BANDAGE)?  CLSID_IITEM_BANDAGE:CLSID_IITEM_MEDKIT );	
				if(itm)
				{
					inventory().Eat				(itm);
					SDrawStaticStruct* _s		= HUD().GetUI()->UIGame()->AddCustomStatic("item_used", true);
					_s->m_endTime				= Device.fTimeGlobal+3.0f;// 3sec
					string1024					str;
					strconcat					(sizeof(str),str,*CStringTable().translate("st_item_used"),": ", itm->Name());
					_s->wnd()->SetText			(str);
				}
			}
		}break;
	}
}
void CActor::IR_OnMouseWheel(int direction)
{
	if(inventory().Action( (direction>0)? kWPN_ZOOM_DEC:kWPN_ZOOM_INC , CMD_START)) return;


	if (direction>0)
		OnNextWeaponSlot				();
	else
		OnPrevWeaponSlot				();
}
void CActor::IR_OnKeyboardRelease(int cmd)
{
	if (Remote())		return;

//	if (conditions().IsSleeping())	return;
	if (m_input_external_handler && !m_input_external_handler->authorized(cmd))	return;

	if (g_Alive())	
	{
		if (cmd == kUSE) 
			PickupModeOff();

		if(m_holder)
		{
			m_holder->OnKeyboardRelease(cmd);
			
			if(m_holder->allowWeapon() && inventory().Action(cmd, CMD_STOP))		return;
			return;
		}else
			if(inventory().Action(cmd, CMD_STOP))		return;



		switch(cmd)
		{
		case kJUMP:		mstate_wishful &=~mcJump;		break;
		case kDROP:		if(GAME_PHASE_INPROGRESS == Game().Phase()) g_PerformDrop();				break;
		case kCROUCH:	g_bAutoClearCrouch = true;
		}
	}
}

void CActor::IR_OnKeyboardHold(int cmd)
{
	if (Remote() || !g_Alive())					return;
//	if (conditions().IsSleeping())				return;
	if (m_input_external_handler && !m_input_external_handler->authorized(cmd))	return;
	if (IsTalking())							return;

	if(m_holder)
	{
		m_holder->OnKeyboardHold(cmd);
		return;
	}

	float LookFactor = GetLookFactor();
	switch(cmd)
	{
	case kUP:
	case kDOWN: 
		cam_Active()->Move( (cmd==kUP) ? kDOWN : kUP, 0, LookFactor);									break;
	case kCAM_ZOOM_IN: 
	case kCAM_ZOOM_OUT: 
		cam_Active()->Move(cmd);												break;
	case kLEFT:
	case kRIGHT:
		if (eacFreeLook!=cam_active) cam_Active()->Move(cmd, 0, LookFactor);	break;

	case kACCEL:	mstate_wishful |= mcAccel;									break;
	case kL_STRAFE:	mstate_wishful |= mcLStrafe;								break;
	case kR_STRAFE:	mstate_wishful |= mcRStrafe;								break;
	case kL_LOOKOUT:mstate_wishful |= mcLLookout;								break;
	case kR_LOOKOUT:mstate_wishful |= mcRLookout;								break;
	case kFWD:		mstate_wishful |= mcFwd;									break;
	case kBACK:		mstate_wishful |= mcBack;									break;
	case kCROUCH:	mstate_wishful |= mcCrouch;									break;


	}
}

void CActor::IR_OnMouseMove(int dx, int dy)
{
	if (Remote())		return;
//	if (conditions().IsSleeping())	return;

	if(m_holder) 
	{
		m_holder->OnMouseMove(dx,dy);
		return;
	}

	float LookFactor = GetLookFactor();

	CCameraBase* C	= cameras	[cam_active];
#ifdef _XBOX
	const float previous_yaw = C->yaw, previous_pitch = C->pitch;
#endif
	float scale		= (C->f_fov/g_fov)*psMouseSens * psMouseSensScale/50.f  / LookFactor;
	if (dx){
		float d = float(dx)*scale;
		cam_Active()->Move((d<0)?kLEFT:kRIGHT, _abs(d));
	}
	if (dy){
		float d = ((psMouseInvert.test(1))?-1:1)*float(dy)*scale*3.f/4.f;
		cam_Active()->Move((d>0)?kUP:kDOWN, _abs(d));
	}
#ifdef _XBOX
	preserve_gamepad_aim_offset(*this,C->yaw-previous_yaw,C->pitch-previous_pitch);
#endif
}
#include "HudItem.h"
bool CActor::use_Holder				(CHolderCustom* holder)
{

	if(m_holder){
		bool b = false;
		CGameObject* holderGO			= smart_cast<CGameObject*>(m_holder);
		
		if(smart_cast<CCar*>(holderGO))
			b = use_Vehicle(0);
		else
			if (holderGO->CLS_ID==CLSID_OBJECT_W_MOUNTED ||
				holderGO->CLS_ID==CLSID_OBJECT_W_STATMGUN)
				b = use_MountedWeapon(0);

		if(inventory().ActiveItem()){
			CHudItem* hi = smart_cast<CHudItem*>(inventory().ActiveItem());
			if(hi) hi->OnAnimationEnd(hi->GetState());
		}

		return b;
	}else{
		bool b = false;
		CGameObject* holderGO			= smart_cast<CGameObject*>(holder);
		if(smart_cast<CCar*>(holder))
			b = use_Vehicle(holder);

		if (holderGO->CLS_ID==CLSID_OBJECT_W_MOUNTED ||
			holderGO->CLS_ID==CLSID_OBJECT_W_STATMGUN)
			b = use_MountedWeapon(holder);
		
		if(b){//used succesfully
			// switch off torch...
			CAttachableItem *I = CAttachmentOwner::attachedItem(CLSID_DEVICE_TORCH);
			if (I){
				CTorch* torch = smart_cast<CTorch*>(I);
				if (torch) torch->Switch(false);
			}
		}

		if(inventory().ActiveItem()){
			CHudItem* hi = smart_cast<CHudItem*>(inventory().ActiveItem());
			if(hi) hi->OnAnimationEnd(hi->GetState());
		}

		return b;
	}
}

void CActor::ActorUse()
{
	//mstate_real = 0;
	PickupModeOn();

		
	if (m_holder)
	{
		CGameObject*	GO			= smart_cast<CGameObject*>(m_holder);
		NET_Packet		P;
		CGameObject::u_EventGen		(P, GEG_PLAYER_DETACH_HOLDER, ID());
		P.w_u32						(GO->ID());
		CGameObject::u_EventSend	(P);
		return;
	}
				
	if(character_physics_support()->movement()->PHCapture())
		character_physics_support()->movement()->PHReleaseObject();

	

	if(m_pUsableObject)m_pUsableObject->use(this);
	
	if(m_pInvBoxWeLookingAt && m_pInvBoxWeLookingAt->nonscript_usable())
	{
		CUIGameSP* pGameSP = smart_cast<CUIGameSP*>(HUD().GetUI()->UIGame());
		if(pGameSP) pGameSP->StartCarBody(this, m_pInvBoxWeLookingAt );
		return;
	}

	if(!m_pUsableObject||m_pUsableObject->nonscript_usable())
	{
		if(m_pPersonWeLookingAt)
		{
			CEntityAlive* pEntityAliveWeLookingAt = 
				smart_cast<CEntityAlive*>(m_pPersonWeLookingAt);

			VERIFY(pEntityAliveWeLookingAt);

			if (GameID()==GAME_SINGLE)
			{			
				if(pEntityAliveWeLookingAt->g_Alive())
				{
					TryToTalk();
				}
				//обыск трупа
				else  if(!Level().IR_GetKeyState(DIK_LSHIFT))
				{
					//только если находимся в режиме single
					CUIGameSP* pGameSP = smart_cast<CUIGameSP*>(HUD().GetUI()->UIGame());
					if(pGameSP)pGameSP->StartCarBody(this, m_pPersonWeLookingAt );
				}
			}
		}

		collide::rq_result& RQ = HUD().GetCurrentRayQuery();
		CPhysicsShellHolder* object = smart_cast<CPhysicsShellHolder*>(RQ.O);
		u16 element = BI_NONE;
		if(object) 
			element = (u16)RQ.element;

		if(object && Level().IR_GetKeyState(DIK_LSHIFT))
		{
			bool b_allow = !!pSettings->line_exist("ph_capture_visuals",object->cNameVisual());
			if(b_allow && !character_physics_support()->movement()->PHCapture())
			{
				character_physics_support()->movement()->PHCaptureObject(object,element);

			}

		}
		else
		{
			if (object && smart_cast<CHolderCustom*>(object))
			{
					NET_Packet		P;
					CGameObject::u_EventGen		(P, GEG_PLAYER_ATTACH_HOLDER, ID());
					P.w_u32						(object->ID());
					CGameObject::u_EventSend	(P);
					return;
			}

		}
	}


}
BOOL CActor::HUDview				( )const 
{ 
	return IsFocused()&&(cam_active==eacFirstEye)&&
		((!m_holder) || (m_holder && m_holder->allowWeapon() && m_holder->HUDView() ) ); 
}

//void CActor::IR_OnMousePress(int btn)
static	u32 SlotsToCheck [] = {
		KNIFE_SLOT		,		// 0
		PISTOL_SLOT		,		// 1
		RIFLE_SLOT		,		// 2
		GRENADE_SLOT	,		// 3
		APPARATUS_SLOT	,		// 4
#ifdef _XBOX
		BOLT_SLOT		,		// 5
#endif
		ARTEFACT_SLOT	,		// 10
};

void	CActor::OnNextWeaponSlot()
{
	u32 ActiveSlot = inventory().GetActiveSlot();
	if (ActiveSlot == NO_ACTIVE_SLOT) 
		ActiveSlot = inventory().GetPrevActiveSlot();

	if (ActiveSlot == NO_ACTIVE_SLOT) 
		ActiveSlot = KNIFE_SLOT;
	
	u32 NumSlotsToCheck = sizeof(SlotsToCheck)/sizeof(u32);	
	for (u32 CurSlot=0; CurSlot<NumSlotsToCheck; CurSlot++)
	{
		if (SlotsToCheck[CurSlot] == ActiveSlot) break;
	};
	if (CurSlot >= NumSlotsToCheck) return;
	for (u32 i=CurSlot+1; i<NumSlotsToCheck; i++)
	{
		if (inventory().ItemFromSlot(SlotsToCheck[i]))
		{
			if (SlotsToCheck[i] == ARTEFACT_SLOT) 
			{
				IR_OnKeyboardPress(kARTEFACT);
			}
			else
				IR_OnKeyboardPress(kWPN_1+SlotsToCheck[i]);
			return;
		}
	}
};

void	CActor::OnPrevWeaponSlot()
{
	u32 ActiveSlot = inventory().GetActiveSlot();
	if (ActiveSlot == NO_ACTIVE_SLOT) 
		ActiveSlot = inventory().GetPrevActiveSlot();

	if (ActiveSlot == NO_ACTIVE_SLOT) 
		ActiveSlot = KNIFE_SLOT;

	u32 NumSlotsToCheck = sizeof(SlotsToCheck)/sizeof(u32);	
	for (u32 CurSlot=0; CurSlot<NumSlotsToCheck; CurSlot++)
	{
		if (SlotsToCheck[CurSlot] == ActiveSlot) break;
	};
	if (CurSlot >= NumSlotsToCheck) return;
	for (s32 i=s32(CurSlot-1); i>=0; i--)
	{
		if (inventory().ItemFromSlot(SlotsToCheck[i]))
		{
			if (SlotsToCheck[i] == ARTEFACT_SLOT) 
			{
				IR_OnKeyboardPress(kARTEFACT);
			}
			else
				IR_OnKeyboardPress(kWPN_1+SlotsToCheck[i]);
			return;
		}
	}
};

float	CActor::GetLookFactor()
{
	if (m_input_external_handler) 
		return m_input_external_handler->mouse_scale_factor();

	
	float factor	= 1.f;

	PIItem pItem	= inventory().ActiveItem();

	if (pItem)
		factor *= pItem->GetControlInertionFactor();

	VERIFY(!fis_zero(factor));

	return factor;
}

void CActor::set_input_external_handler(CActorInputHandler *handler) 
{
	// clear state
	if (handler) 
		mstate_wishful			= 0;

	// release fire button
	if (handler)
		IR_OnKeyboardRelease	(kWPN_FIRE);

	// set handler
	m_input_external_handler	= handler;
}
#ifdef _XBOX
#include "../ISpatial.h"
#include "Weapon.h"
#include "relation_registry.h"
#include "UI.h"

extern bool g_bDisableAllInput;
float xr_pad_aim_range_hip = 16.f;
float xr_pad_aim_range_ads = 28.f;

namespace {
const u16 no_aim_target = u16(-1);
const u32 aim_scan_ms = 50;
const float override_stick = .94f;
const float rearm_stick = .45f;

struct AimLimits {
    float acquire_distance, retain_distance;
    float acquire_cos, retain_cos;
};

struct AimState {
    const CLevel* level;
    const CActor* actor;
    u16 weapon, target;
    u32 checked_at;
    bool aiming, override_active;
    Fvector centre;
    Fvector2 manual_offset;
    float distance;
};

AimState aim = {};

void preserve_gamepad_aim_offset(const CActor& actor, float yaw_delta, float pitch_delta)
{
    if (!aim.aiming || aim.actor != &actor || aim.target == no_aim_target)
        return;

    // Keep the offset proportional to a point on the target as the range changes.
    aim.manual_offset.x=clampr(aim.manual_offset.x+angle_normalize_signed(yaw_delta)*aim.distance,-.55f,.55f);
    aim.manual_offset.y=clampr(aim.manual_offset.y+angle_normalize_signed(pitch_delta)*aim.distance,-.85f,.85f);
}

bool aim_enemy(CEntityAlive& target, CActor& actor)
{
    CInventoryOwner* owner = smart_cast<CInventoryOwner*>(&target);
    const ALife::ERelationType relation = owner ?
        RELATION_REGISTRY().GetRelationType(owner, static_cast<CInventoryOwner*>(&actor)) :
        target.tfGetRelationType(&actor);
    return relation == ALife::eRelationTypeEnemy || relation == ALife::eRelationTypeWorstEnemy;
}

float aim_alignment(CEntityAlive* target, CActor& actor, const Fvector& eye, const Fvector& forward,
                    float max_distance, Fvector& centre, Fvector& ray, float& distance)
{
    if (!target || target == &actor || target->getDestroy() || !target->g_Alive())
        return -1.f;
    target->Center(centre);
    ray.sub(centre,eye);
    const float squared = ray.square_magnitude();
    if (squared < .25f || squared > max_distance*max_distance)
        return -1.f;
    distance = _sqrt(squared);
    ray.div(distance);
    return ray.dotproduct(forward);
}

bool aim_visible(CLevel& level, CActor& actor, CEntityAlive& target, const Fvector& eye,
                 const Fvector& ray, float distance)
{
    collide::rq_result hit;
    return level.ObjectSpace.RayPick(eye,ray,distance+.35f,collide::rqtBoth,hit,&actor) &&
        hit.O == &target;
}

void find_aim_target(CLevel& level, CActor& actor, const Fvector& eye, const Fvector& forward,
                     const AimLimits& limits)
{
    const float mid = limits.acquire_distance*.5f;
    const float margin = limits.acquire_distance*.15f;
    Fvector center, half;
    center.mad(eye,forward,mid);
    half.set(_abs(forward.x)*mid+margin,_abs(forward.y)*mid+margin,_abs(forward.z)*mid+margin);
    xr_vector<ISpatial*> candidates;
    g_SpatialSpace->q_box(candidates,0,STYPE_COLLIDEABLE,center,half);

    struct Candidate {
        CEntityAlive* target;
        Fvector centre, ray;
        float distance, alignment;
    };
    Candidate best[3] = {};
    for (xr_vector<ISpatial*>::iterator it=candidates.begin(); it!=candidates.end(); ++it) {
        Candidate candidate;
        candidate.target = smart_cast<CEntityAlive*>((*it)->dcast_CObject());
        candidate.alignment = aim_alignment(candidate.target,actor,eye,forward,limits.acquire_distance,
            candidate.centre,candidate.ray,candidate.distance);
        if (candidate.alignment <= limits.acquire_cos || candidate.alignment <= best[2].alignment ||
            !aim_enemy(*candidate.target,actor))
            continue;
        for (unsigned i=0; i<_countof(best); ++i) {
            if (candidate.alignment <= best[i].alignment) continue;
            for (unsigned j=_countof(best)-1; j>i; --j) best[j]=best[j-1];
            best[i]=candidate;
            break;
        }
    }
    for (unsigned i=0; i<_countof(best) && best[i].target; ++i) {
        if (aim_visible(level,actor,*best[i].target,eye,best[i].ray,best[i].distance)) {
            aim.target=best[i].target->ID();
            aim.centre=best[i].centre;
            aim.manual_offset.set(0.f,0.f);
            return;
        }
    }
}

void turn_camera(CCameraBase& camera, float yaw, float pitch, float limit)
{
    yaw = clampr(yaw,-limit,limit);
    pitch = clampr(pitch,-limit,limit);
    if (_abs(yaw) > EPS_S) camera.Move(yaw > 0 ? kRIGHT : kLEFT,_abs(yaw));
    if (_abs(pitch) > EPS_S) camera.Move(pitch > 0 ? kUP : kDOWN,_abs(pitch));
}
}

void xr_gamepad_reset_aim_assist_xbox()
{
    aim.level = NULL;
    aim.actor = NULL;
    aim.weapon = aim.target = no_aim_target;
    aim.override_active = false;
}

bool xr_gamepad_update_aim_assist_xbox(const IInputReceiver* receiver, float deflection, bool aiming,
                                      u32 milliseconds, float seconds)
{
    if (!xr_pad_aim_assist || !g_pGameLevel || receiver != g_pGameLevel || g_bDisableAllInput ||
        Device.Paused() || Device.dwPrecacheFrame || !g_SpatialSpace || !g_pGameLevel->pHUD ||
        !IsGameTypeSingle() || (HUD().GetUI() && HUD().GetUI()->MainInputReceiver())) {
        xr_gamepad_reset_aim_assist_xbox();
        return false;
    }

    CLevel& level = Level();
    CActor* actor = smart_cast<CActor*>(level.CurrentControlEntity());
    if (!actor || level.CurrentViewEntity() != actor || actor->Remote() || !actor->g_Alive() ||
        actor->Holder() || actor->IsTalking() || actor->input_external_handler_installed() ||
        actor->cam_Active() != actor->cam_FirstEye() ||
        actor->cam_Active()->m_Flags.test(CCameraBase::flRelativeLink)) {
        xr_gamepad_reset_aim_assist_xbox();
        return false;
    }
    const u32 slot = actor->inventory().GetActiveSlot();
    const CWeapon* weapon = smart_cast<CWeapon*>(actor->inventory().ActiveItem());
    if (!weapon || (slot != PISTOL_SLOT && slot != RIFLE_SLOT) || weapon->IsHidden() || weapon->IsHiding()) {
        xr_gamepad_reset_aim_assist_xbox();
        return false;
    }
    aiming = weapon->IsZoomEnabled() && (aiming || weapon->IsZoomed());
    if (aim.level != &level || aim.actor != actor || aim.weapon != weapon->ID() || aim.aiming != aiming) {
        aim.level = &level;
        aim.actor = actor;
        aim.weapon = weapon->ID();
        aim.aiming = aiming;
        aim.target = no_aim_target;
        aim.checked_at = milliseconds-aim_scan_ms;
        aim.override_active = false;
    }
    if (deflection >= override_stick || (aim.override_active && deflection > rearm_stick)) {
        aim.override_active = true;
        aim.target = no_aim_target;
        return false;
    }
    aim.override_active = false;

    const bool due = u32(milliseconds-aim.checked_at) >= aim_scan_ms;
    if (aim.target == no_aim_target && !due) return false;

    const AimLimits ads_limits = {xr_pad_aim_range_ads, xr_pad_aim_range_ads+4.f, .9902681f, .9702957f};
    const AimLimits hip_limits = {xr_pad_aim_range_hip, xr_pad_aim_range_hip+2.f, .9902681f, .9781476f};
    const AimLimits& limits = aiming ? ads_limits : hip_limits;
    CCameraBase& camera = *actor->cam_Active();
    const Fvector eye = Device.vCameraPosition;
    Fvector forward;
    forward.setHP(-camera.yaw,-camera.pitch);
    if (aim.target == no_aim_target) {
        aim.checked_at = milliseconds;
        find_aim_target(level,*actor,eye,forward,limits);
        if (aim.target == no_aim_target) return false;
    }

    CEntityAlive* target = smart_cast<CEntityAlive*>(level.Objects.net_Find(aim.target));
    Fvector centre, ray;
    float distance;
    const float alignment=aim_alignment(target,*actor,eye,forward,limits.retain_distance,centre,ray,distance);
    float heading=0.f, elevation=0.f;
    float lock_alignment=alignment;
    if (alignment > -1.f) {
        ray.getHP(heading,elevation);
        if (aiming) {
            heading-=atanf(aim.manual_offset.x/distance);
            elevation-=atanf(aim.manual_offset.y/distance);
            lock_alignment=Fvector().setHP(heading,elevation).dotproduct(forward);
        }
    }
    if (lock_alignment < limits.retain_cos) {
        aim.target = no_aim_target;
        aim.checked_at = milliseconds;
        aim.override_active = deflection > rearm_stick;
        return false;
    }
    // A held target is refreshed at the same rate as a search. Dead or removed targets drop each sample.
    if (due && aim.checked_at != milliseconds) {
        aim.checked_at = milliseconds;
        if (!aim_enemy(*target,*actor) || !aim_visible(level,*actor,*target,eye,ray,distance)) {
            aim.target = no_aim_target;
            return false;
        }
    }

    aim.distance=distance;
    const float elapsed = _min(seconds,.05f);
    if (aiming) {
        const float blend = 1.f-expf(-14.f*elapsed);
        turn_camera(camera,angle_normalize_signed(-heading-camera.yaw)*blend,
                    angle_normalize_signed(-elevation-camera.pitch)*blend,deg2rad(120.f)*elapsed);
    } else {
        Fvector previous;
        previous.sub(aim.centre,eye);
        float previous_heading, previous_elevation;
        previous.getHP(previous_heading,previous_elevation);
        // From the same eye position so moving the player does not cause automatic rotation.
        turn_camera(camera,angle_normalize_signed(previous_heading-heading)*.64f,
                    (previous_elevation-elevation)*.64f,deg2rad(40.f)*elapsed);
    }
    aim.centre = centre;
    return aiming;
}
#endif
