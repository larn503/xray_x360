#ifndef XR_R1_ORIGINAL_QUERIES_XBOX_H
#define XR_R1_ORIGINAL_QUERIES_XBOX_H
namespace CDB { class MODEL; class COLLIDER; }
namespace collide { struct ray_cache; }
class xrR1StaticAssets;
class CSector;

// Genuine CDB models and queries for original static-sector selection. No
// game-level interface is fabricated for the standalone scene owner.
class xrR1OriginalQueries {
    CDB::MODEL *static_model,*portal_model;
    CDB::COLLIDER* collider;
    const char* failure;
    Fbox source_bounds;
    xrR1OriginalQueries(const xrR1OriginalQueries&);
    xrR1OriginalQueries& operator=(const xrR1OriginalQueries&);
public:
    xrR1OriginalQueries();
    ~xrR1OriginalQueries();
    bool load(xrR1StaticAssets& assets);
    CSector* detect(const Fvector& position,xrR1StaticAssets& assets,bool trace);
    unsigned mark_near_portals(const Fvector& position,xrR1StaticAssets& assets);
    bool occluded(const Fvector& start,const Fvector& direction,float range,collide::ray_cache* cache=NULL);
    const Fbox& bounds() const { return source_bounds; }
    const char* error() const { return failure; }
};
#endif
