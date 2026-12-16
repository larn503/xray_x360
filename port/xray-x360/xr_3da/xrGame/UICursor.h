#pragma once
#ifdef _XBOX
void xr_input_cursor_mode_xbox(bool enabled);
#endif

#include "ui_base.h"
#include "UIStaticItem.h"

class CUIStatic;

class CUICursor:public pureRender
{
	bool			bVisible;
	Fvector2		vPos;
	Fvector2		vPrevPos;

	CUIStatic*		m_static;
	void			InitInternal	();
public:
					CUICursor		();
	virtual			~CUICursor		();
	virtual void	OnRender		();
	
	Fvector2		GetCursorPositionDelta();

	Fvector2		GetCursorPosition		();
	void			SetUICursorPosition		(Fvector2 pos);
	void			UpdateCursorPosition	();

	bool			IsVisible		() {return bVisible;}
#ifdef _XBOX
    void Show() {bVisible=true;xr_input_cursor_mode_xbox(true);}
#else
	void			Show			() {bVisible = true;}
#endif
#ifdef _XBOX
    void Hide() {bVisible=false;xr_input_cursor_mode_xbox(false);}
#else
	void			Hide			() {bVisible = false;}
#endif
};
