#include "stdafx.h"
#include "uicursor.h"
#ifdef _XBOX
#include "../xr_input.h"
#endif

#include "../CustomHUD.h"
#include "UI.h"
#include "HUDManager.h"
#include "ui/UIStatic.h"
#ifdef _XBOX
#include "../IGame_Level.h"
#include "MainMenu.h"
#include "Level.h"
#include "UIGameSP.h"
#include "ui/UIButton.h"
#include "ui/UICellItem.h"
#include "ui/UIComboBox.h"
#include "ui/UICustomEdit.h"
#include "ui/UIDragDropListEx.h"
#include "ui/UIDialogWnd.h"
#include "ui/UIInventoryWnd.h"
#include "ui/UIListBoxItem.h"
#include "ui/UIListItem.h"
#include "ui/UIListWnd.h"
#include "ui/UIMMShniaga.h"
#include "ui/UIScrollView.h"
#include "ui/UITrackBar.h"
#include "ui/UIMapWnd.h"
#include "ui/UIPdaWnd.h"
#include "ui/UIScrollBar.h"
#include "ui/UITabControl.h"
#include "ui/UITalkDialogWnd.h"
#include "ui/UITalkWnd.h"
#include "ui/UICarBodyWnd.h"
#include "ui/UITradeWnd.h"

namespace {
CUIDialogWnd* gamepad_cursor_dialog(IInputReceiver* receiver)
{
    CMainMenu* menu = dynamic_cast<CMainMenu*>(receiver);
    if (menu && menu->IsActive())
        return menu->MainInputReceiver();
    if (g_pGameLevel && receiver == g_pGameLevel && g_pGameLevel->pHUD) {
        CUI* ui = HUD().GetUI();
        CUIDialogWnd* dialog = ui ? ui->MainInputReceiver() : NULL;
        if (dynamic_cast<CUIInventoryWnd*>(dialog) || dynamic_cast<CUITalkWnd*>(dialog) ||
            dynamic_cast<CUIPdaWnd*>(dialog) || dynamic_cast<CUICarBodyWnd*>(dialog) ||
            dynamic_cast<CChangeLevelWnd*>(dialog) ||
            (dialog && dialog->WindowName() == "xbox_code_panel"))
            return dialog;
    }
    return NULL;
}

bool is_gamepad_target(CUIWindow& window, CUIMMShniaga* rows)
{
    return (rows && rows->IsGamepadRow(&window)) || dynamic_cast<CUIButton*>(&window) ||
        dynamic_cast<CUITrackBar*>(&window) || dynamic_cast<CUIComboBox*>(&window) ||
        dynamic_cast<CUICustomEdit*>(&window) || dynamic_cast<CUIListItem*>(&window) ||
        dynamic_cast<CUIListBoxItem*>(&window) || dynamic_cast<CUICellItem*>(&window);
}

bool gamepad_point(const Frect& rect, const Frect& clip, Fvector2& point)
{
    const float left = _max(rect.x1,clip.x1), right = _min(rect.x2,clip.x2);
    const float top = _max(rect.y1,clip.y1), bottom = _min(rect.y2,clip.y2);
    if (left >= right || top >= bottom) return false;
    point.set((left+right)*.5f,(top+bottom)*.5f);
    return true;
}

bool move_conversation_cursor(CUIDialogWnd& dialog, CUITalkDialogWnd& conversation, int step)
{
    CUIScrollView& questions = *conversation.GamepadQuestions();
    // Refresh rows after the conversation has changed them.
    questions.Update();
    Frect viewport;
    questions.GetAbsoluteRect(viewport);
    CUICursor* cursor = GetUICursor();
    const Fvector2 origin = cursor->GetCursorPosition();
    xr_vector<CUIWindow*> targets;
    int selected = -1;
    for (u32 i=0; i!=questions.GetSize(); ++i) {
        CUIQuestionItem* row = static_cast<CUIQuestionItem*>(questions.GetItem(i));
        CUIWindow* button = row->m_text;
        if (!row->IsShown() || !row->IsEnabled() || !button->IsShown() || !button->IsEnabled())
            continue;
        Frect rect;
        button->GetAbsoluteRect(rect);
        if (viewport.in(origin.x,origin.y) && rect.in(origin.x,origin.y)) selected = int(targets.size());
        targets.push_back(button);
    }
    CUIWindow* trade = &conversation.UIToTradeButton;
    if (trade->IsShown() && trade->IsEnabled()) {
        Frect rect;
        trade->GetAbsoluteRect(rect);
        if (rect.in(origin.x,origin.y)) selected = int(targets.size());
        targets.push_back(trade);
    }
    if (targets.empty()) return false;
    const int last = int(targets.size())-1;
    const int next = selected < 0 ? (step > 0 ? 0 : last) : _max(0,_min(last,selected+step));
    CUIWindow* target = targets[next];
    Frect rect, clip;
    clip.set(0.f,0.f,UI_BASE_WIDTH,UI_BASE_HEIGHT);
    target->GetAbsoluteRect(rect);
    if (target != trade) {
        clip = viewport;
        const float delta = rect.y1 < viewport.y1 ? rect.y1-viewport.y1 :
            (rect.y2 > viewport.y2 ? rect.y2-viewport.y2 : 0.f);
        if (delta) {
            questions.SetScrollPos(questions.ScrollBar()->GetScrollPos() +
                (delta > 0.f ? -iFloor(-delta) : iFloor(delta)));
            target->GetAbsoluteRect(rect);
        }
    }
    Fvector2 point;
    if (!gamepad_point(rect,clip,point)) return false;
    cursor->SetUICursorPosition(point);
    dialog.IR_OnMouseMove(0,0);
    return true;
}

struct PdaScrollTarget {
    CUIWindow* window;
    float score;

    PdaScrollTarget() : window(NULL), score(0.f) {}

    void visit(CUIWindow& item, const Fvector2& pointer)
    {
        if (!item.IsShown() || !item.IsEnabled()) return;
        CUIScrollView* view = dynamic_cast<CUIScrollView*>(&item);
        CUIListWnd* list = dynamic_cast<CUIListWnd*>(&item);
        if (view || list) {
            CUIScrollBar* bar = view ? view->ScrollBar() : NULL;
            const bool available = view ? (bar && bar->GetMaxRange()-bar->GetMinRange()+1 > bar->GetPageSize()) :
                (list->GetItemsCount() && list->IsScrollBarEnabled());
            if (available) {
                Frect rect;
                item.GetAbsoluteRect(rect);
                const float rank = rect.in(pointer.x,pointer.y) ? 2.f : 1.f;
                const float value = rank + rect.width()*rect.height()/(2.f*UI_BASE_WIDTH*UI_BASE_HEIGHT);
                if (value > score) {
                    score = value;
                    window = &item;
                }
            }
            return;
        }
        CUIWindow::WINDOW_LIST& children = item.GetChildWndList();
        for (CUIWindow::WINDOW_LIST::iterator it=children.begin(); it!=children.end(); ++it)
            visit(**it,pointer);
    }
};

struct CursorSearch {
    const Fvector2 origin;
    const int dx, dy;
    bool on_target, on_scroll, has_next, has_nearest;
    float best, nearest;
    Fvector2 next, closest;

    CursorSearch(Fvector2 initial, int x, int y)
        : origin(initial), dx(x), dy(y), on_target(false), on_scroll(false),
          has_next(false), has_nearest(false), best(0.f), nearest(0.f) {}

    void consider(const Frect& rect)
    {
        Fvector2 point;
        point.set((rect.x1+rect.x2)*.5f, (rect.y1+rect.y2)*.5f);
        const float x = point.x-origin.x, y = point.y-origin.y;
        const float distance = x*x+y*y;
        if (!has_nearest || distance < nearest) {
            has_nearest = true;
            nearest = distance;
            closest = point;
        }
        if (rect.in(origin.x, origin.y)) {
            on_target = true;
            return;
        }
        const float forward = x*dx+y*dy;
        if (forward <= 1.f) return;
        const float across = x*dy+y*dx;
        const float score = forward*forward+4.f*across*across;
        if (!has_next || score < best) {
            has_next = true;
            best = score;
            next = point;
        }
    }

    void visit(CUIWindow& window, const Frect& clip, CUIMMShniaga* rows)
    {
        if (!window.IsShown() || !window.IsEnabled() || dynamic_cast<CUIScrollBar*>(&window))
            return;
        Frect rect;
        window.GetAbsoluteRect(rect);
        rect.set(_max(rect.x1,clip.x1), _max(rect.y1,clip.y1),
            _min(rect.x2,clip.x2), _min(rect.y2,clip.y2));
        if (rect.width() < 2.f || rect.height() < 2.f) return;
        if (is_gamepad_target(window, rows)) consider(rect);
        if (rect.in(origin.x, origin.y) && (dynamic_cast<CUIScrollView*>(&window) ||
            dynamic_cast<CUIListWnd*>(&window) || dynamic_cast<CUIDragDropListEx*>(&window)))
            on_scroll = true;
        if (CUIMMShniaga* shniaga = dynamic_cast<CUIMMShniaga*>(&window)) rows = shniaga;
        CUIWindow::WINDOW_LIST& children = window.GetChildWndList();
        for (CUIWindow::WINDOW_LIST::iterator it=children.begin(); it!=children.end(); ++it)
            visit(**it, rect, rows);
    }
};
}

bool xr_ui_move_gamepad_cursor(IInputReceiver* receiver, int dx, int dy)
{
    CUIDialogWnd* dialog = gamepad_cursor_dialog(receiver);
    if (!dialog || !dialog->IsEnabled() || !dialog->IsShown() ||
        (Device.Paused() && !dialog->WorkInPause()) || CUIDragDropListEx::m_drag_item)
        return false;

    CUICursor* cursor = GetUICursor();
    if (!cursor->IsVisible()) return false;
    CUIWindow* surface = dialog;
    if (CUITalkWnd* talk = dynamic_cast<CUITalkWnd*>(dialog)) {
        CUITalkDialogWnd* conversation = talk->GamepadConversation();
        if (conversation->IsShown() && conversation->IsEnabled())
            return move_conversation_cursor(*dialog,*conversation,dy ? dy : dx);
        if (talk->GamepadTrade()->IsShown()) surface = talk->GamepadTrade();
    }
    // A mouse-captured popup owns the click; keep navigation inside it.
    while (CUIWindow* capture = surface->GetMouseCapturer()) {
        if (capture == surface || !capture->IsShown() || !capture->IsEnabled()) break;
        surface = capture;
    }
    Frect clip;
    clip.set(0.f, 0.f, UI_BASE_WIDTH, UI_BASE_HEIGHT);
    CursorSearch search(cursor->GetCursorPosition(), dx, dy);
    search.visit(*surface, clip, NULL);
    if (search.has_next || (!search.on_target && search.has_nearest)) {
        cursor->SetUICursorPosition(search.has_next ? search.next : search.closest);
        dialog->IR_OnMouseMove(0, 0);
        return true;
    }
    if (dy && search.on_scroll) {
        dialog->IR_OnMouseWheel(-dy);
        return true;
    }
    return false;
}

bool xr_ui_gamepad_take_all(IInputReceiver* receiver)
{
    CUICarBodyWnd* loot = dynamic_cast<CUICarBodyWnd*>(gamepad_cursor_dialog(receiver));
    return loot && (!Device.Paused() || loot->WorkInPause()) && loot->GamepadTakeAll();
}

bool xr_ui_gamepad_pda(IInputReceiver* receiver, int tab, int zoom, float x, float y, float seconds)
{
    static CUIWindow* scroll_window = NULL;
    static float scroll_remainder = 0.f;
    CUIPdaWnd* pda = dynamic_cast<CUIPdaWnd*>(gamepad_cursor_dialog(receiver));
    if (!pda || !pda->IsShown() || !pda->IsEnabled() ||
        (Device.Paused() && !pda->WorkInPause())) {
        scroll_window = NULL;
        scroll_remainder = 0.f;
        return false;
    }
    if (tab) {
        CUITabControl& tabs = *pda->GamepadTabs();
        const int count = tabs.GetTabsCount();
        int index = tabs.GetActiveIndex();
        for (int i=0; i<count; ++i) {
            index = (index+tab+count)%count;
            CUIButton* button = tabs.GetButtonByIndex(index);
            if (button && button->IsShown() && button->IsEnabled()) {
                tabs.SetNewActiveTab(index);
                break;
            }
        }
        scroll_window = NULL;
        scroll_remainder = 0.f;
    }
    CUIWindow* page = pda->GamepadPage();
    const float elapsed = _min(seconds,.1f);
    if (page == pda->UIMapWnd) {
        pda->UIMapWnd->GamepadView(zoom,-480.f*x*elapsed,480.f*y*elapsed);
        return true;
    }
    if (page && y) {
        PdaScrollTarget target;
        target.visit(*page,GetUICursor()->GetCursorPosition());
        if (target.window != scroll_window) {
            scroll_window = target.window;
            scroll_remainder = 0.f;
        }
        if (CUIScrollView* view = dynamic_cast<CUIScrollView*>(scroll_window)) {
            const float distance = scroll_remainder-420.f*y*elapsed;
            const int pixels = int(distance);
            scroll_remainder = distance-float(pixels);
            if (pixels) view->SetScrollPos(view->ScrollBar()->GetScrollPos()+pixels);
        } else if (CUIListWnd* list = dynamic_cast<CUIListWnd*>(scroll_window)) {
            const float distance = scroll_remainder-14.f*y*elapsed;
            const int rows = int(distance);
            scroll_remainder = distance-float(rows);
            if (rows) list->ScrollToPos(list->GetListPosition()+rows);
        }
    } else {
        scroll_window = NULL;
        scroll_remainder = 0.f;
    }
    return false;
}
#endif


#define C_DEFAULT	D3DCOLOR_XRGB(0xff,0xff,0xff)

CUICursor::CUICursor()
{    
	bVisible				= false;
	vPos.set				(0.f,0.f);
#ifdef _XBOX
    SetUICursorPosition(Fvector2().set(UI_BASE_WIDTH/2.f, UI_BASE_HEIGHT/2.f));
    vPrevPos = vPos;
#endif
	InitInternal			();
	Device.seqRender.Add	(this,2);
}
//--------------------------------------------------------------------
CUICursor::~CUICursor	()
{
#ifdef _XBOX
    if(IsVisible())Hide();
#endif
	xr_delete				(m_static);
	Device.seqRender.Remove	(this);
}

void CUICursor::InitInternal()
{
	m_static					= xr_new<CUIStatic>();
	m_static->InitTextureEx		("ui\\ui_ani_cursor", "hud\\cursor");
	Frect						rect;
	rect.set					(0.0f,0.0f,40.0f,40.0f);
	m_static->SetOriginalRect	(rect);
	Fvector2					sz;
	sz.set						(rect.rb);
	if(UI()->is_16_9_mode())
		sz.x					/= 1.2f;

	m_static->SetWndSize		(sz);
	m_static->SetStretchTexture	(true);
}

//--------------------------------------------------------------------
u32 last_render_frame = 0;
void CUICursor::OnRender	()
{
	if( !IsVisible() ) return;
#ifdef DEBUG
	VERIFY(last_render_frame != Device.dwFrame);
	last_render_frame = Device.dwFrame;

	if(bDebug)
	{
	CGameFont* F		= UI()->Font()->pFontDI;
	F->SetAligment		(CGameFont::alCenter);
	F->SetHeightI		(0.02f);
	F->OutSetI			(0.f,-0.9f);
	F->SetColor			(0xffffffff);
	Fvector2			pt = GetCursorPosition();
	F->OutNext			("%f-%f",pt.x, pt.y);
	}
#endif

	m_static->SetWndPos	(vPos);
	m_static->Update	();
	m_static->Draw		();
}

Fvector2 CUICursor::GetCursorPosition()
{
	return  vPos;
}

Fvector2 CUICursor::GetCursorPositionDelta()
{
	Fvector2 res_delta;

	res_delta.x = vPos.x - vPrevPos.x;
	res_delta.y = vPos.y - vPrevPos.y;
	return res_delta;
}

void CUICursor::UpdateCursorPosition()
{

	POINT		p;
#ifdef _XBOX
    R_ASSERT2(pInput,"UI cursor requires native input");
    Ivector2 actual;pInput->iGetMousePos_xbox(actual);p.x=actual.x;p.y=actual.y;
#else
	BOOL r		= GetCursorPos(&p);
	R_ASSERT	(r);
	ScreenToClient(Device.m_hWnd,&p);
#endif

	vPrevPos = vPos;

#ifdef _XBOX
    // Clamp aligned locals before writing the packed cursor position.
    float x = float(p.x) * (UI_BASE_WIDTH / float(Device.dwWidth));
    float y = float(p.y) * (UI_BASE_HEIGHT / float(Device.dwHeight));
    clamp(x, 0.f, UI_BASE_WIDTH);
    clamp(y, 0.f, UI_BASE_HEIGHT);
    vPos.set(x, y);
#else
	vPos.x			= (float)p.x * (UI_BASE_WIDTH/(float)Device.dwWidth);
	vPos.y			= (float)p.y * (UI_BASE_HEIGHT/(float)Device.dwHeight);
	clamp			(vPos.x, 0.f, UI_BASE_WIDTH);
	clamp			(vPos.y, 0.f, UI_BASE_HEIGHT);
#endif
}

void CUICursor::SetUICursorPosition(Fvector2 pos)
{
#ifdef _XBOX
    float x = pos.x;
    float y = pos.y;
    clamp(x, 0.f, UI_BASE_WIDTH);
    clamp(y, 0.f, UI_BASE_HEIGHT);
    vPos.set(x, y);
#else
	vPos		= pos;
#endif
	POINT		p;
	p.x			= iFloor(vPos.x / (UI_BASE_WIDTH/(float)Device.dwWidth));
	p.y			= iFloor(vPos.y / (UI_BASE_HEIGHT/(float)Device.dwHeight));

#ifdef _XBOX
    R_ASSERT2(pInput,"UI cursor requires native input");
    R_ASSERT(pInput->iSetMousePos_xbox(p.x,p.y));
#else
	ClientToScreen(Device.m_hWnd,&p);
	SetCursorPos(p.x, p.y);
#endif
}
