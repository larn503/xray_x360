// The slot stores a yaw rotation and translation. The vertex shader takes
// three scaled rows with the unscaled translation in the fourth component.
static __forceinline void pack_detail_rows(Fvector4* rows,const CDetailManager::SlotItem& item) {
    const float scale=item.scale_calculated;
    const float cosine=item.yawCos*scale;
    const float sine=item.yawSin*scale;
    const float zero=0.f*scale;
    rows[0].set(cosine,zero,sine,item.position.x);
    rows[1].set(zero,scale,zero,item.position.y);
    rows[2].set(-sine,zero,cosine,item.position.z);
}
