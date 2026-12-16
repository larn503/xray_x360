#pragma once
#ifdef _XBOX
class CGameGraph;
class CLevelGraph;
class CGameLevelCrossTable;
namespace XrAiNavigation {
bool validate_streams(const CGameGraph& game,LPCSTR level_name,IReader& ai,IReader& cross,LPCSTR& error);
bool validate_files(const CGameGraph& game,LPCSTR level_name,LPCSTR& error);
bool validate_loaded(const CGameGraph& game,LPCSTR level_name,const CLevelGraph& level,const CGameLevelCrossTable& cross,LPCSTR& error);
}
#endif
