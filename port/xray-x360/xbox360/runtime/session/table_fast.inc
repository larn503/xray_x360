extern unsigned xr_lua_table_fast;

static int xr_table_lookup(lua_State *L, Table *table, const TValue *key, StkId value) {
  const TValue *result;
  if (!ttisstring(key)) return 0;
  result = luaH_getstr(table, rawtsvalue(key));
  if (ttisnil(result) && fasttm(L, table->metatable, TM_INDEX) != NULL)
    return 0;
  setobj2s(L, value, result);
  return 1;
}
