#include "../../xr_3da/xrGame/stdafx.h"
#include "../../xr_3da/xrGame/level_graph.h"

// Original Release constructor and query implementations are linked directly.
// Debug requires the real renderer's diagnostic shader and is a separate gate.
#ifdef DEBUG
#error This Core-only reference does not supply the genuine Debug renderer
#endif

static bool word(FILE* file,u32 value){return fwrite(&value,4,1,file)==1;}
static bool number(FILE* file,float value){return fwrite(&value,4,1,file)==1;}

int main(){
    FILE* output=fopen("session_level_graph_reference.txt","wb");
    if(!output)return 20;
    bool good=true;
    fprintf(output,"LEVEL_GRAPH_REFERENCE version=1 profile=Release renderer=not_required\n");
    for(u32 cycle=0;cycle<2;++cycle){
        Core._initialize("session_level_graph_reference",NULL,TRUE,"level_graph_fs.ltx");
        CLevelGraph* graph=xr_new<CLevelGraph>();
        const u32 count=graph->header().vertex_count();
        const float offset=graph->header().cell_size()*.25f;
        FILE* data=fopen(cycle?"level_graph_reference_1.bin":"level_graph_reference_0.bin","wb");
        if(!data)return 21;
        bool valid=word(data,0x31474c58u)&&word(data,count)&&word(data,graph->row_length());
        u32 links=0,boundaries=0,center_other=0,above_other=0;
        for(u32 id=0;id<count;++id){
            const CLevelGraph::CVertex* node=graph->vertex(id);
            const Fvector p=graph->vertex_position(id);
            valid=valid&&graph->vertex(node)==id&&graph->vertex_id(node)==id;
            valid=valid&&graph->valid_vertex_position(p)&&graph->inside(id,p)&&graph->is_accessible(id);
            graph->set_mask(id);valid=valid&&!graph->is_accessible(id);
            graph->clear_mask(id);valid=valid&&graph->is_accessible(id);
            valid=valid&&number(data,p.x)&&number(data,p.y)&&number(data,p.z);
            const float dx[5]={0,offset,-offset,0,0},dz[5]={0,0,0,offset,-offset};
            for(u32 sample=0;sample<5;++sample){
                const float y=graph->vertex_plane_y(id,p.x+dx[sample],p.z+dz[sample]);
                valid=valid&&_valid(y)&&number(data,y);
            }
            const CLevelGraph::CPosition packed=graph->vertex_position(p);
            Fvector above=p;above.y+=offset;
            const u32 center=graph->vertex_id(p),higher=graph->vertex_id(above);
            valid=valid&&graph->valid_vertex_id(center)&&graph->valid_vertex_id(higher);
            if(center!=id)++center_other;if(higher!=id)++above_other;
            valid=valid&&word(data,packed.xz())&&word(data,packed.y())&&word(data,center)&&word(data,higher);
            CLevelGraph::const_iterator current,end;graph->begin(id,current,end);
            for(;current!=end;++current){const u32 target=graph->value(id,current);
                if(graph->valid_vertex_id(target))++links;else{++boundaries;valid=valid&&target==0x7fffff;}
            }
        }
        Fvector outside=graph->header().box().min;outside.x-=graph->header().cell_size();
        valid=valid&&!graph->valid_vertex_position(outside)&&!graph->is_accessible(u32(-1));
        valid=valid&&count==3982&&graph->row_length()==112&&links==13694&&boundaries==2234;
        if(fclose(data)!=0)valid=false;
        fprintf(output,"LEVEL_GRAPH cycle=%u nodes=%u rows=%u links=%u boundaries=%u center_other=%u above_other=%u valid=%u\n",cycle,count,graph->row_length(),links,boundaries,center_other,above_other,valid?1:0);
        good=good&&valid;xr_delete(graph);Core._destroy();
        const bool clear=!xr_FS&&!xr_EFS&&!LogFile&&!g_pStringContainer&&!g_pSharedMemoryContainer;
        good=good&&clear;fprintf(output,"CLEANUP cycle=%u clear=%u\n",cycle,clear?1:0);
    }
    fprintf(output,"LEVEL_GRAPH_REFERENCE %s cycles=2\n",good?"PASS":"FAIL");
    fclose(output);return good?0:7;
}
