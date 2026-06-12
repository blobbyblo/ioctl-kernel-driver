# ioctl-kernel-driver

> **Archived.** Written January 2019. The beginning of a saga.

My first hand-built kernel driver, written before AI existed to tell you what you were doing wrong. Shoutout to StackOverflow and the members of the OSR forums who answered the same questions from a thousand strangers before me.

IOCTL-based kernel driver used as the communication layer in an early R6S utility.

### How IOCTL should work

IOCTL is the standard Windows mechanism for usermode-to-driver communication. You create a named device object, expose it via a symbolic link under `\DosDevices\`, and let usermode open a handle with `CreateFile` and send requests via `DeviceIoControl`. The driver registers an `IRP_MJ_DEVICE_CONTROL` handler and dispatches on the control code.

A well-formed `CTL_CODE` uses a vendor-defined device type in the range `0x8000-0xFFFF` (values below `0x8000` are reserved for Microsoft, per the [WDK](https://learn.microsoft.com/en-us/windows-hardware/drivers/kernel/defining-i-o-control-codes)), and a vendor-defined function code in the range `0x800-0xFFF` (values below `0x800` are likewise reserved). Access should be `FILE_READ_DATA` or `FILE_WRITE_DATA` rather than `FILE_ANY_ACCESS` if you want the I/O manager to gate callers by the access rights they requested at open time.

For a named device object that should not be openable by arbitrary processes, the driver should call `IoCreateDeviceSecure` with an appropriate SDDL string, such as `SDDL_DEVOBJ_SYS_ALL_ADM_ALL`, rather than plain `IoCreateDevice` which applies no default security descriptor. The WDK [explicitly states](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdmsec/nf-wdmsec-wdmlibiocreatedevicesecure) that any driver creating a named device object without an INF-provided security descriptor must use `WdmlibIoCreateDeviceSecure`.

### What went wrong here

Several things.

The device type is `MOUNTMGRCONTROLTYPE` (`0x6D`), which is a Microsoft-reserved value belonging to the Mount Manager. The function codes (`0x950`, `0x955`, etc.) are also in the Microsoft-reserved range below `0x800`. This was camouflage rather than compliance, and not very convincing camouflage at that due to the address space behind the module being unsigned...

`FILE_SPECIAL_ACCESS` is defined as `0` in the WDK headers, the same value as `FILE_ANY_ACCESS`. Any process that can open the device handle can issue any IOCTL. There is no I/O manager access gate.

The driver uses `IoCreateDevice` with no security descriptor, so the device object inherits whatever defaults the I/O manager applies, which is typically permissive for kernel-mode drivers. Any unprivileged process can open `\\\\.\\ESET`.

### Why this is trivially detected

Every kernel anti-cheat worth anything can find this in their sleep, and there are several independent reasons why.

A named device object under `\Device\` and a symbolic link under `\DosDevices\` are enumerable by anything that can call `NtQueryDirectoryObject` on the object namespace, which includes any kernel driver. An unexpected device object that does not belong to a known system or vendor driver is an immediate flag.

The driver itself appears in `PsLoadedModuleList` and in the results of `ZwQuerySystemInformation(SystemModuleInformation)`. This driver does nothing to remove itself from either. Even if it did, the device object in the namespace would remain.

Any process that opens a handle to the device is detectable via `ZwQuerySystemInformation(SystemHandleInformation)` from kernel. The AC sees a game process holding a handle to `\Device\ESET`, knows it did not put that device there, and that is the end of that.

The shared-memory and function-hook approaches in this collection exist largely because this one is so loud.

### Structure

```
shared/
  protocol.h    CTL_CODEs, request/response structs
driver/
  driver.c      DriverEntry, IRP dispatch, read/write/module handlers
```

### Usermode usage

```c
HANDLE device = CreateFileW(L"\\\\.\\ESET",
    GENERIC_READ | GENERIC_WRITE, 0, NULL,
    OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);

KERNEL_READ_REQUEST req = { .ProcessId = pid, .SourceAddress = addr, .TargetAddress = buf, .Size = size };
DeviceIoControl(device, IO_READ_REQUEST, &req, sizeof(req), &req, sizeof(req), &bytes, NULL);
```
