#include "pch_script.h"
#ifdef _XBOX
#include "../../xrCore/xr_lifetime_storage_xbox.h"
#endif
#include "ai_space.h"
#include "object_factory.h"
#include "ai/monsters/ai_monster_squad_manager.h"
#include "string_table.h"

#include "entity_alive.h"
#include "ui/UIInventoryUtilities.h"
#include "UI/UIXmlInit.h"

#include "InfoPortion.h"
#include "PhraseDialog.h"
#include "GameTask.h"
#include "encyclopedia_article.h"

#include "character_info.h"
#include "specific_character.h"
#include "character_community.h"
#include "monster_community.h"
#include "character_rank.h"
#include "character_reputation.h"

#include "profiler.h"

#include "sound_collection_storage.h"
#include "relation_registry.h"

typedef xr_vector<std::pair<shared_str,int> >	STORY_PAIRS;
extern STORY_PAIRS								story_ids;
extern STORY_PAIRS								spawn_story_ids;

extern void show_smart_cast_stats					();
extern void clear_smart_cast_stats					();
extern void release_smart_cast_stats				();
extern void dump_list_wnd							();
extern void dump_list_lines							();
extern void dump_list_sublines						();
extern void clean_wnd_rects							();
extern void dump_list_xmls							();
extern void CreateUIGeom							();
extern void DestroyUIGeom							();

#include "../IGame_Persistent.h"
#ifdef _XBOX
#include "ui/UITextureMaster.h"
extern void xr_ui_pool_release_xbox();
namespace {
// No accessor instances: release real atlas names after UI destruction.
struct ui_atlas_lifetime_xbox: CUITextureMaster {
    static void clear(){
        const u32 before=u32(m_textures.size());m_textures.clear();
        Msg("XBOX_UI_ATLAS_LIFETIME_CLEAR before=%u after=%u",before,u32(m_textures.size()));
    }
};
// No accessor instances or alternate registries: reset the actual borrowed
// names only after the corresponding genuine index data have been destroyed.
template<class T> struct xml_config_lifetime_xbox: CXML_IdToIndex<T> {
    static void reset(){CXML_IdToIndex<T>::file_str=NULL;CXML_IdToIndex<T>::tag_name=NULL;}
};
}
#endif
void init_game_globals()
{
	CreateUIGeom									();

	if(!g_dedicated_server)
	{
		CInfoPortion::InitInternal						();
		CEncyclopediaArticle::InitInternal				();
		CPhraseDialog::InitInternal						();
		InventoryUtilities::CreateShaders				();
	};
	CCharacterInfo::InitInternal					();
	CSpecificCharacter::InitInternal				();
	CHARACTER_COMMUNITY::InitInternal				();
	CHARACTER_RANK::InitInternal					();
	CHARACTER_REPUTATION::InitInternal				();
	MONSTER_COMMUNITY::InitInternal					();
}

extern CUIXml*	g_gameTaskXml;
extern CUIXml*	g_uiSpotXml;

extern void destroy_lua_wpn_params	();

void clean_game_globals()
{
	destroy_lua_wpn_params							();
	// destroy ai space
	xr_delete										(g_ai_space);
	// destroy object factory
	xr_delete										(g_object_factory);
	// destroy monster squad global var
	xr_delete										(g_monster_squad);

	story_ids.clear									();
	spawn_story_ids.clear							();
#ifdef _XBOX
    xr_release_storage_xbox(story_ids);xr_release_storage_xbox(spawn_story_ids);
    Msg("XBOX_STORY_STORAGE_RELEASE containers=2");
#endif

	if(!g_dedicated_server)
	{
		CInfoPortion::DeleteSharedData					();
		CInfoPortion::DeleteIdToIndexData				();

		CEncyclopediaArticle::DeleteSharedData			();
		CEncyclopediaArticle::DeleteIdToIndexData		();

		CPhraseDialog::DeleteSharedData					();
		CPhraseDialog::DeleteIdToIndexData				();
#ifdef _XBOX
        xml_config_lifetime_xbox<CInfoPortion>::reset();
        xml_config_lifetime_xbox<CEncyclopediaArticle>::reset();
        xml_config_lifetime_xbox<CPhraseDialog>::reset();
#endif
		
		InventoryUtilities::DestroyShaders				();
	}
	CCharacterInfo::DeleteSharedData				();
	CCharacterInfo::DeleteIdToIndexData				();
	
	CSpecificCharacter::DeleteSharedData			();
	CSpecificCharacter::DeleteIdToIndexData			();
#ifdef _XBOX
    xml_config_lifetime_xbox<CCharacterInfo>::reset();
    xml_config_lifetime_xbox<CSpecificCharacter>::reset();
    Msg("XBOX_XML_CONFIG_LIFETIME_RESET tables=%u",g_dedicated_server?2u:5u);
#endif

	CHARACTER_COMMUNITY::DeleteIdToIndexData		();
	CHARACTER_RANK::DeleteIdToIndexData				();
	CHARACTER_REPUTATION::DeleteIdToIndexData		();
	MONSTER_COMMUNITY::DeleteIdToIndexData			();


	//static shader for blood
	CEntityAlive::UnloadBloodyWallmarks				();
	CEntityAlive::UnloadFireParticles				();
	//очищение памяти таблицы строк
	CStringTable::Destroy							();
	// Очищение таблицы цветов
	CUIXmlInit::DeleteColorDefs						();
	// Очищение таблицы идентификаторов рангов и отношений сталкеров
	InventoryUtilities::ClearCharacterInfoStrings	();

	xr_delete										(g_sound_collection_storage);
	
#ifdef DEBUG
	xr_delete										(g_profiler);
	release_smart_cast_stats						();
#endif

	RELATION_REGISTRY::clear_relation_registry		();

	dump_list_wnd									();
	dump_list_lines									();
	dump_list_sublines								();
	clean_wnd_rects									();
	xr_delete										(g_gameTaskXml);
	xr_delete										(g_uiSpotXml);
	dump_list_xmls									();
	DestroyUIGeom									();
#ifdef _XBOX
    ui_atlas_lifetime_xbox::clear();
    xr_ui_pool_release_xbox();
#endif
}