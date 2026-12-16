#pragma once

// Included by the Debug diagnostic after the existing trace lock definitions.
const char debug_fault_path[] = "game:\\working_frames_debug_fault.log";
HANDLE debug_startup_log = INVALID_HANDLE_VALUE;
u32 debug_startup_cycle = 0;
u32 debug_startup_lines = 0;
volatile LONG debug_fault_recorded = 0;

void debug_trace_line(LPCSTR text, bool flush)
{
    if (debug_startup_log == INVALID_HANDLE_VALUE)
        return;
    char row[1050];
    const int length = _snprintf_s(row, sizeof(row), _TRUNCATE, "%.1024s\r\n", text);
    DWORD written = 0;
    if (length <= 0 || !WriteFile(debug_startup_log, row, DWORD(length), &written, NULL) ||
        written != DWORD(length) || (flush && !FlushFileBuffers(debug_startup_log)))
        stage_error = true;
}

void debug_trace_message(LPCSTR text)
{
    if (debug_startup_log == INVALID_HANDLE_VALUE || debug_startup_lines == 1024)
        return;
    ++debug_startup_lines;
    debug_trace_line(text, debug_startup_lines % 16 == 0);
    if (debug_startup_lines == 1024)
        debug_trace_line("DEBUG_STARTUP_LOG_LIMIT", true);
}

void debug_trace_stage(LPCSTR text)
{
    enter();
    debug_trace_line(text, true);
    leave();
}

void debug_trace_open(u32 cycle)
{
    debug_startup_cycle = cycle;
    debug_startup_lines = 0;
    char path[96];
    sprintf_s(path, "game:\\working_frames_debug_startup_c%u.log", cycle);
    debug_startup_log = CreateFileA(path, GENERIC_WRITE, FILE_SHARE_READ,
        NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (debug_startup_log == INVALID_HANDLE_VALUE)
        stage_error = true;
    debug_trace_line("DEBUG_STARTUP_BEGIN", true);
}

void debug_trace_close(LPCSTR reason)
{
    enter();
    if (debug_startup_log != INVALID_HANDLE_VALUE) {
        debug_trace_line(reason, true);
        if (!CloseHandle(debug_startup_log))
            stage_error = true;
        debug_startup_log = INVALID_HANDLE_VALUE;
    }
    leave();
}

LONG debug_startup_exception(EXCEPTION_POINTERS* exception)
{
    if (!exception || !exception->ExceptionRecord ||
        InterlockedCompareExchange(&debug_fault_recorded, 1, 0))
        return EXCEPTION_CONTINUE_SEARCH;

    const EXCEPTION_RECORD& fault = *exception->ExceptionRecord;
    const CONTEXT* regs = exception->ContextRecord;
    const bool has_access = fault.ExceptionCode == EXCEPTION_ACCESS_VIOLATION && fault.NumberParameters >= 2;
    char row[540];
    const int length = sprintf_s(row,
        "DEBUG_EXCEPTION cycle=%u code=%08x address=%08x pc=%08x lr=%08x sp=%08x r3=%08x r11=%08x access=%u target=%08x\r\n",
        debug_startup_cycle, u32(fault.ExceptionCode), u32(reinterpret_cast<ULONG_PTR>(fault.ExceptionAddress)),
        regs ? u32(regs->Iar) : 0, regs ? u32(regs->Lr) : 0, regs ? u32(regs->Gpr1) : 0,
        regs ? u32(regs->Gpr3) : 0, regs ? u32(regs->Gpr11) : 0,
        has_access ? u32(fault.ExceptionInformation[0]) : ~0u, has_access ? u32(fault.ExceptionInformation[1]) : 0);
    const HANDLE file = CreateFileA(debug_fault_path, GENERIC_WRITE, FILE_SHARE_READ,
        NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file != INVALID_HANDLE_VALUE) {
        DWORD written = 0;
        if (length > 0 && WriteFile(file, row, DWORD(length), &written, NULL) && written == DWORD(length))
            FlushFileBuffers(file);
        CloseHandle(file);
    }
    if (debug_startup_log != INVALID_HANDLE_VALUE)
        FlushFileBuffers(debug_startup_log);
    return EXCEPTION_CONTINUE_SEARCH;
}

void debug_run_startup()
{
    __try {
        Startup();
    } __except (debug_startup_exception(GetExceptionInformation())) {
        // Preserve the platform's exception dispatch.
    }
}
