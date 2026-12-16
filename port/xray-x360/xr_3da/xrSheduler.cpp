#include "stdafx.h"
#ifdef _XBOX
#include "../xrCore/xr_lifetime_storage_xbox.h"
#endif
#include "xrSheduler.h"
#ifdef _XBOX
#include "../xbox360/runtime/session/frame_cpu_stats.h"
#include "../xbox360/runtime/session/scheduler_detail.inl"
#endif
#include "xr_object.h"
#ifdef _XBOX
extern "C" bool xr_smart_zone_collecting();
extern "C" void xr_smart_zone_dispatch(ISheduled*,u32);
extern "C" void xr_smart_zone_abort();
#include "../xbox360/runtime/session/scheduler_dwell.h"
#include "../xbox360/runtime/session/scheduler-frame-budget.h"
#include "../xbox360/runtime/session/scheduler-frame-budget.inc"

namespace scheduler_dwell {
static u64 threshold;
static Window window;

void begin(u64 counterFrequency)
{
    ZeroMemory(&window, sizeof(window));
    threshold = counterFrequency / 50;
}

const Window& end()
{
    threshold = 0;
    return window;
}

static void recordSlowUpdate(ISheduled* scheduled, u32 vtable, u64 elapsed, u32 delta)
{
    if (!threshold || elapsed < threshold)
        return;
    if (window.count == _countof(window.events)) {
        ++window.dropped;
        return;
    }
    const CObject* object = dynamic_cast<const CObject*>(scheduled);
    Event& event = window.events[window.count++];
    event.vtable = vtable;
    event.id = object ? object->ID() : u32(-1);
    event.frame = Device.dwFrame;
    event.updateDelta = delta;
    event.ticks = elapsed;
}
}
#endif

//#define DEBUG_SCHEDULER

float			psShedulerCurrent		= 10.f	;
float			psShedulerTarget		= 10.f	;
const	float	psShedulerReaction		= 0.1f	;
BOOL			g_bSheduleInProgress	= FALSE	;

//-------------------------------------------------------------------------------------
void CSheduler::Initialize		()
{
	m_processing_now	= false;
}

void CSheduler::Destroy			()
{
	internal_Registration		();

	for (u32 it=0; it<Items.size(); it++)
	{
		if (0==Items[it].Object)	
		{
			Items.erase(Items.begin()+it);
			it	--;
		}
	}
#ifdef DEBUG	
	if (!Items.empty())
	{
		string1024		_objects; _objects[0]=0;

		Msg				("! Sheduler work-list is not empty");
		for (u32 it=0; it<Items.size(); it++)
			Msg("%s",*Items[it].Object->shedule_Name().c_str());
	}
#endif // DEBUG
#ifdef _XBOX
    R_ASSERT2(!m_processing_now && !g_bSheduleInProgress && Items.empty() && ItemsRT.empty(),"Native scheduler teardown retains active tasks");
#endif
	ItemsRT.clear		();
	Items.clear			();
	ItemsProcessed.clear();
	Registration.clear	();
#ifdef _XBOX
    xr_release_storage_xbox(ItemsRT);xr_release_storage_xbox(Items);
    xr_release_storage_xbox(ItemsProcessed);xr_release_storage_xbox(Registration);
    Msg("XBOX_SCHEDULER_STORAGE_RELEASE containers=4");
#endif
}

void	CSheduler::internal_Registration()
{
	for (u32 it=0; it<Registration.size(); it++)
	{
		ItemReg&	R	= Registration	[it];
		if (R.OP)	{
			// register
			// search for paired "unregister"
			BOOL	bFoundAndErased		= FALSE;
			for (u32 pair=it+1; pair<Registration.size(); pair++)
			{
				ItemReg&	R_pair	= Registration	[pair];
				if	((!R_pair.OP)&&(R_pair.Object == R.Object))	{
					bFoundAndErased		= TRUE;
					Registration.erase	(Registration.begin()+pair	);
					break				;
				}
			}

			// register if non-paired
			if (!bFoundAndErased)		{
#ifdef DEBUG_SCHEDULER
				Msg						("SCHEDULER: internal register [%s][%x][%s]",*R.Object->shedule_Name(),R.Object,R.RT ? "true" : "false");
#endif // DEBUG_SCHEDULER
				internal_Register		(R.Object,R.RT);
			}
#ifdef DEBUG_SCHEDULER
			else 
				Msg						("SCHEDULER: internal register skipped, because unregister found [%s][%x][%s]","unknown",R.Object,R.RT ? "true" : "false");
#endif // DEBUG_SCHEDULER
		}
		else		{
			// unregister
			internal_Unregister			(R.Object,R.RT);
		}
	}
	Registration.clear	();
}

void CSheduler::internal_Register	(ISheduled* O, BOOL RT)
{
	VERIFY	(!O->shedule.b_locked)	;
	if (RT)
	{
		// Fill item structure
		Item						TNext;
		TNext.dwTimeForExecute		= Device.dwTimeGlobal;
		TNext.dwTimeOfLastExecute	= Device.dwTimeGlobal;
		TNext.Object				= O;
		TNext.scheduled_name		= O->shedule_Name();
		O->shedule.b_RT				= TRUE;

		ItemsRT.push_back			(TNext);
	} else {
		// Fill item structure
		Item						TNext;
		TNext.dwTimeForExecute		= Device.dwTimeGlobal;
		TNext.dwTimeOfLastExecute	= Device.dwTimeGlobal;
		TNext.Object				= O;
		TNext.scheduled_name		= O->shedule_Name();
		O->shedule.b_RT				= FALSE;

		// Insert into priority Queue
		Push						(TNext);
	}
}

bool CSheduler::internal_Unregister	(ISheduled* O, BOOL RT, bool warn_on_not_found)
{
	//the object may be already dead
	//VERIFY	(!O->shedule.b_locked)	;
	if (RT)
	{
		for (u32 i=0; i<ItemsRT.size(); i++)
		{
			if (ItemsRT[i].Object==O) {
#ifdef DEBUG_SCHEDULER
				Msg					("SCHEDULER: internal unregister [%s][%x][%s]","unknown",O,"true");
#endif // DEBUG_SCHEDULER
				ItemsRT.erase(ItemsRT.begin()+i);
				return				(true);
			}
		}
	} else {
		for (u32 i=0; i<Items.size(); i++)
		{
			if (Items[i].Object==O) {
#ifdef DEBUG_SCHEDULER
				Msg					("SCHEDULER: internal unregister [%s][%x][%s]",*Items[i].scheduled_name,O,"false");
#endif // DEBUG_SCHEDULER
				Items[i].Object	= NULL;
				return				(true);
			}
		}
	}

#ifdef DEBUG
	if (warn_on_not_found)
		Msg							("! scheduled object %s tries to unregister but is not registered",*O->shedule_Name());
#endif // DEBUG

	return							(false);
}

#ifdef DEBUG
bool CSheduler::Registered		(ISheduled *object) const
{
	u32							count = 0;
	typedef xr_vector<Item>		ITEMS;

	{
		ITEMS::const_iterator	I = ItemsRT.begin();
		ITEMS::const_iterator	E = ItemsRT.end();
		for ( ; I != E; ++I)
			if ((*I).Object == object) {
//				Msg				("0x%8x found in RT",object);
				count			= 1;
				break;
			}
	}
	{
		ITEMS::const_iterator	I = Items.begin();
		ITEMS::const_iterator	E = Items.end();
		for ( ; I != E; ++I)
			if ((*I).Object == object) {
//				Msg				("0x%8x found in non-RT",object);
				VERIFY			(!count);
				count			= 1;
				break;
			}
	}

	{
		ITEMS::const_iterator	I = ItemsProcessed.begin();
		ITEMS::const_iterator	E = ItemsProcessed.end();
		for ( ; I != E; ++I)
			if ((*I).Object == object) {
//				Msg				("0x%8x found in process items",object);
				VERIFY			(!count);
				count			= 1;
				break;
			}
	}

	typedef xr_vector<ItemReg>	ITEMS_REG;
	ITEMS_REG::const_iterator	I = Registration.begin();
	ITEMS_REG::const_iterator	E = Registration.end();
	for ( ; I != E; ++I) {
		if ((*I).Object == object) {
			if ((*I).OP) {
//				Msg				("0x%8x found in registration on register",object);
				VERIFY			(!count);
				++count;
			}
			else {
//				Msg				("0x%8x found in registration on UNregister",object);
				VERIFY			(count == 1);
				--count;
			}
		}
	}

	VERIFY						(!count || (count == 1));
	return						(count == 1);
}
#endif // DEBUG

void	CSheduler::Register		(ISheduled* A, BOOL RT				)
{
	VERIFY		(!Registered(A));

	ItemReg		R;
	R.OP		= TRUE				;
	R.RT		= RT				;
	R.Object	= A					;
	R.Object->shedule.b_RT	= RT	;

#ifdef DEBUG_SCHEDULER
	Msg			("SCHEDULER: register [%s][%x]",*A->shedule_Name(),A);
#endif // DEBUG_SCHEDULER

	Registration.push_back	(R);
}

void	CSheduler::Unregister	(ISheduled* A						)
{
	VERIFY		(Registered(A));

#ifdef DEBUG_SCHEDULER
	Msg			("SCHEDULER: unregister [%s][%x]",*A->shedule_Name(),A);
#endif // DEBUG_SCHEDULER

	if (m_processing_now) {
		if (internal_Unregister(A,A->shedule.b_RT,false))
			return;
	}

	ItemReg		R;
	R.OP		= FALSE				;
	R.RT		= A->shedule.b_RT	;
	R.Object	= A					;

	Registration.push_back			(R);
}

void CSheduler::EnsureOrder		(ISheduled* Before, ISheduled* After)
{
	VERIFY(Before->shedule.b_RT && After->shedule.b_RT);

	for (u32 i=0; i<ItemsRT.size(); i++)
	{
		if (ItemsRT[i].Object==After) 
		{
			Item	A			= ItemsRT[i];
			ItemsRT.erase		(ItemsRT.begin()+i);
			ItemsRT.push_back	(A);
			return;
		}
	}
}

void CSheduler::Push				(Item& I)
{
	Items.push_back	(I);
	std::push_heap	(Items.begin(), Items.end());
}

void CSheduler::Pop					()
{
	std::pop_heap	(Items.begin(), Items.end());
	Items.pop_back	();
}

void CSheduler::ProcessStep			()
{
	// Normal priority
	u32		dwTime					= Device.dwTimeGlobal;
	CTimer							eTimer;
	for (int i=0;!Items.empty() && Top().dwTimeForExecute < dwTime; ++i) {
		u32		delta_ms			= dwTime - Top().dwTimeForExecute;

		// Update
		Item	T					= Top	();
#ifdef DEBUG_SCHEDULER
		Msg		("SCHEDULER: process step [%s][%x][false]",*T.scheduled_name,T.Object);
#endif // DEBUG_SCHEDULER
		u32		Elapsed				= dwTime-T.dwTimeOfLastExecute;
		bool	condition;
#ifdef _XBOX
        if (scheduler_detail::active) ++scheduler_detail::window.visited;
#endif
		
#ifndef DEBUG
		__try {
#endif // DEBUG
#ifdef _XBOX
    const u64 neededAt=scheduler_detail::stamp();
#endif
			condition				= (NULL==T.Object || !T.Object->shedule_Needed());
#ifdef _XBOX
    scheduler_detail::finish(scheduler_detail::Needed,neededAt);
#ifndef DEBUG
		}
		__except(EXCEPTION_EXECUTE_HANDLER) {
            if (scheduler_detail::active) ++scheduler_detail::window.exceptions;
			Msg						("Scheduler tried to update object %s",*T.scheduled_name);
			FlushLog				();
			T.Object				= 0;
			continue;
		}
#endif // DEBUG
#else
#ifndef DEBUG
		}
		__except(EXCEPTION_EXECUTE_HANDLER) {
			Msg						("Scheduler tried to update object %s",*T.scheduled_name);
			FlushLog				();
			T.Object				= 0;
			continue;
		}
#endif // DEBUG
#endif

		if (condition) {
#ifdef _XBOX
            if (scheduler_detail::active) ++scheduler_detail::window.rejected;
#endif
			// Erase element
#ifdef DEBUG_SCHEDULER
			Msg						("SCHEDULER: process unregister [%s][%x][%s]",*T.scheduled_name,T.Object,"false");
#endif // DEBUG_SCHEDULER
//			if (T.Object)
//				Msg					("0x%08x UNREGISTERS because shedule_Needed() returned false",T.Object);
//			else
//				Msg					("UNREGISTERS unknown object");
			Pop						();
			continue;
		}

		// Insert into priority Queue
		Pop							();

#ifndef DEBUG
		__try {
#endif // DEBUG
			// Real update call
			// Msg						("------- %d:",Device.dwFrame);
#ifdef DEBUG
			T.Object->dbg_startframe	= Device.dwFrame;
			eTimer.Start				();
			LPCSTR		_obj_name		= T.Object->shedule_Name().c_str();
#endif // DEBUG

			// Calc next update interval
			u32		dwMin				= _max(u32(30),T.Object->shedule.t_min);
			u32		dwMax				= (1000+T.Object->shedule.t_max)/2;
#ifdef _XBOX
    const u64 scaleAt=scheduler_detail::stamp();
#endif
			float	scale				= T.Object->shedule_Scale	(); 
#ifdef _XBOX
    scheduler_detail::finish(scheduler_detail::Scale,scaleAt);
#endif
			u32		dwUpdate			= dwMin+iFloor(float(dwMax-dwMin)*scale);
			clamp	(dwUpdate,u32(_max(dwMin,u32(20))),dwMax);


//			try {
#ifdef _XBOX
                u32 address=0;
                if (scheduler_detail::active) {
                    // The XDK ABI stores this interface's vtable in its first word.
                    static_assert(sizeof(void*)==sizeof(address),"XDK vtable address width");
                    CopyMemory(&address,T.Object,sizeof(address));
                }
                const u64 updateAt=scheduler_detail::stamp();
                if (xr_smart_zone_collecting())
                    xr_smart_zone_dispatch(T.Object,clampr(Elapsed,u32(1),u32(_max(u32(T.Object->shedule.t_max),u32(1000)))));
                else
#endif
				T.Object->shedule_Update	(clampr(Elapsed,u32(1),u32(_max(u32(T.Object->shedule.t_max),u32(1000)))) );
#ifdef _XBOX
                const u64 elapsed=scheduler_detail::finish(scheduler_detail::Update,updateAt);
                scheduler_detail::attribute(address,elapsed);
                scheduler_dwell::recordSlowUpdate(T.Object,address,elapsed,Elapsed);
                if (scheduler_frame::measuring)
                    scheduler_frame::window.max_update_late_ms = _max(scheduler_frame::window.max_update_late_ms,delta_ms);
#endif
//			} catch (...) {
#ifdef DEBUG
//				Msg		("! xrSheduler: object '%s' raised an exception", _obj_name);
//				throw	;
#endif
//			}
#ifdef DEBUG
			u32	execTime				= eTimer.GetElapsed_ms		();
#endif

			// Fill item structure
			Item						TNext;
			TNext.dwTimeForExecute		= dwTime+dwUpdate;
			TNext.dwTimeOfLastExecute	= dwTime;
			TNext.Object				= T.Object;
#ifdef _XBOX
    const u64 nameAt=scheduler_detail::stamp();
#endif
			TNext.scheduled_name		= T.Object->shedule_Name();
#ifdef _XBOX
    scheduler_detail::finish(scheduler_detail::Name,nameAt);
#endif

			ItemsProcessed.push_back	(TNext);
#ifdef DEBUG
//		u32	execTime				= eTimer.GetElapsed_ms		();
			// VERIFY3					(T.Object->dbg_update_shedule == T.Object->dbg_startframe, "Broken sequence of calls to 'shedule_Update'", _obj_name );
			if (delta_ms> 3*dwUpdate)	{
				//Msg	("! xrSheduler: failed to shedule object [%s] (%dms)",	_obj_name, delta_ms	);
			}
			if (execTime> 15)			{
				Msg	("* xrSheduler: too much time consumed by object [%s] (%dms)",	_obj_name, execTime	);
			}
#endif
#ifdef _XBOX
#ifndef DEBUG
		}
		__except(EXCEPTION_EXECUTE_HANDLER) {
            xr_smart_zone_abort();
            if (scheduler_detail::active) ++scheduler_detail::window.exceptions;
			Msg						("Scheduler tried to update object %s",*T.scheduled_name);
			FlushLog				();
			T.Object				= 0;
			continue;
		}
#endif // DEBUG
#else
#ifndef DEBUG
		}
		__except(EXCEPTION_EXECUTE_HANDLER) {
			Msg						("Scheduler tried to update object %s",*T.scheduled_name);
			FlushLog				();
			T.Object				= 0;
			continue;
		}
#endif // DEBUG
#endif

		// 
#ifdef _XBOX
        if (scheduler_frame::check_each) {
            // Always allow the first callback to run. Keep later due items in the heap.
            if (Items.empty() || Top().dwTimeForExecute >= dwTime) break;
        } else
        if ((i % 3) != (3 - 1))
            continue;
#else
		if ((i % 3) != (3 - 1))
			continue;
#endif

#ifdef _XBOX
        if (scheduler_frame::measuring) ++scheduler_frame::window.deadline_checks;
        if (CPU::QPC() > cycles_limit)		{
            if (scheduler_detail::active) ++scheduler_detail::window.budgetStops;
            if (scheduler_frame::measuring) ++scheduler_frame::window.budget_stops;
#else
		if (CPU::QPC() > cycles_limit)		{
#endif
			// we have maxed out the load - increase heap
			psShedulerTarget		+= (psShedulerReaction * 3);
			break;
		}
	}

#ifdef _XBOX
    if (scheduler_frame::measuring && !Items.empty() && Top().dwTimeForExecute < dwTime) {
        ++scheduler_frame::window.deferred_frames;
        const u32 age = dwTime-Top().dwTimeForExecute;
        scheduler_frame::window.max_due_ms = _max(scheduler_frame::window.max_due_ms,age);
    }
#endif
	// Push "processed" back
	while (ItemsProcessed.size())	{
		Push	(ItemsProcessed.back())	;
		ItemsProcessed.pop_back		()	;
	}

	// always try to decrease target
	psShedulerTarget	-= psShedulerReaction;
}
/*
void CSheduler::Switch				()
{
	if (fibered)	
	{
		fibered						= FALSE;
		SwitchToFiber				(fiber_main);
	}
}
*/
void CSheduler::Update				()
{
#ifdef _XBOX
    cordon_cpu::Scope cpu(cordon_cpu::SchedulerCalls, cordon_cpu::SchedulerTotal, cordon_cpu::SchedulerBookkeeping);
#endif
	R_ASSERT						(Device.Statistic);
	// Initialize
	Device.Statistic->Sheduler.Begin();
	cycles_start					= CPU::QPC			();
	cycles_limit					= CPU::qpc_freq * u64 (iCeil(psShedulerCurrent)) / 1000i64 + cycles_start;
	internal_Registration			();
	g_bSheduleInProgress			= TRUE;

#ifdef DEBUG_SCHEDULER
	Msg								("SCHEDULER: PROCESS STEP %d",Device.dwFrame);
#endif // DEBUG_SCHEDULER
#ifdef _XBOX
    cpu.next(cordon_cpu::SchedulerRealtime);
#endif
	// Realtime priority
	m_processing_now				= true;
	u32	dwTime						= Device.dwTimeGlobal;
	for (u32 it=0; it<ItemsRT.size(); it++)
	{
		Item&	T					= ItemsRT[it];
		R_ASSERT					(T.Object);
#ifdef DEBUG_SCHEDULER
		Msg							("SCHEDULER: process step [%s][%x][true]",*T.Object->shedule_Name(),T.Object);
#endif // DEBUG_SCHEDULER
		if(!T.Object->shedule_Needed()){
#ifdef DEBUG_SCHEDULER
			Msg						("SCHEDULER: process unregister [%s][%x][%s]",*T.Object->shedule_Name(),T.Object,"false");
#endif // DEBUG_SCHEDULER
			T.dwTimeOfLastExecute	= dwTime;
			continue;
		}

		u32	Elapsed					= dwTime-T.dwTimeOfLastExecute;
#ifdef DEBUG
		VERIFY						(T.Object->dbg_startframe != Device.dwFrame);
		T.Object->dbg_startframe	= Device.dwFrame;
#endif
#ifdef _XBOX
        u32 vtable = 0;
        const u64 started = scheduler_frame::measuring ? CPU::QPC() : 0;
        if (started) CopyMemory(&vtable,T.Object,sizeof(vtable));
#endif
		T.Object->shedule_Update	(Elapsed);
#ifdef _XBOX
        if (started) scheduler_frame::record_realtime(vtable,CPU::QPC()-started);
#endif
		T.dwTimeOfLastExecute		= dwTime;
	}

#ifdef _XBOX
    cpu.next(cordon_cpu::SchedulerNormal);
#endif
	// Normal (sheduled)
	ProcessStep						();
#ifdef _XBOX
    cpu.next(cordon_cpu::SchedulerBookkeeping);
#endif
	m_processing_now				= false;
#ifdef DEBUG_SCHEDULER
	Msg								("SCHEDULER: PROCESS STEP FINISHED %d",Device.dwFrame);
#endif // DEBUG_SCHEDULER
	clamp							(psShedulerTarget,3.f,66.f);
	psShedulerCurrent				= 0.9f*psShedulerCurrent + 0.1f*psShedulerTarget;
	Device.Statistic->fShedulerLoad	= psShedulerCurrent;

	// Finalize
	g_bSheduleInProgress			= FALSE;
	internal_Registration			();
	Device.Statistic->Sheduler.End	();
}
