/**
 * @file gentl_abi.h
 * @brief Binärschnittstelle eines GenTL-Producers, selbst geschrieben nach dem GenTL-Standard 1.5 der EMVA.
 *
 * Enthält nur, was diese Bibliothek braucht. Abgleich mit dem Original-Header: tests/test_abi.cpp.
 */
#pragma once

#include <cstddef>
#include <cstdint>

#ifdef _WIN32
/// @brief Aufrufkonvention der GenTL-Funktionen. Unter 64 Bit ohne Wirkung.
#define GTW_GENTL_CALL __stdcall
#else
#define GTW_GENTL_CALL
#endif

/// @brief Typen, Konstanten und Funktionen des GenTL-Standards.
namespace gtwlib::gentl {

using Error = int32_t;     ///< GC_ERROR
using Handle = void*;      ///< Alle Handles des Standards
using Bool8 = uint8_t;     ///< bool8_t
using Cmd = int32_t;       ///< Alle *_INFO_CMD
using DataType = int32_t;  ///< INFO_DATATYPE

constexpr uint64_t infinite = ~uint64_t{0};  ///< GENTL_INFINITE

/// @brief GC_ERROR, Abschnitt 6.1.5
enum : Error {
    errSuccess = 0,              ///< GC_ERR_SUCCESS
    errError = -1001,            ///< GC_ERR_ERROR
    errNotInitialized = -1002,   ///< GC_ERR_NOT_INITIALIZED
    errNotImplemented = -1003,   ///< GC_ERR_NOT_IMPLEMENTED
    errResourceInUse = -1004,    ///< GC_ERR_RESOURCE_IN_USE
    errAccessDenied = -1005,     ///< GC_ERR_ACCESS_DENIED
    errInvalidHandle = -1006,    ///< GC_ERR_INVALID_HANDLE
    errInvalidId = -1007,        ///< GC_ERR_INVALID_ID
    errNoData = -1008,           ///< GC_ERR_NO_DATA
    errInvalidParameter = -1009, ///< GC_ERR_INVALID_PARAMETER
    errIo = -1010,               ///< GC_ERR_IO
    errTimeout = -1011,          ///< GC_ERR_TIMEOUT
    errAbort = -1012,            ///< GC_ERR_ABORT
    errInvalidBuffer = -1013,    ///< GC_ERR_INVALID_BUFFER
    errNotAvailable = -1014,     ///< GC_ERR_NOT_AVAILABLE
    errInvalidAddress = -1015,   ///< GC_ERR_INVALID_ADDRESS
    errBufferTooSmall = -1016,   ///< GC_ERR_BUFFER_TOO_SMALL
    errInvalidIndex = -1017,     ///< GC_ERR_INVALID_INDEX
    errParsingChunkData = -1018, ///< GC_ERR_PARSING_CHUNK_DATA
    errInvalidValue = -1019,     ///< GC_ERR_INVALID_VALUE
    errResourceExhausted = -1020,///< GC_ERR_RESOURCE_EXHAUSTED
    errOutOfMemory = -1021,      ///< GC_ERR_OUT_OF_MEMORY
    errBusy = -1022,             ///< GC_ERR_BUSY
};

/// @brief INFO_DATATYPE, Abschnitt 6.4.1.1
enum : DataType {
    typeUnknown = 0,     ///< INFO_DATATYPE_UNKNOWN
    typeString = 1,      ///< INFO_DATATYPE_STRING
    typeStringList = 2,  ///< INFO_DATATYPE_STRINGLIST
    typeInt16 = 3,       ///< INFO_DATATYPE_INT16
    typeUint16 = 4,      ///< INFO_DATATYPE_UINT16
    typeInt32 = 5,       ///< INFO_DATATYPE_INT32
    typeUint32 = 6,      ///< INFO_DATATYPE_UINT32
    typeInt64 = 7,       ///< INFO_DATATYPE_INT64
    typeUint64 = 8,      ///< INFO_DATATYPE_UINT64
    typeFloat64 = 9,     ///< INFO_DATATYPE_FLOAT64
    typePtr = 10,        ///< INFO_DATATYPE_PTR
    typeBool8 = 11,      ///< INFO_DATATYPE_BOOL8
    typeSizet = 12,      ///< INFO_DATATYPE_SIZET
    typeBuffer = 13,     ///< INFO_DATATYPE_BUFFER
    typePtrdiff = 14,    ///< INFO_DATATYPE_PTRDIFF
};

/// @brief TL_INFO_CMD, Abschnitt 6.4.1.3
enum : Cmd {
    tlId = 0,          ///< TL_INFO_ID
    tlVendor = 1,      ///< TL_INFO_VENDOR
    tlModel = 2,       ///< TL_INFO_MODEL
    tlVersion = 3,     ///< TL_INFO_VERSION
    tlType = 4,        ///< TL_INFO_TLTYPE
    tlName = 5,        ///< TL_INFO_NAME
    tlPathName = 6,    ///< TL_INFO_PATHNAME
    tlDisplayName = 7  ///< TL_INFO_DISPLAYNAME
};

/// @brief DEVICE_INFO_CMD, Abschnitt 6.4.3.3
enum : Cmd {
    deviceVendor = 1,           ///< DEVICE_INFO_VENDOR
    deviceModel = 2,            ///< DEVICE_INFO_MODEL
    deviceTlType = 3,           ///< DEVICE_INFO_TLTYPE
    deviceDisplayName = 4,      ///< DEVICE_INFO_DISPLAYNAME
    deviceAccessStatus = 5,     ///< DEVICE_INFO_ACCESS_STATUS
    deviceUserDefinedName = 6,  ///< DEVICE_INFO_USER_DEFINED_NAME
    deviceSerialNumber = 7,     ///< DEVICE_INFO_SERIAL_NUMBER
    deviceVersion = 8           ///< DEVICE_INFO_VERSION
};

/// @brief DEVICE_ACCESS_FLAGS, Abschnitt 6.4.3.1
enum : int32_t {
    accessReadOnly = 2,  ///< DEVICE_ACCESS_READONLY
    accessControl = 3,   ///< DEVICE_ACCESS_CONTROL
    accessExclusive = 4  ///< DEVICE_ACCESS_EXCLUSIVE
};

/// @brief DEVICE_ACCESS_STATUS, Abschnitt 6.4.3.2
enum : int32_t {
    statusUnknown = 0,        ///< DEVICE_ACCESS_STATUS_UNKNOWN
    statusReadWrite = 1,      ///< DEVICE_ACCESS_STATUS_READWRITE
    statusReadOnly = 2,       ///< DEVICE_ACCESS_STATUS_READONLY
    statusNoAccess = 3,       ///< DEVICE_ACCESS_STATUS_NOACCESS
    statusBusy = 4,           ///< DEVICE_ACCESS_STATUS_BUSY
    statusOpenReadWrite = 5,  ///< DEVICE_ACCESS_STATUS_OPEN_READWRITE
    statusOpenReadOnly = 6    ///< DEVICE_ACCESS_STATUS_OPEN_READONLY
};

/// @brief URL_INFO_CMD, Abschnitt 6.4.5.2
enum : Cmd {
    urlUrl = 0  ///< URL_INFO_URL
};

/// @brief STREAM_INFO_CMD, Abschnitt 6.4.4.8
enum : Cmd {
    streamPayloadSize = 7,         ///< STREAM_INFO_PAYLOAD_SIZE
    streamDefinesPayloadSize = 9,  ///< STREAM_INFO_DEFINES_PAYLOADSIZE
    streamBufferAnnounceMin = 12,  ///< STREAM_INFO_BUF_ANNOUNCE_MIN
    streamBufferAlignment = 13     ///< STREAM_INFO_BUF_ALIGNMENT
};

/// @brief BUFFER_INFO_CMD, Abschnitt 6.4.4.4
enum : Cmd {
    bufferBase = 0,                   ///< BUFFER_INFO_BASE
    bufferSize = 1,                   ///< BUFFER_INFO_SIZE
    bufferTimestamp = 3,              ///< BUFFER_INFO_TIMESTAMP
    bufferIsIncomplete = 7,           ///< BUFFER_INFO_IS_INCOMPLETE
    bufferTlType = 8,                 ///< BUFFER_INFO_TLTYPE
    bufferSizeFilled = 9,             ///< BUFFER_INFO_SIZE_FILLED
    bufferWidth = 10,                 ///< BUFFER_INFO_WIDTH
    bufferHeight = 11,                ///< BUFFER_INFO_HEIGHT
    bufferOffsetX = 12,               ///< BUFFER_INFO_XOFFSET
    bufferOffsetY = 13,               ///< BUFFER_INFO_YOFFSET
    bufferPaddingX = 14,              ///< BUFFER_INFO_XPADDING
    bufferFrameId = 16,               ///< BUFFER_INFO_FRAMEID
    bufferImageOffset = 18,           ///< BUFFER_INFO_IMAGEOFFSET
    bufferPixelFormat = 20,           ///< BUFFER_INFO_PIXELFORMAT
    bufferPixelFormatNamespace = 21,  ///< BUFFER_INFO_PIXELFORMAT_NAMESPACE
    bufferContainsChunks = 30,        ///< BUFFER_INFO_CONTAINS_CHUNKDATA
};

/// @brief PIXELFORMAT_NAMESPACE_IDS, Wert von bufferPixelFormatNamespace
enum : uint64_t {
    pixelFormatUnknown = 0,  ///< PIXELFORMAT_NAMESPACE_UNKNOWN
    pixelFormatGev = 1,      ///< PIXELFORMAT_NAMESPACE_GEV
    pixelFormatPfnc32 = 4    ///< PIXELFORMAT_NAMESPACE_PFNC_32BIT
};

/// @brief ACQ_START_FLAGS
enum : int32_t {
    startDefault = 0  ///< ACQ_START_FLAGS_DEFAULT
};
/// @brief ACQ_STOP_FLAGS
enum : int32_t {
    stopDefault = 0  ///< ACQ_STOP_FLAGS_DEFAULT
};
/// @brief ACQ_QUEUE_TYPE
enum : int32_t {
    flushAllDiscard = 4  ///< ACQ_QUEUE_ALL_DISCARD
};
/// @brief EVENT_TYPE
enum : int32_t {
    eventNewBuffer = 1,    ///< EVENT_NEW_BUFFER
    eventRemoteDevice = 4  ///< EVENT_REMOTE_DEVICE
};
/// @brief EVENT_INFO_CMD, für EventGetInfo
enum : Cmd {
    eventSizeMax = 3  ///< EVENT_SIZE_MAX
};
/// @brief EVENT_DATA_INFO_CMD, für EventGetDataInfo
enum : Cmd {
    eventDataId = 0,        ///< EVENT_DATA_ID
    eventDataValue = 1,     ///< EVENT_DATA_VALUE
    eventDataNumericId = 2  ///< EVENT_DATA_NUMID
};

#pragma pack(push, 1)
/// @brief EVENT_NEW_BUFFER_DATA: Daten des Events eventNewBuffer, laut Standard ohne Füllbytes.
struct NewBufferData {
    Handle buffer;  ///< Buffer mit dem neuen Bild
    void* user;     ///< Zeiger, der beim Anmelden übergeben wurde
};
/// @brief SINGLE_CHUNK_DATA: ein Chunk laut DSGetBufferChunkData.
struct ChunkData {
    uint64_t id;       ///< ChunkID
    ptrdiff_t offset;  ///< Abstand vom Anfang des Buffers
    size_t length;     ///< Länge in Byte
};
#pragma pack(pop)
static_assert(sizeof(ChunkData) == 24, "Aufbau nach Standard, Abschnitt 6.5.3");
static_assert(sizeof(NewBufferData) == 16, "Aufbau nach Standard, Abschnitt 6.5.1");

/**
 * @brief Alle verwendeten Funktionen: M(Name, Parameter) für Pflicht, O(Name, Parameter) für solche mit Ersatzweg.
 *
 * Fehlt einem Producer eine Pflichtfunktion, lädt ihn loadProducer() nicht.
 */
#define GTW_GENTL_FUNCTIONS(M, O) \
    M(GCInitLib, (void)) \
    M(GCCloseLib, (void)) \
    O(GCGetLastError, (Error* code, char* text, size_t* size)) \
    M(GCReadPort, (Handle port, uint64_t address, void* buffer, size_t* size)) \
    M(GCWritePort, (Handle port, uint64_t address, const void* buffer, size_t* size)) \
    O(GCGetPortURL, (Handle port, char* url, size_t* size)) \
    O(GCGetNumPortURLs, (Handle port, uint32_t* count)) \
    O(GCGetPortURLInfo, (Handle port, uint32_t index, Cmd cmd, DataType* type, void* buffer, size_t* size)) \
    M(TLOpen, (Handle* system)) \
    M(TLClose, (Handle system)) \
    O(TLGetInfo, (Handle system, Cmd cmd, DataType* type, void* buffer, size_t* size)) \
    M(TLGetNumInterfaces, (Handle system, uint32_t* count)) \
    M(TLGetInterfaceID, (Handle system, uint32_t index, char* id, size_t* size)) \
    M(TLOpenInterface, (Handle system, const char* id, Handle* iface)) \
    M(TLUpdateInterfaceList, (Handle system, Bool8* changed, uint64_t timeout)) \
    M(IFClose, (Handle iface)) \
    M(IFGetNumDevices, (Handle iface, uint32_t* count)) \
    M(IFGetDeviceID, (Handle iface, uint32_t index, char* id, size_t* size)) \
    M(IFUpdateDeviceList, (Handle iface, Bool8* changed, uint64_t timeout)) \
    M(IFGetDeviceInfo, (Handle iface, const char* id, Cmd cmd, DataType* type, void* buffer, size_t* size)) \
    M(IFOpenDevice, (Handle iface, const char* id, int32_t access, Handle* device)) \
    M(DevGetPort, (Handle device, Handle* port)) \
    M(DevGetNumDataStreams, (Handle device, uint32_t* count)) \
    M(DevGetDataStreamID, (Handle device, uint32_t index, char* id, size_t* size)) \
    M(DevOpenDataStream, (Handle device, const char* id, Handle* stream)) \
    M(DSClose, (Handle stream)) \
    O(DSGetInfo, (Handle stream, Cmd cmd, DataType* type, void* buffer, size_t* size)) \
    O(DSAllocAndAnnounceBuffer, (Handle stream, size_t size, void* user, Handle* buffer)) \
    M(DSAnnounceBuffer, (Handle stream, void* memory, size_t size, void* user, Handle* buffer)) \
    M(DSQueueBuffer, (Handle stream, Handle buffer)) \
    M(DSFlushQueue, (Handle stream, int32_t operation)) \
    M(DSRevokeBuffer, (Handle stream, Handle buffer, void** memory, void** user)) \
    M(DSStartAcquisition, (Handle stream, int32_t flags, uint64_t count)) \
    M(DSStopAcquisition, (Handle stream, int32_t flags)) \
    M(DSGetBufferInfo, (Handle stream, Handle buffer, Cmd cmd, DataType* type, void* value, size_t* size)) \
    M(GCRegisterEvent, (Handle source, int32_t type, Handle* event)) \
    M(GCUnregisterEvent, (Handle source, int32_t type)) \
    M(EventGetData, (Handle event, void* data, size_t* size, uint64_t timeout)) \
    O(EventGetInfo, (Handle event, Cmd cmd, DataType* type, void* value, size_t* size)) \
    O(EventGetDataInfo, (Handle event, const void* data, size_t dataSize, Cmd cmd, DataType* type, void* value, size_t* size)) \
    O(DSGetBufferChunkData, (Handle stream, Handle buffer, ChunkData* chunks, size_t* count)) \
    M(DevClose, (Handle device))

/// @brief Zeiger auf alle Funktionen aus #GTW_GENTL_FUNCTIONS mit gleichem Namen, nullptr wenn der Producer eine nicht anbietet.
struct Api {
#define GTW_X(name, params) Error(GTW_GENTL_CALL* name) params = nullptr;
    GTW_GENTL_FUNCTIONS(GTW_X, GTW_X)
#undef GTW_X
};

}
