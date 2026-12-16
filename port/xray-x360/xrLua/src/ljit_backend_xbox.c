/* Xbox interpreter-only backend capability for inherited LuaJIT 1.0.3.
** The real generic ljit_core.c falls back to its real C bytecode VM.
** No machine code or executable-memory heap is allocated on this backend.
** See the inherited Lua/LuaJIT copyright notices in lua.h and luajit.h.
*/
#ifndef _XBOX
#error Xbox backend must only be compiled for Xbox
#endif
#define LUA_CORE
#include <stdlib.h>
#include <string.h>
#include "lua.h"
#include "lauxlib.h"
#include "lstate.h"
#include "lmem.h"
#include "ljit.h"

int luaJIT_initbackend(lua_State *L)
{
  jit_State *J=G(L)->jit_state;
  memset(J,0,sizeof(*J));
  G(L)->jit_gateLJ=NULL;G(L)->jit_gateJL=NULL;G(L)->jit_gateJC=NULL;
  return JIT_S_ENGINE_OFF; /* Generic init records JIT_F_INIT_FAILED. */
}
int luaJIT_backend(lua_State *L)
{
  return luaL_error(L,"Xbox: x86 JIT code generation is unsupported; use the Lua interpreter");
}
int luaJIT_link(jit_State *J,void **mcode,size_t *size)
{
  UNUSED(J);UNUSED(mcode);UNUSED(size);
  return JIT_S_ENGINE_OFF; /* Failure leaves caller's outputs untouched. */
}
void luaJIT_debugnotify(jit_State *J)
{
  /* Generic setmode rejects this capability before reaching this function. */
  if(!(J->flags&JIT_F_INIT_FAILED))abort();
}
void luaJIT_freemcodeheap(jit_State *J)
{
  if(J->mcodeheap||J->jsubmcode||J->sizejsubmcode)abort();
}
void luaJIT_freebackend(lua_State *L)
{
  jit_State *J=G(L)->jit_state;
  if(J->D||J->jsub)abort();
  luaJIT_freemcodeheap(J);
}
void luaJIT_freeproto(lua_State *L,Proto *pt)
{
  if(pt->jit_pcaddr){
    luaM_freearray(L,pt->jit_pcaddr,pt->sizecode+PCADDR_EXTRA,void *);
    pt->jit_pcaddr=NULL;
  }
  if(pt->jit_mcode||pt->jit_sizemcode)abort();
}
