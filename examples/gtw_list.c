/**
 * @file gtw_list.c
 * @brief Listet alle Kameras eines Producers auf. Mit --open wird jede nur lesend geöffnet und ihre XML geladen,
 * mit --xml \<Datei\> wird die XML der letzten Kamera zusätzlich gespeichert. */
#include "gentl_wrapper.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fail(const char* what, gtw_status status) {
    printf("FEHLER %s (%d): %s\n", what, (int)status, gtw_last_error());
    return 1;
}

static int show_xml(gtw_system* system, const gtw_camera_info* info, const char* file) {
    gtw_camera* camera = NULL;
    size_t size = 0;
    char* xml = NULL;
    int result = 0;
    gtw_status s = gtw_camera_open(system, info->interface_id, info->id, GTW_ACCESS_READ_ONLY, &camera);
    if (s != GTW_OK) return fail("gtw_camera_open", s);

    s = gtw_camera_xml(camera, NULL, &size);
    if (s == GTW_OK) {
        xml = (char*)malloc(size);
        s = xml ? gtw_camera_xml(camera, xml, &size) : GTW_ERR_OUT_OF_MEMORY;
    }
    if (s != GTW_OK) {
        result = fail("gtw_camera_xml", s);
    } else {
        printf("  XML:          %lu Byte\n", (unsigned long)(size - 1));
        if (file) {
            FILE* f = fopen(file, "wb");
            if (!f || fwrite(xml, 1, size - 1, f) != size - 1) {
                printf("FEHLER beim Schreiben von %s\n", file);
                result = 1;
            }
            if (f && fclose(f) != 0) result = 1;
        }
    }
    free(xml);
    gtw_camera_close(camera);
    return result;
}

/**
 * @brief Listet die Kameras eines Producers auf.
 * @param argc Zahl der Argumente
 * @param argv Argumente, siehe Aufruf ohne Argumente
 * @return 0 bei Erfolg, 1 bei Fehlern, 2 bei falschem Aufruf
 */
int main(int argc, char** argv) {
    static const char* const status_names[] = {"unbekannt", "frei", "nur lesen", "kein Zugriff", "belegt", "hier offen", "hier offen, nur lesen"};
    const char* cti = NULL;
    const char* file = NULL;
    int open = 0, usage = 0, result = 0, i;
    size_t count = 0, index;
    gtw_system* system = NULL;
    gtw_status s;

    for (i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--open") == 0) {
            open = 1;
        } else if (strcmp(argv[i], "--xml") == 0 && i + 1 < argc) {
            open = 1;
            file = argv[++i];
        } else if (argv[i][0] != '-' && !cti) {
            cti = argv[i];
        } else {
            usage = 1;
        }
    }
    if (!cti || usage) {
        puts("Aufruf: gtw_list <producer.cti> [--open] [--xml <Datei>]");
        return 2;
    }

    s = gtw_system_open(cti, &system);
    if (s != GTW_OK) return fail("gtw_system_open", s);
    s = gtw_system_refresh(system, 1000, &count);
    if (s != GTW_OK) result = fail("gtw_system_refresh", s);
    else printf("%lu Kamera(s)\n", (unsigned long)count);

    for (index = 0; index < count; ++index) {
        gtw_camera_info info;
        info.struct_size = sizeof info;
        s = gtw_system_camera_info(system, index, &info);
        if (s != GTW_OK) {
            result = fail("gtw_system_camera_info", s);
            continue;
        }
        printf("%s\n", info.id);
        printf("  Interface:    %s\n", info.interface_id);
        printf("  Hersteller:   %s\n", info.vendor);
        printf("  Modell:       %s\n", info.model);
        printf("  Seriennummer: %s\n", info.serial);
        printf("  Version:      %s\n", info.version);
        printf("  Benutzername: %s\n", info.user_name);
        printf("  Typ:          %s\n", info.tl_type);
        printf("  Zustand:      %s\n", info.access_status >= 0 && info.access_status <= 6 ? status_names[info.access_status] : "unbekannt");
        if (open && show_xml(system, &info, file) != 0) result = 1;
    }
    gtw_system_close(system);
    return result;
}
