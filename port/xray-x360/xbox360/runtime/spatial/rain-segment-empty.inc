// Inside the native Xbox rain renderer. q_box clears the output and stops
// at the first possible collider. Never retain object pointers between rays.
static xr_vector<ISpatial*> rain_box_result;

static bool rain_segment_empty(const Fvector& origin,const Fvector& dir,float range)
{
    Fvector end,centre,half;
    end.mad(origin,dir,range);
    centre.add(origin,end); centre.mul(.5f);
    half.sub(end,origin);
    half.set(_abs(half.x)*.5f,_abs(half.y)*.5f,_abs(half.z)*.5f);
    const float scale=_max(_abs(centre.x),_max(_abs(centre.y),_abs(centre.z)));
    const float pad=.02f+scale*.000001f;
    half.add(pad);
    if (!(range>=0.f && range<=50.f && _valid(centre) && _valid(half))) return false;
    g_SpatialSpace->q_box(rain_box_result,ISpatial_DB::O_ONLYFIRST,STYPE_COLLIDEABLE,centre,half);
    const bool empty=rain_box_result.empty();
    rain_box_result.clear_not_free();
    return empty;
}

static void release_rain_box()
{
    xr_vector<ISpatial*> empty;
    rain_box_result.swap(empty);
}
