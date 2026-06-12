#pragma once

// CTL_CODEs for the ESET-disguised device.
// Device type 0x6D (MOUNTMGRCONTROLTYPE) makes the device look like
// the mount manager rather than a custom driver.

#define IO_READ_REQUEST         CTL_CODE(0x6D, 0x950, METHOD_BUFFERED, FILE_SPECIAL_ACCESS)
#define IO_WRITE_REQUEST        CTL_CODE(0x6D, 0x955, METHOD_BUFFERED, FILE_SPECIAL_ACCESS)
#define IO_GET_MODULE_REQUEST   CTL_CODE(0x6D, 0x970, METHOD_BUFFERED, FILE_SPECIAL_ACCESS)
#define IO_CLEAR_UNLOADED       CTL_CODE(0x6D, 0x975, METHOD_BUFFERED, FILE_SPECIAL_ACCESS)

typedef struct _KERNEL_READ_REQUEST
{
    ULONG  ProcessId;
    ULONGLONG SourceAddress;
    ULONGLONG TargetAddress;
    ULONG  Size;
} KERNEL_READ_REQUEST, *PKERNEL_READ_REQUEST;

typedef struct _KERNEL_WRITE_REQUEST
{
    ULONG  ProcessId;
    ULONGLONG SourceAddress;
    ULONGLONG TargetAddress;
    ULONG  Size;
} KERNEL_WRITE_REQUEST, *PKERNEL_WRITE_REQUEST;

typedef struct _KERNEL_MODULE_REQUEST
{
    ULONG     ProcessId;
    ULONGLONG ModuleBase;  // written by driver
    wchar_t   ModuleName[64];
} KERNEL_MODULE_REQUEST, *PKERNEL_MODULE_REQUEST;
