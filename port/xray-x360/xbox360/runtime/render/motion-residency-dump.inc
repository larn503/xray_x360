    u32 library_count=0, idle_libraries=0, key_uses=0;
    u64 arrays=0, idle_arrays=0;
    for (SharedMotionsMapIt it=container.begin();it!=container.end();++it) {
        const motions_value& library=*it->second;
        u64 capacity_bytes=u64(library.m_mdefs.capacity())*sizeof(CMotionDef);
        u64 attributed_keys=0;
        for (BoneMotionMap::const_iterator bone=library.m_motions.begin();bone!=library.m_motions.end();++bone) {
            capacity_bytes+=u64(bone->second.capacity())*sizeof(CMotion);
            for (MotionVec::const_iterator motion=bone->second.begin();motion!=bone->second.end();++motion) {
                const smem_value* keys[]={motion->_keysR._get(),motion->_keysT._get()};
                for (u32 lane=0;lane<_countof(keys);++lane) {
                    if (!keys[lane]) continue;
                    ++key_uses;
                    if (keys[lane]->dwReference) attributed_keys+=keys[lane]->dwLength/keys[lane]->dwReference;
                }
            }
        }
        ++library_count;
        arrays+=capacity_bytes;
        if (!library.m_dwReference) { ++idle_libraries; idle_arrays+=capacity_bytes; }
        Msg("CORDON_OMF_LIBRARY point=%s name=%s refs=%u arrays=%I64u proportional_keys=%I64u",
            xr_motion_residency_point,it->first.c_str(),library.m_dwReference,capacity_bytes,attributed_keys);
    }
    // At most 2 MiB of temporary pointers, available only in the diagnostic route.
    MEMORYSTATUS memory={sizeof(memory)};
    GlobalMemoryStatus(&memory);
    if (u64(key_uses)*sizeof(ULONG_PTR)>2u*1024*1024 || memory.dwAvailPhys<12u*1024*1024) {
        Msg("CORDON_OMF_SKIPPED point=%s uses=%u",xr_motion_residency_point,key_uses);
        return;
    }

    std::vector<ULONG_PTR> uses;
    uses.reserve(key_uses);
    for (SharedMotionsMapIt it=container.begin();it!=container.end();++it) {
        const motions_value& library=*it->second;
        // The low bit marks a key used by an OMF with no model references.
        const ULONG_PTR idle=library.m_dwReference?0:1;
        for (BoneMotionMap::const_iterator bone=library.m_motions.begin();bone!=library.m_motions.end();++bone) {
            for (MotionVec::const_iterator motion=bone->second.begin();motion!=bone->second.end();++motion) {
                const smem_value* keys[]={motion->_keysR._get(),motion->_keysT._get()};
                for (u32 lane=0;lane<_countof(keys);++lane) {
                    if (keys[lane]) uses.push_back(reinterpret_cast<ULONG_PTR>(keys[lane])|idle);
                }
            }
        }
    }
    std::sort(uses.begin(),uses.end());
    u64 key_bytes=0, idle_only_bytes=0;
    u32 unique=0, idle_only=0, outside_refs=0, bad_refs=0;
    for (size_t first=0;first<uses.size();) {
        const ULONG_PTR address=uses[first]&~ULONG_PTR(1);
        const smem_value& key=*reinterpret_cast<const smem_value*>(address);
        size_t end=first+1;
        while (end<uses.size() && (uses[end]&~ULONG_PTR(1))==address) ++end;
        const size_t refs=end-first;
        const u32 bytes=sizeof(smem_value)+key.dwLength;
        ++unique;
        key_bytes+=bytes;
        if (key.dwReference>refs) ++outside_refs;
        else if (key.dwReference<refs) ++bad_refs;
        else if (uses[first]&1) { ++idle_only; idle_only_bytes+=bytes; }
        first=end;
    }
    Msg("CORDON_OMF_RESIDENCY point=%s libraries=%u idle_libraries=%u arrays=%I64u idle_arrays=%I64u uses=%u unique=%u keys=%I64u idle_keys=%u idle_key_bytes=%I64u external=%u bad_refs=%u",
        xr_motion_residency_point,library_count,idle_libraries,arrays,idle_arrays,key_uses,unique,key_bytes,
        idle_only,idle_only_bytes,outside_refs,bad_refs);
