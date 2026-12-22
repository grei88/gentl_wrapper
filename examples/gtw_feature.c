/**
 * @file gtw_feature.c
 * @brief Features einer Kamera auflisten, lesen, schreiben und ausführen. Verwendet die erste Kamera oder die mit --camera \<ID\>. */
#include "gentl_wrapper.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char* const type_names[] = {"?", "int", "float", "bool", "enum", "string", "command", "register"};
static const char* const access_names[] = {"NI", "NA", "WO", "RO", "RW"};

static int fail(const char* what, gtw_status status) {
    printf("FEHLER %s (%d): %s\n", what, (int)status, gtw_last_error());
    return 1;
}

/* Liefert den Wert als Text, mit free freigeben. NULL bei Fehlern. */
static char* get_text(gtw_camera* camera, const char* name) {
    size_t size = 0;
    char* text;
    if (gtw_get_string(camera, name, NULL, &size) != GTW_OK) return NULL;
    size += 64; /* der Wert kann sich bis zum zweiten Aufruf ändern */
    text = (char*)malloc(size);
    if (text && gtw_get_string(camera, name, text, &size) != GTW_OK) {
        free(text);
        return NULL;
    }
    return text;
}

static int list(gtw_camera* camera, gtw_module module) {
    size_t count = 0, i;
    char category[256] = "";
    int result = 0;
    gtw_status s = gtw_module_feature_count(camera, module, &count);
    if (s != GTW_OK) return fail("gtw_module_feature_count", s);
    for (i = 0; i < count; ++i) {
        gtw_feature f;
        f.struct_size = sizeof f;
        s = gtw_module_feature_by_index(camera, module, i, &f);
        if (s != GTW_OK) {
            result = fail("gtw_module_feature_by_index", s);
            continue;
        }
        if (strcmp(category, f.category) != 0) {
            strcpy(category, f.category);
            printf("[%s]\n", category);
        }
        printf("  %s\t%s\t%s", f.name, type_names[f.type], access_names[f.access]);
        if (f.access >= GTW_FEATURE_READ_ONLY && f.type >= GTW_TYPE_INT && f.type <= GTW_TYPE_STRING) {
            char* text = get_text(camera, f.name);
            if (text) printf("\t%s", text);
            else printf("\tFEHLER: %s", gtw_last_error());
            free(text);
            if (f.unit[0]) printf(" %s", f.unit);
        }
        if (f.has_range && f.type == GTW_TYPE_INT) printf("\t[%lld .. %lld, %lld]", (long long)f.int_min, (long long)f.int_max, (long long)f.int_inc);
        if (f.has_range && f.type == GTW_TYPE_FLOAT) printf("\t[%.10g .. %.10g]", f.float_min, f.float_max);
        printf("\n");
    }
    return result;
}

static int get(gtw_camera* camera, const char* name) {
    gtw_feature f;
    size_t i;
    char* text;
    gtw_status s;
    f.struct_size = sizeof f;
    s = gtw_feature_by_name(camera, name, &f);
    if (s != GTW_OK) return fail(name, s);
    text = get_text(camera, name);
    if (!text) printf("FEHLER: %s\n", gtw_last_error());
    else printf("%s = %s %s\n", name, text, f.unit);
    for (i = 0; i < f.entry_count; ++i) {
        gtw_enum_entry e;
        e.struct_size = sizeof e;
        if (gtw_enum_entry_at(camera, name, i, &e) == GTW_OK) printf("  %s (%lld)%s\n", e.name, (long long)e.value, e.is_available ? "" : ", nicht verfügbar");
    }
    i = text ? 0 : 1;
    free(text);
    return (int)i;
}

static int find_module(const char* name, gtw_module* module) {
    static const char* const names[] = {"Camera", "System", "Interface", "Device", "Stream"};
    int i;
    for (i = 0; i < 5; ++i) {
        if (strcmp(name, names[i]) == 0) {
            *module = i;
            return 1;
        }
    }
    return 0;
}

/**
 * @brief Führt den Befehl der Kommandozeile aus.
 * @param argc Zahl der Argumente
 * @param argv Argumente, siehe Aufruf ohne Argumente
 * @return 0 bei Erfolg, 1 bei Fehlern, 2 bei falschem Aufruf
 */
int main(int argc, char** argv) {
    const char* id = NULL;
    const char* command;
    int first = 2, result;
    gtw_module module = GTW_MODULE_CAMERA;
    size_t count = 0;
    gtw_system* system = NULL;
    gtw_camera* camera = NULL;
    gtw_camera_info info;
    gtw_status s;

    if (argc > 4 && strcmp(argv[2], "--camera") == 0) {
        id = argv[3];
        first = 4;
    }
    command = argc > first ? argv[first] : "";
    if (!((strcmp(command, "list") == 0 && (argc == first + 1 || (argc == first + 2 && find_module(argv[first + 1], &module)))) || (strcmp(command, "get") == 0 && argc == first + 2) ||
          (strcmp(command, "set") == 0 && argc == first + 3) || (strcmp(command, "run") == 0 && argc == first + 2))) {
        puts("Aufruf: gtw_feature <producer.cti> [--camera <ID>] list [<Modul>] | get <Name> | set <Name> <Wert> | run <Name>\n"
             "Modul: Camera (Voreinstellung), System, Interface, Device, Stream. Namen aus den anderen Modulen haben einen Vorsatz, zum Beispiel Stream:StreamID.");
        return 2;
    }

    s = gtw_system_open(argv[1], &system);
    if (s != GTW_OK) return fail("gtw_system_open", s);
    s = gtw_system_refresh(system, 1000, &count);
    info.struct_size = sizeof info;
    if (s == GTW_OK && !id) {
        s = gtw_system_camera_info(system, 0, &info);
        id = info.id;
    }
    if (s == GTW_OK)
        s = gtw_camera_open(system, NULL, id, command[0] == 's' || command[0] == 'r' ? GTW_ACCESS_CONTROL : GTW_ACCESS_READ_ONLY, &camera);
    if (s != GTW_OK) {
        result = fail("Kamera öffnen", s);
    } else if (command[0] == 'l') {
        result = list(camera, module);
    } else if (command[0] == 'g') {
        result = get(camera, argv[first + 1]);
    } else if (command[0] == 's') {
        s = gtw_set_string(camera, argv[first + 1], argv[first + 2]);
        result = s == GTW_OK ? get(camera, argv[first + 1]) : fail(argv[first + 1], s);
    } else {
        s = gtw_execute(camera, argv[first + 1], 5000);
        result = s == GTW_OK ? 0 : fail(argv[first + 1], s);
    }
    gtw_camera_close(camera);
    gtw_system_close(system);
    return result;
}
