#ifndef XR_CORDON_GEOMETRY_WORKING_SET_TRACE_H
#define XR_CORDON_GEOMETRY_WORKING_SET_TRACE_H

// Trace words are stored in native Xbox big-endian order.
struct ChunkTrace {
    enum { capacity = 32768, outsideWindow = 0xffffffffu, endMarker = 0xfffffffeu };
    struct Row { u32 frame, offset, length, requiredEnd, actualOffset, readAndSeek; };
    Row* rows;
    u32 used, chunk, ordinal, overflow;

    bool active() const { return rows != NULL; }

    void append(const Row& row)
    {
        if (used < capacity - 1)
            rows[used++] = row;
        else
            ++overflow;
    }

    void start(u32 kind, u32 size, u32 initial, bool sparse, bool combined, bool extended)
    {
        if (!geometry_record_reads())
            return;
        static u32 visits[2];
        chunk = kind;
        ordinal = visits[kind-9]++;
        rows = static_cast<Row*>(VirtualAlloc(NULL,sizeof(Row)*capacity,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE));
        if (!rows)
            return;
        const Row header = {0x43475432u,kind,size,initial,ordinal,(sparse ? 1u : 0u) | (combined ? 2u : 0u) | (extended ? 4u : 0u)};
        append(header);
    }

    void add(u32 frame, u32 offset, u32 length, u32 requiredEnd, u32 actualOffset, u32 physicalLength, bool seek)
    {
        const Row row = {frame,offset,length,requiredEnd,actualOffset,physicalLength | (seek ? 0x80000000u : 0u)};
        append(row);
    }

    void close(u32 fills,u32 seeks,u32 bytes)
    {
        if (!active())
            return;
        const Row end = {endMarker,fills,seeks,bytes,used-1,overflow};
        rows[used++] = end;
        char name[96];
        sprintf_s(name,"game:\\logs\\cordon_geometry_%u_%u.bin",ordinal,chunk);
        HANDLE file = CreateFileA(name,GENERIC_WRITE,0,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
        if (file != INVALID_HANDLE_VALUE) {
            DWORD written = 0;
            WriteFile(file,rows,used*sizeof(Row),&written,NULL);
            CloseHandle(file);
        }
        VirtualFree(rows,0,MEM_RELEASE);
        rows = NULL;
    }
};

#endif
