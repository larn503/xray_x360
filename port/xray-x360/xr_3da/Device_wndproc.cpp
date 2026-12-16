#include "stdafx.h"

static bool g_windowMoveInProgress = false;

static void UpdateWindowedCursorClip(HWND hWnd)
{
	if (!strstr(Core.Params,"-i"))
		return;

	if (g_windowMoveInProgress || !Device.b_is_Active || psDeviceFlags.test(rsFullscreen)) {
		ClipCursor(NULL);
		return;
	}

	RECT bounds;
	if (GetWindowRect(hWnd,&bounds))
		ClipCursor(&bounds);
}

//-----------------------------------------------------------------------------
// Name: WndProc()
// Desc: Static msg handler which passes messages to the application class.
//-----------------------------------------------------------------------------
LRESULT CALLBACK WndProc( HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam )
{
	switch(uMsg)
	{
	case WM_ACTIVATE:
		{
			Device.OnWM_Activate			(wParam, lParam);
			UpdateWindowedCursorClip(hWnd);
/*
			u16 fActive						= LOWORD(wParam);
			BOOL fMinimized					= (BOOL) HIWORD(wParam);
			BOOL bActive					= ((fActive!=WA_INACTIVE) && (!fMinimized))?TRUE:FALSE;

			if (bActive!=Device.bActive)
			{
				Device.bActive				= bActive;

				if (Device.b_is_Active)	
				{
					Device.seqAppActivate.Process(rp_AppActivate);
#ifndef		DEDICATED_SERVER
						ShowCursor			(FALSE);
#endif
				}else	
				{
					Device.seqAppDeactivate.Process(rp_AppDeactivate);
					ShowCursor				(TRUE);
				}
			}
*/
		}


		break;
	case WM_MOVE:
	case WM_SIZE:
		UpdateWindowedCursorClip(hWnd);
		break;
	case WM_ENTERSIZEMOVE:
		g_windowMoveInProgress = true;
		if (strstr(Core.Params,"-i"))
			ClipCursor(NULL);
		break;
	case WM_EXITSIZEMOVE:
		g_windowMoveInProgress = false;
		UpdateWindowedCursorClip(hWnd);
		break;
	case WM_SETCURSOR:
		return 1;
	case WM_SYSCOMMAND:
		// Allow moving the captioned window while keeping fullscreen fixed.
		switch( wParam & 0xfff0 )
		{
		case SC_MOVE:
			if (psDeviceFlags.test(rsFullscreen))
				return 1;
			break;
		case SC_SIZE:
		case SC_MAXIMIZE:
		case SC_MONITORPOWER:
		return 1;
		break;
		}
		break;
	case WM_CLOSE:
		return 0;
	case WM_DESTROY:
		if (strstr(Core.Params,"-i"))
			ClipCursor(NULL);
		break;
	case WM_KEYDOWN:
		break;
	default:
		break;
	}
	return DefWindowProc(hWnd,uMsg,wParam,lParam);
}
