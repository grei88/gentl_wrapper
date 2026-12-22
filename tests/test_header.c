/**
 * @file test_header.c
 * @brief Übersetzt den öffentlichen Header als C99 und hält die Binärschnittstelle von 1.x fest.
 * Schlägt hier etwas fehl, passen bestehende Programme nicht mehr: Zahlen nicht anpassen, sondern die Änderung zurücknehmen. */
#include "gentl_wrapper.h"

#include <stddef.h>

/** @cond */
#define FIXED(name, condition) typedef char fixed_##name[(condition) ? 1 : -1]

/* Felder dürfen am Ende dazukommen, vorhandene dürfen nicht wandern. */
FIXED(camera_info_a, offsetof(gtw_camera_info, id) == 8 && offsetof(gtw_camera_info, interface_id) == 520 && offsetof(gtw_camera_info, vendor) == 1032);
FIXED(camera_info_b, offsetof(gtw_camera_info, display_name) == 1672 && offsetof(gtw_camera_info, tl_type) == 1928);
FIXED(camera_info_c, offsetof(gtw_camera_info, access_status) == 1960 && sizeof(gtw_camera_info) >= 1968);
FIXED(feature_a, offsetof(gtw_feature, name) == 8 && offsetof(gtw_feature, category) == 520 && offsetof(gtw_feature, unit) == 776);
FIXED(feature_b, offsetof(gtw_feature, description) == 840 && offsetof(gtw_feature, type) == 1864 && offsetof(gtw_feature, has_range) == 1884);
FIXED(feature_c, offsetof(gtw_feature, int_min) == 1888 && offsetof(gtw_feature, float_min) == 1912 && offsetof(gtw_feature, entry_count) == 1928);
FIXED(entry, offsetof(gtw_enum_entry, display_name) == 264 && offsetof(gtw_enum_entry, value) == 520 && offsetof(gtw_enum_entry, is_available) == 528);
FIXED(frame_a, offsetof(gtw_frame_info, data) == 8 && offsetof(gtw_frame_info, size) == 16 && offsetof(gtw_frame_info, width) == 24);
FIXED(frame_b, offsetof(gtw_frame_info, pixel_format) == 40 && offsetof(gtw_frame_info, stride) == 48 && offsetof(gtw_frame_info, frame_id) == 56);
FIXED(frame_c, offsetof(gtw_frame_info, lost_frames) == 72 && offsetof(gtw_frame_info, has_frame_id) == 80 && offsetof(gtw_frame_info, is_incomplete) == 84);

FIXED(chunk, offsetof(gtw_chunk, id) == 8 && offsetof(gtw_chunk, data) == 16 && offsetof(gtw_chunk, size) == 24);
FIXED(event, offsetof(gtw_event, id) == 8 && offsetof(gtw_event, name) == 16 && offsetof(gtw_event, size) == 272 && offsetof(gtw_event, data) == 280 && sizeof(gtw_event) >= 1304);
FIXED(system_info, offsetof(gtw_system_info, id) == 8 && offsetof(gtw_system_info, tl_type) == 648 && offsetof(gtw_system_info, path) == 1192);
FIXED(category, offsetof(gtw_category, name) == 8 && offsetof(gtw_category, parent) == 520 && offsetof(gtw_category, description) == 776 && offsetof(gtw_category, visibility) == 1800);
FIXED(file_mode, GTW_FILE_READ == 0 && GTW_FILE_WRITE == 1 && GTW_FILE_READ_WRITE == 2);

FIXED(status_a, GTW_OK == 0 && GTW_ERR_INVALID_ARGUMENT == -1 && GTW_ERR_NOT_FOUND == -2 && GTW_ERR_LOAD == -3 && GTW_ERR_BUSY == -4);
FIXED(status_b, GTW_ERR_ACCESS_DENIED == -5 && GTW_ERR_TIMEOUT == -6 && GTW_ERR_ABORTED == -7 && GTW_ERR_IO == -8 && GTW_ERR_INVALID_VALUE == -9);
FIXED(status_c, GTW_ERR_BUFFER_TOO_SMALL == -10 && GTW_ERR_UNSUPPORTED == -11 && GTW_ERR_INVALID_DATA == -12 && GTW_ERR_OUT_OF_MEMORY == -13);
FIXED(status_d, GTW_ERR_PRODUCER == -14 && GTW_ERR_INTERNAL == -15 && GTW_ERR_WRONG_TYPE == -16 && GTW_ERR_NOT_AVAILABLE == -17 && GTW_ERR_NOT_RUNNING == -18 && GTW_ERR_FILE == -19);
FIXED(access, GTW_ACCESS_READ_ONLY == 0 && GTW_ACCESS_CONTROL == 1 && GTW_ACCESS_EXCLUSIVE == 2);
FIXED(state, GTW_STATUS_UNKNOWN == 0 && GTW_STATUS_READ_WRITE == 1 && GTW_STATUS_BUSY == 4 && GTW_STATUS_OPEN_READ_ONLY == 6);
FIXED(types, GTW_TYPE_UNKNOWN == 0 && GTW_TYPE_INT == 1 && GTW_TYPE_ENUM == 4 && GTW_TYPE_REGISTER == 7);
FIXED(feature_access, GTW_FEATURE_NOT_IMPLEMENTED == 0 && GTW_FEATURE_NOT_AVAILABLE == 1 && GTW_FEATURE_READ_WRITE == 4);
FIXED(modules, GTW_MODULE_CAMERA == 0 && GTW_MODULE_SYSTEM == 1 && GTW_MODULE_INTERFACE == 2 && GTW_MODULE_DEVICE == 3 && GTW_MODULE_STREAM == 4);
FIXED(display, GTW_VISIBILITY_INVISIBLE == 3 && GTW_REPRESENTATION_HEX == 4 && GTW_REPRESENTATION_MAC == 6);

/** @endcond */

/**
 * @brief Prüft, dass gtw_version() zu den Makros im Header passt.
 * @return 0 bei Erfolg, 1 bei Fehlern
 */
int main(void) { return gtw_version() == (GTW_VERSION_MAJOR << 16 | GTW_VERSION_MINOR << 8 | GTW_VERSION_PATCH) ? 0 : 1; }
