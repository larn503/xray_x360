#pragma once

// Private fixture only. Read the owner's material library from a temporary
// local path; never include its contents or names in the result text.
namespace {
    struct private_material_bytes {
        u8* data;
        u32 size;
        private_material_bytes() : data(NULL), size(0) {}
        ~private_material_bytes() { xr_free(data); }
    };

    struct private_material_record {
        u32 id;
        u32 flags;
        bool is_default;
    };

    struct private_chunk {
        const u8* first;
        const u8* last;
        private_chunk() : first(NULL), last(NULL) {}
    };

    bool private_find_chunk(const u8* first, const u8* last, u32 wanted,
        private_chunk& found)
    {
        while (first != last) {
            if (last - first < 8) return false;
            const u32 id = read_le32(first);
            const u32 size = read_le32(first + 4);
            first += 8;
            if ((id & 0x80000000u) || u64(size) > u64(last - first))
                return false;
            if (id == wanted) {
                if (found.first) return false;
                found.first = first;
                found.last = first + size;
            }
            first += size;
        }
        return true;
    }

    const char* private_read_material_file(const char* path,
        private_material_bytes& result)
    {
        HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL,
            OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
        if (file == INVALID_HANDLE_VALUE) return "material_open";
        DWORD high = 0;
        const DWORD size = GetFileSize(file, &high);
        if (high || size == INVALID_FILE_SIZE || size < 8 || size > 512u * 1024u) {
            CloseHandle(file);
            return "material_size";
        }
        result.data = xr_alloc<u8>(size);
        if (!result.data) { CloseHandle(file); return "material_memory"; }
        result.size = size;
        DWORD total = 0;
        while (total != size) {
            DWORD got = 0;
            if (!ReadFile(file, result.data + total, size - total, &got, NULL) || !got) {
                CloseHandle(file);
                return "material_read";
            }
            total += got;
        }
        CloseHandle(file);
        return NULL;
    }

    const char* private_parse_materials(const private_material_bytes& bytes,
        private_material_record* records, u32& count)
    {
        private_chunk version, list;
        const u8* end = bytes.data + bytes.size;
        if (!private_find_chunk(bytes.data, end, 0x1000u, version) ||
            !private_find_chunk(bytes.data, end, 0x1002u, list) ||
            !version.first || !list.first || version.last - version.first < 2)
            return "material_layout";
        IReader version_reader(const_cast<u8*>(version.first),
            int(version.last - version.first));
        if (gamemtl_read_u16(version_reader) != 1u)
            return "material_layout";
        count = 0;
        u32 defaults = 0;
        const u8* record = list.first;
        while (record != list.last) {
            if (list.last - record < 8 || count == 127) return "material_count";
            if (read_le32(record) & 0x80000000u) return "material_record";
            const u32 record_size = read_le32(record + 4);
            record += 8;
            if (u64(record_size) > u64(list.last - record)) return "material_record";
            const u8* record_end = record + record_size;
            private_chunk main, flags;
            if (!private_find_chunk(record, record_end, 0x1000u, main) ||
                !private_find_chunk(record, record_end, 0x1001u, flags) ||
                !main.first || !flags.first || main.last - main.first < 5 ||
                flags.last - flags.first < 4)
                return "material_record";
            const u8* name = main.first + 4;
            const u8* terminator = name;
            while (terminator != main.last && *terminator) ++terminator;
            if (terminator == main.last) return "material_name";
            private_material_record& entry = records[count];
            IReader main_reader(const_cast<u8*>(main.first),
                int(main.last - main.first));
            IReader flags_reader(const_cast<u8*>(flags.first),
                int(flags.last - flags.first));
            entry.id = gamemtl_read_u32(main_reader);
            entry.flags = gamemtl_read_u32(flags_reader);
            entry.is_default = terminator - name == 7 &&
                memcmp(name, "default", 7) == 0;
            if (entry.is_default) ++defaults;
            for (u32 prior = 0; prior != count; ++prior)
                if (records[prior].id == entry.id) return "material_duplicate";
            ++count;
            record = record_end;
        }
        return defaults == 1 ? NULL : "material_default";
    }

    const char* private_audit_material_remap(const char* library_path,
        const geometry& g, u32& signature, u32& material_count)
    {
        private_material_bytes bytes;
        const char* failure = private_read_material_file(library_path, bytes);
        if (failure) return failure;
        private_material_record records[127];
        failure = private_parse_materials(bytes, records, material_count);
        if (failure) return failure;
        signature = 2166136261u;
        for (u32 i = 0; i != g.tri_count; ++i) {
            const u32 raw = g.tris[i].dummy;
            CDB::TRI tri;
#ifdef _XBOX
            tri.dummy = xr_xbox_cform::host_payload(raw);
#else
            tri.dummy = raw;
#endif
            const u32 old_id = tri.material;
            if (old_id != (raw & 0x3fffu)) return "material_bits";
            u32 index = 0;
            for (; index != material_count; ++index)
                if (records[index].id == old_id &&
                    !(records[index].flags & (1u << 8))) break;
            if (index == material_count) return "material_missing";
            tri.material = index;
            tri.suppress_shadows = !!(records[index].flags & (1u << 10));
            tri.suppress_wm = !!(records[index].flags & (1u << 11));
            const u32 remapped = u32(tri.material) |
                (u32(tri.suppress_shadows) << 14) |
                (u32(tri.suppress_wm) << 15) | (u32(tri.sector) << 16);
            signature = mix_signature(signature, i);
            signature = mix_signature(signature, raw);
            signature = mix_signature(signature, remapped);
        }
        return NULL;
    }
}
