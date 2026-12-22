/**
 * @file unzip.c
 * @brief Entpacken mit miniz, mit interner Bindung eingebunden.
 */
#include "unzip.h"

/* miniz mit interner Bindung einbinden: Programme, die selbst miniz enthalten, linken sonst doppelte Symbole.
   Drei Deklarationen in miniz.h lauten "extern MINIZ_EXPORT", deshalb fällt extern dort weg. Die Systemheader
   kommen vorher, damit sie davon nicht betroffen sind. */
/** @cond */
#include <assert.h>
#include <limits.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#define extern
#define MINIZ_EXPORT static
#define mz_version gtw_mz_version /* ohne ZLIB_APIS fehlt die Deklaration, deshalb bleibt sie extern */
#define MINIZ_NO_STDIO
#define MINIZ_NO_TIME
#define MINIZ_NO_ZLIB_APIS
#define MINIZ_NO_DEFLATE_APIS
#define MINIZ_NO_ARCHIVE_WRITING_APIS
#include "miniz.c"
#undef extern
/** @endcond */

static int contains(const char* data, size_t size, const char* needle) {
    const size_t n = strlen(needle);
    size_t i;
    for (i = 0; i + n <= size; ++i)
        if (data[i] == needle[0] && memcmp(data + i, needle, n) == 0) return 1;
    return 0;
}

char* gtw_unzip_find(const void* zip, size_t zip_size, const char* needle, size_t max_size, size_t* size, int* broken) {
    mz_zip_archive archive;
    mz_uint i;
    char* found = NULL;
    *broken = 0;
    memset(&archive, 0, sizeof archive);
    if (!mz_zip_reader_init_mem(&archive, zip, zip_size, 0)) {
        *broken = 1;
        return NULL;
    }
    for (i = 0; !found && i < mz_zip_reader_get_num_files(&archive); ++i) {
        mz_zip_archive_file_stat stat;
        char* data;
        if (!mz_zip_reader_file_stat(&archive, i, &stat)) {
            *broken = 1;
            break;
        }
        if (stat.m_is_directory || stat.m_uncomp_size == 0 || stat.m_uncomp_size > max_size) continue;
        data = (char*)malloc((size_t)stat.m_uncomp_size);
        if (!data) break;
        if (!mz_zip_reader_extract_to_mem(&archive, i, data, (size_t)stat.m_uncomp_size, 0)) {
            *broken = 1;
        } else if (contains(data, (size_t)stat.m_uncomp_size, needle)) {
            *size = (size_t)stat.m_uncomp_size;
            found = data;
        }
        if (!found) free(data);
    }
    mz_zip_reader_end(&archive);
    return found;
}

void gtw_unzip_free(char* data) { free(data); }
