// SPDX-License-Identifier: MIT
#define NTDDI_VERSION 0x0A000005

#include <cstddef>
#include <cstdint>
#include <winternl.h>
#include <windows.h>
#include "CRT.h"

extern "C" {
using rp_mmap_hook_type = void* (*)(size_t size, size_t alignment, size_t* offset, size_t* mapped_size);
extern rp_mmap_hook_type rp_mmap_hook;
}

namespace {
rp_mmap_hook_type DefaultSpanMap;

// rpmalloc maps every span with span-size alignment by reserving size + alignment and keeping the padding.
// With 256MB spans and two spans per thread heap that is 1GB of reserved address space per emulated thread,
// which exhausts Wine's 39-bit user address space on Android after a few hundred threads.
// Wine's NtAllocateVirtualMemoryEx honours MEM_ADDRESS_REQUIREMENTS.Alignment, so reserve exactly the span instead.
void* AlignedSpanMap(size_t Size, size_t Alignment, size_t* Offset, size_t* MappedSize) {
  constexpr size_t AllocationGranularity = 0x10000;
  if (Alignment > AllocationGranularity && (Alignment & (Alignment - 1)) == 0) {
    MEM_ADDRESS_REQUIREMENTS Requirements {};
    Requirements.Alignment = Alignment;

    MEM_EXTENDED_PARAMETER Param {};
    Param.Type = MemExtendedParameterAddressRequirements;
    Param.Pointer = &Requirements;

    void* Base = nullptr;
    SIZE_T AllocSize = Size;
    NTSTATUS Status = NtAllocateVirtualMemoryEx(NtCurrentProcess(), &Base, &AllocSize, MEM_RESERVE | MEM_TOP_DOWN, PAGE_READWRITE, &Param, 1);
    if (Status == 0 && Base && (reinterpret_cast<uintptr_t>(Base) & (Alignment - 1)) == 0) {
      *Offset = 0;
      *MappedSize = AllocSize;
      return Base;
    }

    if (Status == 0 && Base) {
      SIZE_T FreeSize = 0;
      NtFreeVirtualMemory(NtCurrentProcess(), &Base, &FreeSize, MEM_RELEASE);
    }
  }

  // Unaligned requests, or a Wine without alignment support: keep rpmalloc's own padded mapping.
  return DefaultSpanMap(Size, Alignment, Offset, MappedSize);
}
} // namespace

namespace FEX::Windows {
void InstallAlignedSpanMap() {
#ifdef _M_ARM64EC
  if (!DefaultSpanMap) {
    DefaultSpanMap = rp_mmap_hook;
    rp_mmap_hook = AlignedSpanMap;
  }
#endif
}
} // namespace FEX::Windows
