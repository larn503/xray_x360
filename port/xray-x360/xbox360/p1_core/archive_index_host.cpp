#include "lzhuf_probe_shim.h"
#include <windows.h>
#include <algorithm>
#include <vector>

typedef unsigned __int64 u64;
#define TRIVIAL_ENCRYPTOR_DECODER
#include "../../xr_3da/trivial_encryptor.h"
#define XRCORE_API
#include "../../xrCore/lzhuf.h"
#include "../../xrCore/xr_archive_index_record.h"

static unsigned read_le32(const u8* data)
{
    return static_cast<unsigned>(data[0]) |
        (static_cast<unsigned>(data[1]) << 8) |
        (static_cast<unsigned>(data[2]) << 16) |
        (static_cast<unsigned>(data[3]) << 24);
}

struct index_stats {
    unsigned entries;
    unsigned compressed_entries;
    unsigned max_real;
    unsigned max_compressed;
    unsigned index_bytes;
    unsigned shader_vs;
    unsigned shader_ps;
    unsigned shader_includes;
    unsigned shader_compressed;
    unsigned max_shader_real;
    unsigned shader_text_scanned;
    unsigned shader_with_include;
    unsigned shader_with_skin;
    unsigned shader_plain_vs;
    unsigned shader_plain_ps;
    unsigned staged_files;
    index_stats() : entries(0), compressed_entries(0), max_real(0),
        max_compressed(0), index_bytes(0), shader_vs(0), shader_ps(0),
        shader_includes(0), shader_compressed(0), max_shader_real(0),
        shader_text_scanned(0), shader_with_include(0), shader_with_skin(0),
        shader_plain_vs(0), shader_plain_ps(0), staged_files(0) {}
};

static unsigned char ascii_lower(unsigned char ch)
{
    return ch >= 'A' && ch <= 'Z' ? static_cast<unsigned char>(ch + ('a' - 'A')) : ch;
}

static bool name_ends_with(const xr_archive_index_record& record, const char* suffix)
{
    const unsigned length = static_cast<unsigned>(strlen(suffix));
    if (record.name_length < length) return false;
    for (unsigned i = 0; i < length; ++i) {
        if (ascii_lower(record.name[record.name_length - length + i]) !=
            static_cast<unsigned char>(suffix[i])) return false;
    }
    return true;
}

static bool name_is_shader(const xr_archive_index_record& record)
{
    const char prefix[] = "shaders";
    for (unsigned i = 0; i + sizeof(prefix) < record.name_length; ++i) {
        if (i && record.name[i - 1] != '\\' && record.name[i - 1] != '/') continue;
        unsigned j = 0;
        for (; j < sizeof(prefix) - 1; ++j)
            if (ascii_lower(record.name[i + j]) != static_cast<unsigned char>(prefix[j])) break;
        if (j == sizeof(prefix) - 1 &&
            (record.name[i + j] == '\\' || record.name[i + j] == '/')) return true;
    }
    return false;
}

static bool contains_text(const std::vector<u8>& bytes, const char* text)
{
    const size_t length = strlen(text);
    if (bytes.size() < length) return false;
    for (size_t i = 0; i <= bytes.size() - length; ++i)
        if (memcmp(&bytes[i], text, length) == 0) return true;
    return false;
}

static bool scan_shader_text(const char* archive,
    const xr_archive_index_record& record, bool vertex, index_stats* stats)
{
    if (record.real_size != record.stored_size || record.real_size > 1024u * 1024u)
        return true;
    FILE* file = 0;
    if (fopen_s(&file, archive, "rb") != 0 || !file) return false;
    std::vector<u8> source(record.real_size);
    const bool read_ok = _fseeki64(file, record.offset, SEEK_SET) == 0 &&
        (source.empty() || fread(&source[0], 1, source.size(), file) == source.size());
    fclose(file);
    if (!read_ok) return false;
    ++stats->shader_text_scanned;
    const bool include = contains_text(source, "#include");
    const bool skin = contains_text(source, "SKIN_");
    if (include) ++stats->shader_with_include;
    if (skin) ++stats->shader_with_skin;
    if (!include && !skin) {
        if (vertex) ++stats->shader_plain_vs;
        else ++stats->shader_plain_ps;
    }
    return true;
}

// Opt-in private fixture staging. The caller must first confine the root to
// the system temp directory. Archive names are untrusted even after index
// validation, so reject traversal and unexpected path characters here.
static bool stage_shader(const char* archive, const char* stage_root,
    const xr_archive_index_record& record)
{
    if (record.real_size != record.stored_size || record.real_size > 1024u * 1024u)
        return false;
    unsigned start = record.name_length;
    const char prefix[] = "shaders";
    for (unsigned i = 0; i + sizeof(prefix) < record.name_length; ++i) {
        if (i && record.name[i - 1] != '\\' && record.name[i - 1] != '/') continue;
        unsigned j = 0;
        for (; j < sizeof(prefix) - 1; ++j)
            if (ascii_lower(record.name[i + j]) != static_cast<unsigned char>(prefix[j])) break;
        if (j == sizeof(prefix) - 1 &&
            (record.name[i + j] == '\\' || record.name[i + j] == '/')) {
            start = i + sizeof(prefix);
            break;
        }
    }
    if (start >= record.name_length) return false;
    char relative[MAX_PATH] = { 0 };
    const unsigned length = record.name_length - start;
    if (length >= sizeof(relative)) return false;
    unsigned segment_start = 0;
    for (unsigned i = 0; i < length; ++i) {
        const unsigned char ch = record.name[start + i];
        if (ch < 32 || ch > 126 || ch == ':' || ch == '"' || ch == '<' ||
            ch == '>' || ch == '|' || ch == '?' || ch == '*') return false;
        relative[i] = (ch == '/') ? '\\' : static_cast<char>(ch);
        if (relative[i] == '\\' || i + 1 == length) {
            const unsigned segment_end = relative[i] == '\\' ? i : i + 1;
            const unsigned segment_length = segment_end - segment_start;
            if (!segment_length || (segment_length == 1 && relative[segment_start] == '.') ||
                (segment_length == 2 && relative[segment_start] == '.' &&
                 relative[segment_start + 1] == '.')) return false;
            segment_start = i + 1;
        }
    }
    if (relative[length - 1] == '\\') return false;
    char destination[MAX_PATH * 2] = { 0 };
    if (_snprintf_s(destination, sizeof(destination), _TRUNCATE,
        "%s\\%s", stage_root, relative) < 0) return false;
    for (char* cursor = destination + strlen(stage_root) + 1; *cursor; ++cursor) {
        if (*cursor == '\\') {
            *cursor = 0;
            if (!CreateDirectoryA(destination, 0) && GetLastError() != ERROR_ALREADY_EXISTS)
                return false;
            *cursor = '\\';
        }
    }
    FILE* input = 0;
    if (fopen_s(&input, archive, "rb") != 0 || !input) return false;
    std::vector<u8> bytes(record.real_size);
    const bool read_ok = _fseeki64(input, record.offset, SEEK_SET) == 0 &&
        (bytes.empty() || fread(&bytes[0], 1, bytes.size(), input) == bytes.size());
    fclose(input);
    if (!read_ok) return false;
    FILE* output = 0;
    if (fopen_s(&output, destination, "wb") != 0 || !output) return false;
    const bool write_ok = bytes.empty() ||
        fwrite(&bytes[0], 1, bytes.size(), output) == bytes.size();
    const bool close_ok = fclose(output) == 0;
    return write_ok && close_ok;
}

struct parallel_decode_job {
    const u8* payload;
    unsigned payload_size;
    const u8* expected;
    unsigned expected_size;
    bool bounded;
    bool passed;
};

static DWORD WINAPI parallel_decode(void* context)
{
    parallel_decode_job* job = static_cast<parallel_decode_job*>(context);
    job->passed = true;
    for (unsigned round = 0; round < 4; ++round) {
        u8* output = 0;
        unsigned output_size = 0;
        bool decoded = true;
        if (job->bounded)
            decoded = xr_decompress_lz_bounded(&output, &output_size,
                job->payload, job->payload_size, 16u * 1024u * 1024u);
        else
            _decompressLZ(&output, &output_size,
                const_cast<u8*>(job->payload), job->payload_size);
        if (!decoded || !output || output_size != job->expected_size ||
            memcmp(output, job->expected, job->expected_size) != 0)
            job->passed = false;
        free(output);
        if (!job->passed) break;
    }
    return 0;
}

static bool verify_parallel_decode(const u8* payload, unsigned payload_size,
    const u8* expected, unsigned expected_size)
{
    parallel_decode_job jobs[4];
    HANDLE threads[4] = { 0, 0, 0, 0 };
    unsigned started = 0;
    for (; started < 4; ++started) {
        jobs[started].payload = payload;
        jobs[started].payload_size = payload_size;
        jobs[started].expected = expected;
        jobs[started].expected_size = expected_size;
        jobs[started].bounded = (started & 1) != 0;
        jobs[started].passed = false;
        threads[started] = CreateThread(0, 0, parallel_decode,
            &jobs[started], 0, 0);
        if (!threads[started]) break;
    }
    bool passed = started == 4;
    for (unsigned i = 0; i < started; ++i) {
        if (WaitForSingleObject(threads[i], INFINITE) != WAIT_OBJECT_0)
            passed = false;
        CloseHandle(threads[i]);
        if (!jobs[i].passed) passed = false;
    }
    return passed;
}

static int scan_archive(const char* path, index_stats* stats, const char* stage_root)
{
    FILE* file = 0;
    if (fopen_s(&file, path, "rb") != 0 || !file) return 10;
    if (_fseeki64(file, 0, SEEK_END) != 0) { fclose(file); return 11; }
    const __int64 file_size = _ftelli64(file);
    if (file_size < 8) { fclose(file); return 12; }
    __int64 position = 0;
    unsigned payload_size = 0;
    for (int chunk = 0; chunk < 64 && position <= file_size - 8; ++chunk) {
        if (_fseeki64(file, position, SEEK_SET) != 0) { fclose(file); return 13; }
        u8 header[8];
        if (fread(header, 1, sizeof(header), file) != sizeof(header)) {
            fclose(file); return 14;
        }
        const unsigned id = read_le32(header);
        const unsigned size = read_le32(header + 4);
        if (static_cast<__int64>(size) > file_size - position - 8) {
            fclose(file); return 15;
        }
        if ((id & 0x7FFFFFFFu) == 1) {
            if (!(id & 0x80000000u) || size < 5 || size > 16u * 1024u * 1024u) {
                fclose(file); return 16;
            }
            payload_size = size;
            break;
        }
        position += 8 + size;
    }
    if (!payload_size) { fclose(file); return 17; }
    std::vector<u8> payload(payload_size);
    if (fread(&payload[0], 1, payload_size, file) != payload_size) {
        fclose(file); return 18;
    }
    fclose(file);

    trivial_encryptor::decode(&payload[0], payload_size, &payload[0]);
    const unsigned declared = read_le32(&payload[0]);
    // Diagnostic limit only; this is not a production Xbox memory policy.
    if (!declared || declared > 16u * 1024u * 1024u) return 19;
    u8* decoded = 0;
    unsigned decoded_size = 0;
    _decompressLZ(&decoded, &decoded_size, &payload[0], payload_size);
    if (!decoded || decoded_size != declared) {
        free(decoded); return 20;
    }
    u8* bounded = 0;
    unsigned bounded_size = 0;
    if (!xr_decompress_lz_bounded(&bounded, &bounded_size, &payload[0],
        payload_size, 16u * 1024u * 1024u) || bounded_size != decoded_size ||
        memcmp(bounded, decoded, decoded_size) != 0) {
        free(bounded); free(decoded); return 24;
    }
    free(bounded);
    if (!verify_parallel_decode(&payload[0], payload_size, decoded, decoded_size)) {
        free(decoded); return 25;
    }

    stats->index_bytes = decoded_size;
    if (file_size > 0xFFFFFFFFLL || !xr_validate_archive_index_le(decoded,
        decoded_size, static_cast<unsigned>(file_size), 520)) {
        free(decoded); return 22;
    }
    unsigned offset = 0;
    while (offset < decoded_size) {
        xr_archive_index_record record;
        if (!xr_read_archive_index_record_le(decoded + offset,
            decoded_size - offset, static_cast<unsigned>(file_size), 520,
            &record)) { free(decoded); return 22; }
        ++stats->entries;
        if (record.real_size != record.stored_size) ++stats->compressed_entries;
        if (record.real_size > stats->max_real) stats->max_real = record.real_size;
        if (record.stored_size > stats->max_compressed)
            stats->max_compressed = record.stored_size;
        if (name_is_shader(record)) {
            unsigned* category = 0;
            if (name_ends_with(record, ".vs")) category = &stats->shader_vs;
            else if (name_ends_with(record, ".ps")) category = &stats->shader_ps;
            else if (name_ends_with(record, ".h") || name_ends_with(record, ".inc"))
                category = &stats->shader_includes;
            if (category) {
                ++*category;
                if (record.real_size != record.stored_size) ++stats->shader_compressed;
                if (record.real_size > stats->max_shader_real)
                    stats->max_shader_real = record.real_size;
                if ((category == &stats->shader_vs || category == &stats->shader_ps) &&
                    !scan_shader_text(path, record, category == &stats->shader_vs, stats)) {
                    free(decoded); return 26;
                }
                if (stage_root) {
                    if (!stage_shader(path, stage_root, record)) { free(decoded); return 27; }
                    ++stats->staged_files;
                }
            }
        }
        offset += record.total_size;
    }
    free(decoded);
    return 0;
}

int main()
{
    char* root = 0;
    size_t root_size = 0;
    if (_dupenv_s(&root, &root_size, "XRAY_PRIVATE_GAME_ROOT") != 0 ||
        !root || !*root) { free(root); return 2; }
    char pattern[MAX_PATH * 2];
    if (_snprintf_s(pattern, sizeof(pattern), _TRUNCATE, "%s\\gamedata.db*", root) < 0) {
        free(root); return 3;
    }
    char* requested_stage = 0;
    size_t requested_stage_size = 0;
    if (_dupenv_s(&requested_stage, &requested_stage_size,
        "XRAY_PRIVATE_SHADER_STAGE") != 0) { free(root); return 7; }
    char stage_root[MAX_PATH * 2] = { 0 };
    if (requested_stage && *requested_stage) {
        char temp_root[MAX_PATH * 2] = { 0 };
        const DWORD temp_length = GetTempPathA(sizeof(temp_root), temp_root);
        const DWORD stage_length = GetFullPathNameA(requested_stage,
            sizeof(stage_root), stage_root, 0);
        if (!temp_length || temp_length >= sizeof(temp_root) ||
            !stage_length || stage_length >= sizeof(stage_root) ||
            _strnicmp(stage_root, temp_root, strlen(temp_root)) != 0 ||
            GetFileAttributesA(stage_root) == INVALID_FILE_ATTRIBUTES ||
            !(GetFileAttributesA(stage_root) & FILE_ATTRIBUTE_DIRECTORY) ||
            (GetFileAttributesA(stage_root) & FILE_ATTRIBUTE_REPARSE_POINT)) {
            free(requested_stage); free(root); return 8;
        }
    }
    free(requested_stage);
    WIN32_FIND_DATAA found;
    HANDLE search = FindFirstFileA(pattern, &found);
    if (search == INVALID_HANDLE_VALUE) { free(root); return 4; }
    unsigned archives = 0;
    unsigned total_entries = 0;
    unsigned total_compressed = 0;
    unsigned max_index = 0;
    unsigned max_real = 0;
    unsigned max_compressed = 0;
    unsigned shader_vs = 0;
    unsigned shader_ps = 0;
    unsigned shader_includes = 0;
    unsigned shader_compressed = 0;
    unsigned max_shader_real = 0;
    unsigned shader_text_scanned = 0;
    unsigned shader_with_include = 0;
    unsigned shader_with_skin = 0;
    unsigned shader_plain_vs = 0;
    unsigned shader_plain_ps = 0;
    int failure = 0;
    do {
        if (found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        char path[MAX_PATH * 2];
        if (_snprintf_s(path, sizeof(path), _TRUNCATE, "%s\\%s", root, found.cFileName) < 0) {
            failure = 5; break;
        }
        index_stats stats;
        const char* archive_stage = stage_root[0] &&
            _stricmp(found.cFileName, "gamedata.dba") == 0 ? stage_root : 0;
        const int result = scan_archive(path, &stats, archive_stage);
        if (result) {
            printf("ARCHIVE %s FAIL %d\n", found.cFileName + 8, result);
            failure = result;
            break;
        }
        printf("ARCHIVE %s PASS entries=%u compressed_entries=%u index_bytes=%u max_real=%u max_compressed=%u shader_vs=%u shader_ps=%u shader_includes=%u shader_compressed=%u max_shader_real=%u shader_text_scanned=%u shader_with_include=%u shader_with_skin=%u shader_plain_vs=%u shader_plain_ps=%u staged_files=%u\n",
            found.cFileName + 8, stats.entries, stats.compressed_entries,
            stats.index_bytes, stats.max_real, stats.max_compressed,
            stats.shader_vs, stats.shader_ps, stats.shader_includes,
            stats.shader_compressed, stats.max_shader_real,
            stats.shader_text_scanned, stats.shader_with_include,
            stats.shader_with_skin, stats.shader_plain_vs, stats.shader_plain_ps,
            stats.staged_files);
        ++archives;
        total_entries += stats.entries;
        total_compressed += stats.compressed_entries;
        if (stats.index_bytes > max_index) max_index = stats.index_bytes;
        if (stats.max_real > max_real) max_real = stats.max_real;
        if (stats.max_compressed > max_compressed) max_compressed = stats.max_compressed;
        shader_vs += stats.shader_vs;
        shader_ps += stats.shader_ps;
        shader_includes += stats.shader_includes;
        shader_compressed += stats.shader_compressed;
        if (stats.max_shader_real > max_shader_real) max_shader_real = stats.max_shader_real;
        shader_text_scanned += stats.shader_text_scanned;
        shader_with_include += stats.shader_with_include;
        shader_with_skin += stats.shader_with_skin;
        shader_plain_vs += stats.shader_plain_vs;
        shader_plain_ps += stats.shader_plain_ps;
    } while (FindNextFileA(search, &found));
    FindClose(search);
    free(root);
    if (failure) return failure;
    printf("TOTAL PASS archives=%u entries=%u compressed_entries=%u max_index=%u max_real=%u max_compressed=%u parallel_decodes=%u shader_vs=%u shader_ps=%u shader_includes=%u shader_compressed=%u max_shader_real=%u shader_text_scanned=%u shader_with_include=%u shader_with_skin=%u shader_plain_vs=%u shader_plain_ps=%u\n",
        archives, total_entries, total_compressed, max_index, max_real,
        max_compressed, archives * 16, shader_vs, shader_ps,
        shader_includes, shader_compressed, max_shader_real,
        shader_text_scanned, shader_with_include, shader_with_skin,
        shader_plain_vs, shader_plain_ps);
    return archives ? 0 : 6;
}
