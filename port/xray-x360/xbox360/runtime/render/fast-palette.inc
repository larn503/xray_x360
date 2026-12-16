#if !defined(_EDITOR)
    const unsigned fast_palette=xr_atp_skin_palette_mode();
    if (fast_palette) {
        bool seen[64]={false};
        const bool one_weight=dwVertType==OGF_VERTEXFORMAT_FVF_1L;
        const u8* vertex=native_vertices.data;
        // Only bone indices are needed to decide the hardware palette. The view
        // has already checked the full vertex payload, including floats and bounds.
        if (one_weight || native_vertices.maximumBone<hw_bones) {
            for (u32 i=0;i<dwVertCount;++i,vertex+=native_vertices.stride) {
                const u16 first=one_weight?u16(xr_read_le32(vertex+56)):xr_read_le16(vertex);
                if (!seen[first]) {seen[first]=true;bids.push_back(first);}
                if (!one_weight) {
                    const u16 second=xr_read_le16(vertex+2);
                    if (!seen[second]) {seen[second]=true;bids.push_back(second);}
                }
            }
            const bool single=one_weight && bids.size()==1;
            if (single || native_vertices.maximumBone<hw_bones) {
                if (fast_palette==2) {
                    xr_vector<u16> reference;
                    if (one_weight) {
                        xr_vector<vertBoned1W> converted;
                        R_ASSERT3(XrSkeletonVertices::decode1(native_vertices.data,native_vertices.count*native_vertices.stride,dwVertCount,64,converted,vertex_error),
                            "Native skin reference 1W",vertex_error);
                        for (u32 i=0;i<dwVertCount;++i) {
                            const u16 bone=u16(converted[i].matrix);
                            if (std::find(reference.begin(),reference.end(),bone)==reference.end()) reference.push_back(bone);
                        }
                    } else {
                        xr_vector<vertBoned2W> converted;
                        R_ASSERT3(XrSkeletonVertices::decode2(native_vertices.data,native_vertices.count*native_vertices.stride,dwVertCount,64,converted,vertex_error),
                            "Native skin reference 2W",vertex_error);
                        for (u32 i=0;i<dwVertCount;++i) {
                            const u16 first=converted[i].matrix0, second=converted[i].matrix1;
                            if (std::find(reference.begin(),reference.end(),first)==reference.end()) reference.push_back(first);
                            if (std::find(reference.begin(),reference.end(),second)==reference.end()) reference.push_back(second);
                        }
                    }
                    const bool equal=reference==bids && *std::max_element(reference.begin(),reference.end())==native_vertices.maximumBone;
                    xr_atp_palette_result(true,equal);
                    R_ASSERT2(equal,"Native skin palette differs");
                } else xr_atp_palette_result(false,true);
                if (single) {
                    RenderMode=RM_SINGLE;
                    RMS_boneid=bids.front();
                    Render->shader_option_skinning(0);
                } else {
                    RenderMode=one_weight?RM_SKINNING_1B:RM_SKINNING_2B;
                    RMS_bonecount=u16(native_vertices.maximumBone+1);
                    Render->shader_option_skinning(one_weight?1:2);
                }
                if (bids.size()>1)
                    BonesUsed.create(crc32(&bids.front(),bids.size()*sizeof(u16)),bids.size(),&bids.front());
                return;
            }
            bids.clear();
        }
    }
#endif
