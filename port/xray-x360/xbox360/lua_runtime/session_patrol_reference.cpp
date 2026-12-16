#include "../../xr_3da/xrGame/stdafx.h"
#include "../../xr_3da/xrGame/game_graph.h"
#include "../../xr_3da/xrGame/level_graph.h"
#include "../../xr_3da/xrGame/patrol_path.h"
#include "../../xr_3da/xrGame/patrol_path_storage.h"
#ifdef DEBUG
#error This genuine Windows reference requires Release; Debug needs real graphics
#endif

static bool word(FILE* file, u32 value) { return fwrite(&value,4,1,file)==1; }
static bool text(FILE* file, const char* value) {
    const u32 size=xr_strlen(value);
    return word(file,size)&&fwrite(value,1,size,file)==size;
}

int main() {
    FILE* result=fopen("session_patrol_reference.txt","wb");if(!result)return 20;
    bool good=true;
    for(u32 cycle=0;cycle<2;++cycle) {
        Core._initialize("session_patrol_reference",NULL,TRUE,"navigation_fs.ltx");
        CGameGraph* game=xr_new<CGameGraph>();
        CLevelGraph* level=xr_new<CLevelGraph>();
        CGameLevelCrossTable* cross=xr_new<CGameLevelCrossTable>();
        CPatrolPathStorage* storage=xr_new<CPatrolPathStorage>();
        IReader* input=FS.r_open("$level$","level.game");
        bool valid=input!=NULL;
        if(input){storage->load_raw(level,cross,game,*input);FS.r_close(input);}
        char filename[80];sprintf_s(filename,"patrol_reference_%u.bin",cycle);
        FILE* output=fopen(filename,"wb");
        bool written=output!=NULL;
        const CPatrolPathStorage::PATROL_REGISTRY& paths=storage->patrol_paths();
        u32 points=0,edges=0,invalid=0;
        if(output)written=word(output,0x31525450)&&word(output,(u32)paths.size());
        for(CPatrolPathStorage::const_iterator it=paths.begin();it!=paths.end();++it) {
            const CPatrolPath& path=*it->second;
            if(output)written=text(output,*it->first)&&word(output,path.vertex_count())&&word(output,path.edge_count())&&written;
            const CPatrolPath::VERTICES& vertices=path.vertices();
            for(CPatrolPath::const_vertex_iterator vertex=vertices.begin();vertex!=vertices.end();++vertex) {
                const CPatrolPoint& point=vertex->second->data();++points;
                const Fvector& position=point.position();
                const u32 local=point.level_vertex_id(level,cross,game);
                const bool local_valid=level->valid_vertex_id(local)&&level->valid_vertex_position(position);
                // The original constructor does not initialize the game ID on
                // invalid positions: never inspect that uninitialized member.
                const u32 global=local_valid?point.game_vertex_id(level,cross,game):u32(-1);
                const bool linked=local_valid&&global<game->header().vertex_count()&&
                    cross->vertex(local).game_vertex_id()==global&&
                    game->vertex(global)->level_id()==game->header().level("l12u_control_monolith").id()&&
                    level->inside(local,position);
                if(!linked) {
                    ++invalid;
                    fprintf(result,"PATROL_UNBOUND cycle=%u vertex=%u position_in_bounds=%u local=%u\n",cycle,vertex->first,level->valid_vertex_position(position)?1:0,local);
                }
                valid=valid&&(linked||local==u32(-1));
                if(output)written=word(output,vertex->first)&&text(output,*point.name())&&word(output,point.flags())&&
                    fwrite(&position.x,4,3,output)==3&&word(output,local)&&word(output,global)&&written;
                const CPatrolPath::EDGES& outgoing=vertex->second->edges();
                if(output)written=word(output,(u32)outgoing.size())&&written;
                for(CPatrolPath::const_iterator edge=outgoing.begin();edge!=outgoing.end();++edge) {
                    ++edges;const float weight=edge->weight();
                    if(output)written=word(output,edge->vertex_id())&&fwrite(&weight,4,1,output)==1&&written;
                }
            }
        }
        if(output){if(fclose(output)!=0)written=false;}
        valid=valid&&written&&paths.size()==31&&points==34&&edges==3&&invalid==1;
        fprintf(result,"PATROL cycle=%u paths=%u points=%u edges=%u invalid=%u valid=%u\n",cycle,(u32)paths.size(),points,edges,invalid,valid?1:0);
        xr_delete(storage);xr_delete(cross);xr_delete(level);xr_delete(game);Core._destroy();
        const bool clear=!xr_FS&&!xr_EFS&&!LogFile&&!g_pStringContainer&&!g_pSharedMemoryContainer;
        fprintf(result,"CLEANUP cycle=%u clear=%u\n",cycle,clear?1:0);fflush(result);
        good=good&&valid&&clear;
    }
    fprintf(result,"PATROL_REFERENCE %s cycles=2\n",good?"PASS":"FAIL");
    fclose(result);return good?0:7;
}
