#include <windows.h>
#include <assert.h>
#include <stdio.h>
#include "vise.h"
static vise_tick_fn callback;
static void* module;
static vise_status_t install(void* c,vise_tick_fn fn,void *user,vise_handle_t* out) {
 assert(c && user && fn && out && !callback);
 callback=fn;module=user;*out=(vise_handle_t){41,8};return VISE_OK;
}
static vise_status_t remove_tick(void *c,vise_handle_t h) {
 assert(callback && h.id==41 && h.generation==8);
 callback=NULL;return VISE_OK;
}
int main(int argc,char**argv) {
 assert(argc==3);
 HMODULE h=LoadLibraryA(argv[1]);assert(h);
 vise_host_api_v1 host={0};
 host.size=sizeof(host);host.abi_major=VISE_ABI_MAJOR;host.abi_minor=VISE_ABI_MINOR;
 host.ctx=&host;host.register_tick=install;host.unregister_tick=remove_tick;
 vise_plugin_info_v1 info={0};
 typedef int (*init_fn)(const vise_host_api_v1*,vise_plugin_info_v1*);
 typedef void (*exit_fn)(const vise_host_api_v1*);
 init_fn init=(init_fn)GetProcAddress(h,"vise_plugin_init");
 exit_fn end=(exit_fn)GetProcAddress(h,"vise_plugin_shutdown");
 assert(init && end);
 assert(init(NULL,&info)!=VISE_OK);
 assert(init(&host,&info)==VISE_OK && callback && module==h);
 assert(init(&host,&info)==VISE_ERR_ALREADY_REGISTERED);
 callback(module,0.016);
 end(&host);assert(!callback);
 FreeLibrary(h);
 h=LoadLibraryA(argv[2]);assert(h && GetProcAddress(h,"vise_plugin_init") && GetProcAddress(h,"vise_plugin_shutdown"));
 FreeLibrary(h);
 puts("PASS Windows load, ABI rejection, single tick, deregistration, AutoIndicators exports");
}
