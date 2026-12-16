#include "../../xrCDB/stdafx.h"
#include "../../xrCDB/xrCDB.h"
#include "../../xrCDB/Frustum.h"

static Fvector point(float x,float y,float z){Fvector p;p.set(x,y,z);return p;}
static u32 ids(CDB::COLLIDER& q){u32 mask=0;for(int i=0;i<q.r_count();++i){const int id=q.r_begin()[i].id;if(id<0||id>1)return 0xffffffff;mask|=1u<<id;}return mask;}
static void frustum(CFrustum& f,float low,float high)
{
    Fplane p[6];p[0].n.set(1,0,0);p[0].d=-2;p[1].n.set(-1,0,0);p[1].d=-2;
    p[2].n.set(0,1,0);p[2].d=-2;p[3].n.set(0,-1,0);p[3].d=-2;
    p[4].n.set(0,0,1);p[4].d=-high;p[5].n.set(0,0,-1);p[5].d=low;
    f.CreateFromPlanes(p,6);
}
int main()
{
    FILE* file=fopen("session_collision_frustum_reference.txt","wb");if(!file)return 20;
    bool good=true;
    for(u32 cycle=0;cycle<2;++cycle){
        Core._initialize("collision_frustum_reference",NULL,TRUE,"collision_reference_fs.ltx");
        {
            CDB::Collector c;c.add_face_packed_D(point(-1,-1,2),point(0,1,2),point(1,-1,2),0x360);c.add_face_packed_D(point(-1,-1,4),point(0,1,4),point(1,-1,4),0x361);
            CDB::MODEL model;model.build(c.getV(),int(c.getVS()),c.getT(),int(c.getTS()));model.syncronize();
            CFrustum f;frustum(f,1.5f,2.5f);CDB::COLLIDER q;
            q.frustum_options(0);q.frustum_query(&model,f);const int broad=q.r_count();const u32 broad_mask=ids(q);
            q.frustum_options(CDB::OPT_FULL_TEST);q.frustum_query(&model,f);const int full=q.r_count();const u32 full_mask=ids(q);
            frustum(f,10,12);q.frustum_query(&model,f);const int miss=q.r_count();
            good=good&&broad==2&&broad_mask==3&&full==1&&full_mask==1&&miss==0;
            fprintf(file,"FRUSTUM_REFERENCE cycle=%u broad=%d broad_mask=%u full=%d full_mask=%u miss=%d\n",cycle,broad,broad_mask,full,full_mask,miss);
        }
        Core._destroy();const bool clear=!xr_FS&&!xr_EFS&&!LogFile&&!g_pStringContainer&&!g_pSharedMemoryContainer;
        fprintf(file,"CLEANUP cycle=%u clear=%u\n",cycle,clear?1:0);good=good&&clear;
    }
    fprintf(file,"FRUSTUM_REFERENCE %s cycles=2\n",good?"PASS":"FAIL");fclose(file);return good?0:7;
}
