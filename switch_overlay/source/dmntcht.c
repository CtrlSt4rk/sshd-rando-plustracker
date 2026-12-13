#include "dmntcht.h"

#include <string.h>

static Service g_dmntchtSrv;
static u64 g_refCnt = 0;

Result dmntchtInitialize(void) {
    if (g_refCnt > 0) {
        g_refCnt++;
        return 0;
    }

    Result rc = smGetService(&g_dmntchtSrv, "dmnt:cht");
    if (R_SUCCEEDED(rc)) {
        g_refCnt = 1;
    }
    return rc;
}

void dmntchtExit(void) {
    if (g_refCnt == 0) {
        return;
    }
    g_refCnt--;
    if (g_refCnt == 0) {
        serviceClose(&g_dmntchtSrv);
    }
}

Service *dmntchtGetServiceSession(void) {
    return &g_dmntchtSrv;
}

Result dmntchtHasCheatProcess(bool *out) {
    u8 tmp = 0;
    Result rc = serviceDispatchOut(&g_dmntchtSrv, 65000, tmp);
    if (R_SUCCEEDED(rc) && out) {
        *out = tmp & 1;
    }
    return rc;
}

Result dmntchtGetCheatProcessMetadata(DmntCheatProcessMetadata *out) {
    return serviceDispatchOut(&g_dmntchtSrv, 65002, *out);
}

Result dmntchtForceOpenCheatProcess(void) {
    return serviceDispatch(&g_dmntchtSrv, 65003);
}

Result dmntchtReadCheatProcessMemory(void *buffer, u64 address, u64 out_size) {
    const struct {
        u64 address;
        u64 out_size;
    } in = {address, out_size};

    return serviceDispatchIn(&g_dmntchtSrv, 65102, in,
        .buffer_attrs = {SfBufferAttr_HipcMapAlias | SfBufferAttr_Out},
        .buffers = {{buffer, out_size}},
    );
}
