/**
 * @file gtw_events.c
 * @brief Schaltet Events der ersten Kamera ein und zeigt sie an, auf Wunsch während einer Aufnahme. Aufruf zum Beispiel:
 * gtw_events \<producer.cti\> --grab ExposureEnd FrameEnd */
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

/* Zeigt die Features, die zu diesem Event gehören: Event<Name>... */
static void show_features(gtw_camera* camera, const char* event) {
    char prefix[270], text[128];
    size_t count = 0, i;
    sprintf(prefix, "Event%s", event);
    gtw_feature_count(camera, &count);
    for (i = 0; i < count; ++i) {
        gtw_feature f;
        size_t size = sizeof text;
        f.struct_size = sizeof f;
        if (gtw_feature_by_index(camera, i, &f) != GTW_OK || f.access < GTW_FEATURE_READ_ONLY || strncmp(f.name, prefix, strlen(prefix)) != 0) continue;
        if (gtw_get_string(camera, f.name, text, &size) == GTW_OK) printf("  %s = %s", f.name, text);
    }
}

/**
 * @brief Events einschalten und die nächsten zehn anzeigen.
 * @param argc Zahl der Argumente
 * @param argv Argumente, siehe Aufruf ohne Argumente
 * @return 0 bei Erfolg, 1 bei Fehlern, 2 bei falschem Aufruf
 */
int main(int argc, char** argv) {
    gtw_camera* camera = NULL;
    gtw_event event;
    gtw_status s;
    int grab = argc > 2 && strcmp(argv[2], "--grab") == 0, first = grab ? 3 : 2, i, n, result = 0;

    if (argc <= first) {
        puts("Aufruf: gtw_events <producer.cti> [--grab] <Event> [<Event> ...]\nNamen: Einträge von EventSelector, siehe gtw_feature ... get EventSelector");
        return 2;
    }
    s = open_first(argv[1], &camera);
    if (s != GTW_OK) return fail("Kamera öffnen", s);
    s = gtw_start_events(camera);
    if (s != GTW_OK) result = fail("gtw_start_events", s);
    for (i = first; i < argc && !result; ++i) {
        s = gtw_set_string(camera, "EventSelector", argv[i]);
        if (s == GTW_OK) s = gtw_set_string(camera, "EventNotification", "On");
        if (s != GTW_OK) result = fail(argv[i], s);
    }
    if (!result && grab) {
        s = gtw_start(camera, 0);
        if (s != GTW_OK) result = fail("gtw_start", s);
    }
    event.struct_size = sizeof event;
    for (n = 0; n < 10 && !result; ++n) {
        gtw_frame* frame = NULL;
        if (grab && gtw_wait_frame(camera, 1000, &frame) == GTW_OK) gtw_frame_release(frame);
        s = gtw_wait_event(camera, 3000, &event);
        if (s != GTW_OK) {
            result = fail("gtw_wait_event", s);
        } else {
            printf("Event 0x%llX %s, %lu Byte", (unsigned long long)event.id, event.name, (unsigned long)event.size);
            show_features(camera, event.name);
            puts("");
        }
    }
    gtw_stop(camera);
    for (i = first; i < argc; ++i)
        if (gtw_set_string(camera, "EventSelector", argv[i]) == GTW_OK) gtw_set_string(camera, "EventNotification", "Off");
    gtw_stop_events(camera);
    gtw_camera_close(camera);
    return result;
}
