/**
 * @file gtw_file.c
 * @brief Listet Dateien der ersten Kamera auf und lädt sie herunter. Schreiben ist hier bewusst nicht vorgesehen,
 * weil falsche Daten in einer Firmware-Datei die Kamera unbrauchbar machen können. */
#include "gentl_wrapper.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fail(const char* what, gtw_status status) {
    printf("FEHLER %s (%d): %s\n", what, (int)status, gtw_last_error());
    return 1;
}

static gtw_status open_first(const char* cti, gtw_camera** camera) {
    gtw_system* system = NULL;
    gtw_camera_info info;
    gtw_status s = gtw_system_open(cti, &system);
    info.struct_size = sizeof info;
    if (s == GTW_OK) s = gtw_system_refresh(system, 1000, NULL);
    if (s == GTW_OK) s = gtw_system_camera_info(system, 0, &info);
    if (s == GTW_OK) s = gtw_camera_open(system, NULL, info.id, GTW_ACCESS_CONTROL, camera);
    gtw_system_close(system); /* die Kamera bleibt verwendbar */
    return s;
}

static int list(gtw_camera* camera) {
    gtw_feature f;
    size_t i;
    gtw_status s;
    f.struct_size = sizeof f;
    s = gtw_feature_by_name(camera, "FileSelector", &f);
    if (s != GTW_OK) return fail("FileSelector", s);
    if (f.access < GTW_FEATURE_READ_ONLY) puts("Diese Kamera bietet zurzeit keinen Dateizugriff.");
    for (i = 0; i < f.entry_count; ++i) {
        gtw_enum_entry e;
        e.struct_size = sizeof e;
        if (gtw_enum_entry_at(camera, "FileSelector", i, &e) == GTW_OK && e.is_available) puts(e.name);
    }
    return 0;
}

static int download(gtw_camera* camera, const char* name, const char* target) {
    static unsigned char buffer[65536];
    gtw_file* file = NULL;
    FILE* out;
    uint64_t offset = 0;
    size_t done = 0;
    int result = 0;
    gtw_status s = gtw_file_open(camera, name, GTW_FILE_READ, 10000, &file);
    if (s != GTW_OK) return fail("gtw_file_open", s);
    out = fopen(target, "wb");
    if (!out) {
        printf("FEHLER: %s lässt sich nicht anlegen\n", target);
        result = 1;
    }
    while (!result) {
        s = gtw_file_read(file, offset, buffer, sizeof buffer, &done);
        if (s != GTW_OK) result = fail("gtw_file_read", s);
        else if (fwrite(buffer, 1, done, out) != done) result = 1;
        offset += done;
        if (done < sizeof buffer) break;
    }
    if (out && fclose(out) != 0) result = 1;
    s = gtw_file_close(file);
    if (s != GTW_OK) result = fail("gtw_file_close", s);
    printf("%llu Byte\n", (unsigned long long)offset);
    return result;
}

/**
 * @brief Dateien auflisten oder eine Datei herunterladen.
 * @param argc Zahl der Argumente
 * @param argv Argumente, siehe Aufruf ohne Argumente
 * @return 0 bei Erfolg, 1 bei Fehlern, 2 bei falschem Aufruf
 */
int main(int argc, char** argv) {
    gtw_camera* camera = NULL;
    gtw_status s;
    int result;
    if (argc != 2 && argc != 4) {
        puts("Aufruf: gtw_file <producer.cti> [<Datei in der Kamera> <Ziel>]\nOhne weitere Angaben werden die Dateien aufgelistet.");
        return 2;
    }
    s = open_first(argv[1], &camera);
    if (s != GTW_OK) return fail("Kamera öffnen", s);
    result = argc == 2 ? list(camera) : download(camera, argv[2], argv[3]);
    gtw_camera_close(camera);
    return result;
}
