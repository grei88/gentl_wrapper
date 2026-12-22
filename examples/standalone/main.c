/**
 * @file main.c
 * @brief Kleinstes vollständiges Programm: nimmt ein Bild mit der ersten Kamera auf. */
#include <gentl_wrapper.h>

#include <stdio.h>

/**
 * @brief Nimmt ein Bild mit der ersten Kamera auf.
 * @param argc Zahl der Argumente
 * @param argv Argumente, siehe Aufruf ohne Argumente
 * @return 0 bei Erfolg, 1 bei Fehlern, 2 bei falschem Aufruf
 */
int main(int argc, char** argv) {
    gtw_system* system = NULL;
    gtw_camera* camera = NULL;
    gtw_frame* frame = NULL;
    gtw_camera_info camera_info;
    gtw_frame_info frame_info;
    gtw_status s;

    camera_info.struct_size = sizeof camera_info;
    frame_info.struct_size = sizeof frame_info;
    if (argc != 2) {
        puts("Aufruf: first_image <producer.cti>");
        return 2;
    }
    /* Die Kette endet beim ersten Fehler, sein Text bleibt in gtw_last_error erhalten. */
    s = gtw_system_open(argv[1], &system);
    if (s == GTW_OK) s = gtw_system_refresh(system, 1000, NULL);
    if (s == GTW_OK) s = gtw_system_camera_info(system, 0, &camera_info);
    if (s == GTW_OK) s = gtw_camera_open(system, NULL, camera_info.id, GTW_ACCESS_CONTROL, &camera);
    if (s == GTW_OK) s = gtw_start(camera, 0);
    if (s == GTW_OK) s = gtw_wait_frame(camera, 5000, &frame);
    if (s == GTW_OK) s = gtw_frame_get_info(frame, &frame_info);
    if (s == GTW_OK) printf("%s: %u x %u, %lu Byte\n", camera_info.model, (unsigned)frame_info.width, (unsigned)frame_info.height, (unsigned long)frame_info.size);
    else printf("FEHLER %d: %s\n", (int)s, gtw_last_error());

    gtw_frame_release(frame);
    gtw_camera_close(camera); /* stoppt auch die Aufnahme */
    gtw_system_close(system);
    return s == GTW_OK ? 0 : 1;
}
