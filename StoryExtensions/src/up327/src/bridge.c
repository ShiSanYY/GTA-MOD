/* Local VISE bridge. One host-owned game tick, no interception of PLAYER_PED_ID. */
#include "vise.h"
#include <windows.h>
static vise_handle_t handle;
extern void sl_frame(void *,double);
int sl_init(const vise_host_api_v1 *host,vise_plugin_info_v1 *info) {
    if (!info || !vise_host_compatible(host)) return VISE_ERR_ABI_MISMATCH;
    if (!host->register_tick || !host->unregister_tick) return VISE_ERR_UNAVAILABLE;
    if (vise_handle_valid(handle)) return VISE_ERR_ALREADY_REGISTERED;
    *info=(vise_plugin_info_v1){sizeof(*info),VISE_ABI_MAJOR,VISE_ABI_MINOR,
        {"StreetLaw",9},{"0.1.0-zh.1",10},{"pixl27",6}};
    HMODULE module=NULL;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            (LPCWSTR)&sl_init,&module)) return VISE_ERR_INTERNAL;
    return host->register_tick(host->ctx,sl_frame,module,&handle);
}
void sl_release(const vise_host_api_v1 *host) {
    if (vise_host_compatible(host) && vise_handle_valid(handle)) {
        host->unregister_tick(host->ctx,handle);
        handle=(vise_handle_t){0};
    }
}
