/**
 * @file test_abi.cpp
 * @brief Vergleicht src/gentl_abi.h beim Übersetzen mit dem Original-Header der EMVA. Nur mit -DGTW_EMVA_HEADER=\<Datei\>,
 * weil der Header wegen seiner Lizenz nicht zu diesem Repo gehört.
 */
/** @cond */
#define GC_USER_DEFINED_TYPES
#include <cstddef>
#include <cstdint>
typedef uint8_t bool8_t;
#include GTW_EMVA_HEADER
/** @endcond */

#include "gentl_abi.h"

#include <type_traits>

namespace mine = gtwlib::gentl;

#define SAME(a, b) static_assert(static_cast<long long>(mine::a) == static_cast<long long>(GenTL::b), #a)
SAME(errSuccess, GC_ERR_SUCCESS);
SAME(errError, GC_ERR_ERROR);
SAME(errNotInitialized, GC_ERR_NOT_INITIALIZED);
SAME(errNotImplemented, GC_ERR_NOT_IMPLEMENTED);
SAME(errResourceInUse, GC_ERR_RESOURCE_IN_USE);
SAME(errAccessDenied, GC_ERR_ACCESS_DENIED);
SAME(errInvalidHandle, GC_ERR_INVALID_HANDLE);
SAME(errInvalidId, GC_ERR_INVALID_ID);
SAME(errNoData, GC_ERR_NO_DATA);
SAME(errInvalidParameter, GC_ERR_INVALID_PARAMETER);
SAME(errIo, GC_ERR_IO);
SAME(errTimeout, GC_ERR_TIMEOUT);
SAME(errAbort, GC_ERR_ABORT);
SAME(errInvalidBuffer, GC_ERR_INVALID_BUFFER);
SAME(errNotAvailable, GC_ERR_NOT_AVAILABLE);
SAME(errInvalidAddress, GC_ERR_INVALID_ADDRESS);
SAME(errBufferTooSmall, GC_ERR_BUFFER_TOO_SMALL);
SAME(errInvalidIndex, GC_ERR_INVALID_INDEX);
SAME(errParsingChunkData, GC_ERR_PARSING_CHUNK_DATA);
SAME(errInvalidValue, GC_ERR_INVALID_VALUE);
SAME(errResourceExhausted, GC_ERR_RESOURCE_EXHAUSTED);
SAME(errOutOfMemory, GC_ERR_OUT_OF_MEMORY);
SAME(errBusy, GC_ERR_BUSY);
SAME(typeUnknown, INFO_DATATYPE_UNKNOWN);
SAME(typeString, INFO_DATATYPE_STRING);
SAME(typeStringList, INFO_DATATYPE_STRINGLIST);
SAME(typeInt16, INFO_DATATYPE_INT16);
SAME(typeUint16, INFO_DATATYPE_UINT16);
SAME(typeInt32, INFO_DATATYPE_INT32);
SAME(typeUint32, INFO_DATATYPE_UINT32);
SAME(typeInt64, INFO_DATATYPE_INT64);
SAME(typeUint64, INFO_DATATYPE_UINT64);
SAME(typeFloat64, INFO_DATATYPE_FLOAT64);
SAME(typePtr, INFO_DATATYPE_PTR);
SAME(typeBool8, INFO_DATATYPE_BOOL8);
SAME(typeSizet, INFO_DATATYPE_SIZET);
SAME(typeBuffer, INFO_DATATYPE_BUFFER);
SAME(typePtrdiff, INFO_DATATYPE_PTRDIFF);
SAME(deviceVendor, DEVICE_INFO_VENDOR);
SAME(tlId, TL_INFO_ID);
SAME(tlVendor, TL_INFO_VENDOR);
SAME(tlModel, TL_INFO_MODEL);
SAME(tlVersion, TL_INFO_VERSION);
SAME(tlType, TL_INFO_TLTYPE);
SAME(tlName, TL_INFO_NAME);
SAME(tlPathName, TL_INFO_PATHNAME);
SAME(tlDisplayName, TL_INFO_DISPLAYNAME);
SAME(deviceModel, DEVICE_INFO_MODEL);
SAME(deviceTlType, DEVICE_INFO_TLTYPE);
SAME(deviceDisplayName, DEVICE_INFO_DISPLAYNAME);
SAME(deviceAccessStatus, DEVICE_INFO_ACCESS_STATUS);
SAME(deviceUserDefinedName, DEVICE_INFO_USER_DEFINED_NAME);
SAME(deviceSerialNumber, DEVICE_INFO_SERIAL_NUMBER);
SAME(deviceVersion, DEVICE_INFO_VERSION);
SAME(accessReadOnly, DEVICE_ACCESS_READONLY);
SAME(accessControl, DEVICE_ACCESS_CONTROL);
SAME(accessExclusive, DEVICE_ACCESS_EXCLUSIVE);
SAME(statusUnknown, DEVICE_ACCESS_STATUS_UNKNOWN);
SAME(statusReadWrite, DEVICE_ACCESS_STATUS_READWRITE);
SAME(statusReadOnly, DEVICE_ACCESS_STATUS_READONLY);
SAME(statusNoAccess, DEVICE_ACCESS_STATUS_NOACCESS);
SAME(statusBusy, DEVICE_ACCESS_STATUS_BUSY);
SAME(statusOpenReadWrite, DEVICE_ACCESS_STATUS_OPEN_READWRITE);
SAME(statusOpenReadOnly, DEVICE_ACCESS_STATUS_OPEN_READONLY);
SAME(urlUrl, URL_INFO_URL);
SAME(streamPayloadSize, STREAM_INFO_PAYLOAD_SIZE);
SAME(streamDefinesPayloadSize, STREAM_INFO_DEFINES_PAYLOADSIZE);
SAME(streamBufferAnnounceMin, STREAM_INFO_BUF_ANNOUNCE_MIN);
SAME(streamBufferAlignment, STREAM_INFO_BUF_ALIGNMENT);
SAME(bufferBase, BUFFER_INFO_BASE);
SAME(bufferSize, BUFFER_INFO_SIZE);
SAME(bufferTimestamp, BUFFER_INFO_TIMESTAMP);
SAME(bufferIsIncomplete, BUFFER_INFO_IS_INCOMPLETE);
SAME(bufferSizeFilled, BUFFER_INFO_SIZE_FILLED);
SAME(bufferWidth, BUFFER_INFO_WIDTH);
SAME(bufferHeight, BUFFER_INFO_HEIGHT);
SAME(bufferOffsetX, BUFFER_INFO_XOFFSET);
SAME(bufferOffsetY, BUFFER_INFO_YOFFSET);
SAME(bufferPaddingX, BUFFER_INFO_XPADDING);
SAME(bufferFrameId, BUFFER_INFO_FRAMEID);
SAME(bufferImageOffset, BUFFER_INFO_IMAGEOFFSET);
SAME(bufferPixelFormat, BUFFER_INFO_PIXELFORMAT);
SAME(bufferPixelFormatNamespace, BUFFER_INFO_PIXELFORMAT_NAMESPACE);
SAME(pixelFormatUnknown, PIXELFORMAT_NAMESPACE_UNKNOWN);
SAME(pixelFormatGev, PIXELFORMAT_NAMESPACE_GEV);
SAME(pixelFormatPfnc32, PIXELFORMAT_NAMESPACE_PFNC_32BIT);
SAME(startDefault, ACQ_START_FLAGS_DEFAULT);
SAME(stopDefault, ACQ_STOP_FLAGS_DEFAULT);
SAME(flushAllDiscard, ACQ_QUEUE_ALL_DISCARD);
SAME(eventNewBuffer, EVENT_NEW_BUFFER);
SAME(eventRemoteDevice, EVENT_REMOTE_DEVICE);
SAME(eventSizeMax, EVENT_SIZE_MAX);
SAME(eventDataId, EVENT_DATA_ID);
SAME(eventDataValue, EVENT_DATA_VALUE);
SAME(eventDataNumericId, EVENT_DATA_NUMID);
SAME(bufferTlType, BUFFER_INFO_TLTYPE);
SAME(bufferContainsChunks, BUFFER_INFO_CONTAINS_CHUNKDATA);
static_assert(sizeof(mine::NewBufferData) == sizeof(GenTL::EVENT_NEW_BUFFER_DATA) && offsetof(mine::NewBufferData, user) == offsetof(GenTL::EVENT_NEW_BUFFER_DATA, pUserPointer), "NewBufferData");
static_assert(mine::infinite == GENTL_INFINITE, "infinite");

/// @brief ChunkData hat hier einen anderen Namen, deshalb vor dem Vergleich austauschen.
template <class T>
struct Own {
    using type = T;  ///< Unverändert
};
/// @brief Ersetzt SINGLE_CHUNK_DATA durch das eigene ChunkData.
template <>
struct Own<GenTL::SINGLE_CHUNK_DATA*> {
    using type = mine::ChunkData*;  ///< Das eigene Struct
};
/// @brief Funktionstyp mit eigenem ChunkData statt SINGLE_CHUNK_DATA, nur für decltype. @return Nicht verwendet
template <class R, class... A>
auto own(R(GTW_GENTL_CALL*)(A...)) -> R(GTW_GENTL_CALL*)(typename Own<A>::type...);
static_assert(sizeof(mine::ChunkData) == sizeof(GenTL::SINGLE_CHUNK_DATA) && offsetof(mine::ChunkData, offset) == offsetof(GenTL::SINGLE_CHUNK_DATA, ChunkOffset) &&
                  offsetof(mine::ChunkData, length) == offsetof(GenTL::SINGLE_CHUNK_DATA, ChunkLength), "ChunkData");

#define SIGNATURE(name, params) static_assert(std::is_same<decltype(mine::Api::name), decltype(own(&GenTL::name))>::value, #name);
GTW_GENTL_FUNCTIONS(SIGNATURE, SIGNATURE)

/**
 * @brief Nichts zu tun, die Prüfung geschieht beim Übersetzen.
 * @return Immer 0
 */
int main() { return 0; }
