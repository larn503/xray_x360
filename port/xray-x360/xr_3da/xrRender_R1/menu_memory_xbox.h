#pragma once

#ifdef _XBOX
// Optional callback owned by the live XCEL pack. The menu can free only its
// retained, non-visible cells before rebuilding the dialog.
__declspec(selectany) u32 (*xr_menu_cell_reclaim_xbox)(u32) = NULL;
#endif
