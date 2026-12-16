#include "pch_script.h"
#include "script_storage.h"
#include "ai_debug.h"

#ifdef _XBOX
int CScriptStorage::vscript_log		(ScriptStorage::ELuaMessageType tLuaMessageType, LPCSTR caFormat, va_list marker)
{
#ifndef DEBUG
    if(tLuaMessageType!=ScriptStorage::eLuaMessageTypeError)return 0;
#else
#ifndef NO_XRGAME_SCRIPT_ENGINE
    if(tLuaMessageType!=ScriptStorage::eLuaMessageTypeError&&!psAI_Flags.test(aiLua))return 0;
#endif
#endif
    // Bound native diagnostics and use the real Core sink; no accumulating IDE buffer.
    LPCSTR prefix="! [LUA][UNKNOWN_TYPE]";
    switch(tLuaMessageType) {
        case ScriptStorage::eLuaMessageTypeInfo: prefix="* [LUA]";break;
        case ScriptStorage::eLuaMessageTypeError: prefix="! [LUA]";break;
        case ScriptStorage::eLuaMessageTypeMessage: prefix="[LUA]";break;
        case ScriptStorage::eLuaMessageTypeHookCall: prefix="[LUA][HOOK_CALL]";break;
        case ScriptStorage::eLuaMessageTypeHookReturn: prefix="[LUA][HOOK_RETURN]";break;
        case ScriptStorage::eLuaMessageTypeHookLine: prefix="[LUA][HOOK_LINE]";break;
        case ScriptStorage::eLuaMessageTypeHookCount: prefix="[LUA][HOOK_COUNT]";break;
        case ScriptStorage::eLuaMessageTypeHookTailReturn: prefix="[LUA][TAIL_RETURN]";break;
    }
    char message[768];const int count=_vsnprintf(message,sizeof(message),caFormat,marker);
    message[sizeof(message)-1]=0;
    const bool truncated=count<0||count>=int(sizeof(message));
    Msg("%s%s %s",prefix,truncated?" [truncated]":"",message);
    return int(strlen(message));
}
#endif
