#pragma once
// Installed xboxkrnl.lib exports this real diagnostic routine. Keep the import
// private to this isolated probe; production engine services are not replaced.
extern "C" ULONG __cdecl DbgPrint(const char* format,...);
