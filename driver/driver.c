#include <ntddk.h>
#include <wdm.h>
#include "../shared/protocol.h"

#define DEVICE_NAME     L"\\Device\\ESET"
#define DEVICE_SYMLINK  L"\\DosDevices\\ESET"

PDEVICE_OBJECT g_DeviceObject = NULL;

// Junk function to break up code flow for basic static analysis.
static VOID drvSanitize(PVOID unused)
{
    UNREFERENCED_PARAMETER(unused);
    volatile int x = 0;
    for (int i = 0; i < 3; i++) x += i;
}

static NTSTATUS ReadVirtualMemory(PEPROCESS Process, PVOID Source, PVOID Target, SIZE_T Size)
{
    SIZE_T bytes = 0;
    return MmCopyVirtualMemory(Process, Source, PsGetCurrentProcess(), Target, Size, KernelMode, &bytes);
}

static NTSTATUS WriteVirtualMemory(PEPROCESS Process, PVOID Source, PVOID Target, SIZE_T Size)
{
    SIZE_T bytes = 0;
    return MmCopyVirtualMemory(PsGetCurrentProcess(), Source, Process, Target, Size, KernelMode, &bytes);
}

static NTSTATUS IoControl(PDEVICE_OBJECT DeviceObject, PIRP Irp)
{
    UNREFERENCED_PARAMETER(DeviceObject);

    NTSTATUS status = STATUS_SUCCESS;
    PIO_STACK_LOCATION stack = IoGetCurrentIrpStackLocation(Irp);
    ULONG controlCode = stack->Parameters.DeviceIoControl.IoControlCode;

    drvSanitize(NULL);

    switch (controlCode)
    {
    case IO_READ_REQUEST:
    {
        PKERNEL_READ_REQUEST req = (PKERNEL_READ_REQUEST)Irp->AssociatedIrp.SystemBuffer;
        PEPROCESS proc = NULL;

        status = PsLookupProcessByProcessId((HANDLE)(ULONG_PTR)req->ProcessId, &proc);
        if (NT_SUCCESS(status))
        {
            status = ReadVirtualMemory(proc,
                (PVOID)req->SourceAddress,
                (PVOID)req->TargetAddress,
                req->Size);
            ObDereferenceObject(proc);
        }
        break;
    }
    case IO_WRITE_REQUEST:
    {
        PKERNEL_WRITE_REQUEST req = (PKERNEL_WRITE_REQUEST)Irp->AssociatedIrp.SystemBuffer;
        PEPROCESS proc = NULL;

        status = PsLookupProcessByProcessId((HANDLE)(ULONG_PTR)req->ProcessId, &proc);
        if (NT_SUCCESS(status))
        {
            status = WriteVirtualMemory(proc,
                (PVOID)req->SourceAddress,
                (PVOID)req->TargetAddress,
                req->Size);
            ObDereferenceObject(proc);
        }
        break;
    }
    case IO_GET_MODULE_REQUEST:
    {
        PKERNEL_MODULE_REQUEST req = (PKERNEL_MODULE_REQUEST)Irp->AssociatedIrp.SystemBuffer;
        PEPROCESS proc = NULL;

        status = PsLookupProcessByProcessId((HANDLE)(ULONG_PTR)req->ProcessId, &proc);
        if (NT_SUCCESS(status))
        {
            // Walk the PEB loader list of the target process to find the module base.
            // Omitted; implementation depends on attaching to process context.
            req->ModuleBase = 0;
            ObDereferenceObject(proc);
        }
        break;
    }
    case IO_CLEAR_UNLOADED:
        // Zero the MmUnloadedDrivers entry for this driver.
        // Implementation omitted, same pattern as utils.h in the ksocket driver.
        break;

    default:
        status = STATUS_INVALID_DEVICE_REQUEST;
        break;
    }

    Irp->IoStatus.Status = status;
    Irp->IoStatus.Information = 0;
    IoCompleteRequest(Irp, IO_NO_INCREMENT);
    return status;
}

static NTSTATUS CreateCall(PDEVICE_OBJECT DeviceObject, PIRP Irp)
{
    UNREFERENCED_PARAMETER(DeviceObject);
    IoCompleteRequest(Irp, IO_NO_INCREMENT);
    return Irp->IoStatus.Status = STATUS_SUCCESS;
}

static NTSTATUS CloseCall(PDEVICE_OBJECT DeviceObject, PIRP Irp)
{
    UNREFERENCED_PARAMETER(DeviceObject);
    IoCompleteRequest(Irp, IO_NO_INCREMENT);
    return Irp->IoStatus.Status = STATUS_SUCCESS;
}

static VOID DriverUnload(PDRIVER_OBJECT DriverObject)
{
    UNICODE_STRING symlink = RTL_CONSTANT_STRING(DEVICE_SYMLINK);
    IoDeleteSymbolicLink(&symlink);
    if (g_DeviceObject)
        IoDeleteDevice(g_DeviceObject);
    UNREFERENCED_PARAMETER(DriverObject);
}

NTSTATUS DriverEntry(PDRIVER_OBJECT DriverObject, PUNICODE_STRING RegistryPath)
{
    UNREFERENCED_PARAMETER(RegistryPath);

    UNICODE_STRING devName  = RTL_CONSTANT_STRING(DEVICE_NAME);
    UNICODE_STRING symlink  = RTL_CONSTANT_STRING(DEVICE_SYMLINK);

    NTSTATUS status = IoCreateDevice(DriverObject, 0, &devName,
        FILE_DEVICE_UNKNOWN, FILE_DEVICE_SECURE_OPEN, FALSE, &g_DeviceObject);
    if (!NT_SUCCESS(status)) return status;

    status = IoCreateSymbolicLink(&symlink, &devName);
    if (!NT_SUCCESS(status))
    {
        IoDeleteDevice(g_DeviceObject);
        return status;
    }

    DriverObject->MajorFunction[IRP_MJ_CREATE]         = CreateCall;
    DriverObject->MajorFunction[IRP_MJ_CLOSE]          = CloseCall;
    DriverObject->MajorFunction[IRP_MJ_DEVICE_CONTROL] = IoControl;
    DriverObject->DriverUnload                         = DriverUnload;

    g_DeviceObject->Flags &= ~DO_DEVICE_INITIALIZING;
    return STATUS_SUCCESS;
}
