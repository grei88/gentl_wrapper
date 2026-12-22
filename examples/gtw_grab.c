/**
 * @file gtw_grab.c
 * @brief Nimmt Bilder auf und meldet Verluste. Verwendet die erste Kamera oder die mit --camera \<ID\>.
 * --cycles wiederholt Start, Aufnahme und Stop. --save speichert das letzte Bild, 8 Bit Graustufen als PGM, sonst roh. */
#include "gentl_wrapper.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/** @brief PixelFormat Mono8 nach PFNC */
#define MONO8 0x01080001u

static int fail(const char* what, gtw_status status) {
    printf("FEHLER %s (%d): %s\n", what, (int)status, gtw_last_error());
    return 1;
}

static int save(const gtw_frame_info* info, const char* name) {
    FILE* f = fopen(name, "wb");
    const unsigned char* line = (const unsigned char*)info->data;
    uint32_t y;
    int ok = f != NULL;
    if (ok && info->pixel_format == MONO8 && info->stride * info->height <= info->size) {
        fprintf(f, "P5\n%u %u\n255\n", (unsigned)info->width, (unsigned)info->height);
        for (y = 0; y < info->height && ok; ++y, line += info->stride) ok = fwrite(line, 1, info->width, f) == info->width;
    } else if (ok) {
        ok = fwrite(info->data, 1, info->size, f) == info->size;
    }
    if (f && fclose(f) != 0) ok = 0;
    printf(ok ? "gespeichert: %s\n" : "FEHLER beim Schreiben von %s\n", name);
    return ok ? 0 : 1;
}

static int grab(gtw_camera* camera, long frames, uint32_t buffers, const char* file, int verbose) {
    long n, incomplete = 0;
    unsigned long long lost = 0;
    int result = 0;
    gtw_status s = gtw_start(camera, buffers);
    if (s != GTW_OK) return fail("gtw_start", s);
    for (n = 0; n < frames; ++n) {
        gtw_frame* frame = NULL;
        gtw_frame_info info;
        s = gtw_wait_frame(camera, 5000, &frame);
        if (s != GTW_OK) {
            result = fail("gtw_wait_frame", s);
            break;
        }
        info.struct_size = sizeof info;
        gtw_frame_get_info(frame, &info);
        if (n == 0 && verbose)
            printf("Bild: %u x %u, Pixelformat 0x%08X, %lu Byte\n", (unsigned)info.width, (unsigned)info.height, (unsigned)info.pixel_format, (unsigned long)info.size);
        if (info.lost_frames) printf("Bild %llu: davor fehlen %llu\n", (unsigned long long)info.frame_id, (unsigned long long)info.lost_frames);
        if (info.is_incomplete) printf("Bild %llu: unvollständig\n", (unsigned long long)info.frame_id);
        lost += info.lost_frames;
        incomplete += info.is_incomplete;
        if (file && n == frames - 1) result |= save(&info, file);
        gtw_frame_release(frame);
    }
    s = gtw_stop(camera);
    if (s != GTW_OK) result = fail("gtw_stop", s);
    if (verbose) printf("%ld Bilder, %llu verloren, %ld unvollständig\n", n, lost, incomplete);
    return result;
}

/**
 * @brief Nimmt Bilder auf, auch in mehreren Durchgängen.
 * @param argc Zahl der Argumente
 * @param argv Argumente, siehe Aufruf ohne Argumente
 * @return 0 bei Erfolg, 1 bei Fehlern, 2 bei falschem Aufruf
 */
int main(int argc, char** argv) {
    const char *cti = NULL, *id = NULL, *file = NULL;
    long frames = 10, cycles = 1, c;
    uint32_t buffers = 0;
    int i, usage = 0, result = 0;
    gtw_system* system = NULL;
    gtw_camera* camera = NULL;
    gtw_camera_info info;
    gtw_status s;

    for (i = 1; i < argc; ++i) {
        if (argv[i][0] != '-' && !cti) cti = argv[i];
        else if (i + 1 >= argc) usage = 1;
        else if (strcmp(argv[i], "--camera") == 0) id = argv[++i];
        else if (strcmp(argv[i], "--frames") == 0) frames = atol(argv[++i]);
        else if (strcmp(argv[i], "--buffers") == 0) buffers = (uint32_t)atol(argv[++i]);
        else if (strcmp(argv[i], "--cycles") == 0) cycles = atol(argv[++i]);
        else if (strcmp(argv[i], "--save") == 0) file = argv[++i];
        else usage = 1;
    }
    if (!cti || usage || frames < 1 || cycles < 1) {
        puts("Aufruf: gtw_grab <producer.cti> [--camera <ID>] [--frames <n>] [--buffers <n>] [--cycles <n>] [--save <Datei>]");
        return 2;
    }

    s = gtw_system_open(cti, &system);
    if (s != GTW_OK) return fail("gtw_system_open", s);
    s = gtw_system_refresh(system, 1000, NULL);
    info.struct_size = sizeof info;
    if (s == GTW_OK && !id) {
        s = gtw_system_camera_info(system, 0, &info);
        id = info.id;
    }
    if (s == GTW_OK) s = gtw_camera_open(system, NULL, id, GTW_ACCESS_CONTROL, &camera);
    if (s != GTW_OK) result = fail("Kamera öffnen", s);
    for (c = 0; c < cycles && result == 0; ++c) result = grab(camera, frames, buffers, c == cycles - 1 ? file : NULL, cycles == 1);
    if (cycles > 1) printf("%ld von %ld Durchgängen\n", c, cycles);
    gtw_camera_close(camera);
    gtw_system_close(system);
    return result;
}
