/**
 * @file error.cpp
 * @brief Namen und Übersetzung der GenTL-Fehlercodes.
 */
#include "error.h"

#include "text.h"

namespace gtwlib {

using namespace gentl;

const char* errorName(Error code) {
    switch (code) {
    case errSuccess: return "GC_ERR_SUCCESS";
    case errError: return "GC_ERR_ERROR";
    case errNotInitialized: return "GC_ERR_NOT_INITIALIZED";
    case errNotImplemented: return "GC_ERR_NOT_IMPLEMENTED";
    case errResourceInUse: return "GC_ERR_RESOURCE_IN_USE";
    case errAccessDenied: return "GC_ERR_ACCESS_DENIED";
    case errInvalidHandle: return "GC_ERR_INVALID_HANDLE";
    case errInvalidId: return "GC_ERR_INVALID_ID";
    case errNoData: return "GC_ERR_NO_DATA";
    case errInvalidParameter: return "GC_ERR_INVALID_PARAMETER";
    case errIo: return "GC_ERR_IO";
    case errTimeout: return "GC_ERR_TIMEOUT";
    case errAbort: return "GC_ERR_ABORT";
    case errInvalidBuffer: return "GC_ERR_INVALID_BUFFER";
    case errNotAvailable: return "GC_ERR_NOT_AVAILABLE";
    case errInvalidAddress: return "GC_ERR_INVALID_ADDRESS";
    case errBufferTooSmall: return "GC_ERR_BUFFER_TOO_SMALL";
    case errInvalidIndex: return "GC_ERR_INVALID_INDEX";
    case errParsingChunkData: return "GC_ERR_PARSING_CHUNK_DATA";
    case errInvalidValue: return "GC_ERR_INVALID_VALUE";
    case errResourceExhausted: return "GC_ERR_RESOURCE_EXHAUSTED";
    case errOutOfMemory: return "GC_ERR_OUT_OF_MEMORY";
    case errBusy: return "GC_ERR_BUSY";
    default: return "vendor-specific error";
    }
}

gtw_status statusFromGenTL(Error code) {
    switch (code) {
    case errSuccess: return GTW_OK;
    case errResourceInUse:
    case errBusy: return GTW_ERR_BUSY;
    case errAccessDenied: return GTW_ERR_ACCESS_DENIED;
    case errInvalidId: return GTW_ERR_NOT_FOUND;
    case errIo: return GTW_ERR_IO;
    case errTimeout: return GTW_ERR_TIMEOUT;
    case errAbort: return GTW_ERR_ABORTED;
    case errInvalidAddress:
    case errInvalidValue: return GTW_ERR_INVALID_VALUE;
    case errNotImplemented: return GTW_ERR_UNSUPPORTED;
    case errOutOfMemory: return GTW_ERR_OUT_OF_MEMORY;
    default: return GTW_ERR_PRODUCER;
    }
}

void check(const Api& api, Error rc, const char* what) {
    if (rc == errSuccess) return;
    std::string text = std::string(what) + ": " + errorName(rc) + " (" + std::to_string(rc) + ")";
    if (api.GCGetLastError) {
        Error code = 0;
        char detail[1024] = "";
        size_t size = sizeof detail;
        // Der Producer behält alte Fehler, der Text zählt deshalb nur bei gleichem Code.
        if (api.GCGetLastError(&code, detail, &size) == errSuccess && code == rc) {
            detail[sizeof detail - 1] = 0;
            if (detail[0]) text += ": " + toUtf8(detail);
        }
    }
    throw Failure(statusFromGenTL(rc), text);
}

}
