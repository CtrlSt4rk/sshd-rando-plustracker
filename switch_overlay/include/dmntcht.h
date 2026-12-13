#pragma once

#include <switch.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    u64 base;
    u64 size;
} DmntMemoryRegionExtents;

typedef struct {
    u64 process_id;
    u64 title_id;
    DmntMemoryRegionExtents main_nso_extents;
    DmntMemoryRegionExtents heap_extents;
    DmntMemoryRegionExtents alias_extents;
    DmntMemoryRegionExtents address_space_extents;
    u8 main_nso_build_id[0x20];
} DmntCheatProcessMetadata;

Result dmntchtInitialize(void);
void dmntchtExit(void);
Service *dmntchtGetServiceSession(void);

Result dmntchtHasCheatProcess(bool *out);
Result dmntchtGetCheatProcessMetadata(DmntCheatProcessMetadata *out);
Result dmntchtForceOpenCheatProcess(void);
Result dmntchtReadCheatProcessMemory(void *buffer, u64 address, u64 out_size);

#ifdef __cplusplus
}
#endif
