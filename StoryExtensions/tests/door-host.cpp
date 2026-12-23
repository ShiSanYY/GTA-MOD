#include <windows.h>
#include <bit>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <vise.h>
#include <vise_natives.hpp>
#define REQUIRE(x) do{if(!(x)){printf("FAIL at %d: %s\n",__LINE__,#x);std::exit(1);}}while(0)
static vise_tick_fn tick;
static int called,registered;
static bool mismatch,ready;
static void event(void*,vise_log_level_t,vise_str_view_t text){
    printf("%.*s\n",(int)text.len,text.data);
}
static vise_status_t reg(void*,vise_tick_fn f,void*,vise_handle_t *out){
    REQUIRE(!tick&&f&&out);tick=f;*out={17,4};++registered;return VISE_OK;
}
static vise_status_t unreg(void*,vise_handle_t h){
    REQUIRE(tick&&h.id==17&&h.generation==4);tick=nullptr;return VISE_OK;
}
static vise_status_t nat(void*,uint64_t name,vise_native_ctx_v1 *ctx){
    REQUIRE(ctx->arg_count==0);
    if(name==vise::natives::MISC::GET_GAME_TIMER)ctx->returns[0]=170;
    else REQUIRE(name==vise::natives::CAMERA::IS_SCREEN_FADED_IN);
    ++called;return VISE_OK;
}
static vise_status_t image(void*,vise_target_image_info_v1* out){
    if(!ready)return VISE_ERR_UNAVAILABLE;
    // Plain non-executable test data. Only signature bytes are populated.
    static auto buf=(char*)calloc(1,184995840);
    REQUIRE(buf);
    memcpy(buf+0x686700,"\x41\x57\x41\x56\x41\x54\x56\x57\x53\x48\x83\xec",12);
    memcpy(buf+0x1360120,"\x41\x57\x41\x56\x41\x55\x41\x54\x56\x57\x55\x53",12);
    memcpy(buf+0x1219100,"\x56\x57\x53\x48\x83\xec\x30\x48\x89\xce\x0f\xb7",12);
    memcpy(buf+0x135f2e0,"\x44\x8b\x0d\xb1\x35\x8c\x06\x45\x85\xc9\x74\x2e",12);
    memcpy(buf+0x135f2e0+19,"\x4c\x8b\x15\x96\x35\x8c\x06",7);
    memcpy(buf+0x29d5eb0,"\x0f\xb7\x05\xa9\x19\x42\x07\x48\x85\xc0\x74\x27\x48\x8b\x0d\x95\x19\x42\x07",19);
    memcpy(buf+0x3e95de0,"\x38\x0d\x52\xb0\xfa\x05\x74\x06\x88\x0d\x4a\xb0\xfa\x05\xc3",15);
    if(mismatch)buf[0x686700]=0;
    *out={sizeof(*out),1794606036,(uint64_t)buf,184995840,{"1.0.2.1",7}};
    return VISE_OK;
}
int main(int argc,char**argv){
    REQUIRE(argc==2);
    for(int i=0;i<2;i++){
        HMODULE h=LoadLibraryA(argv[1]);REQUIRE(h);
        using Init=vise_status_t(*)(const vise_host_api_v1*,vise_plugin_info_v1*);
        using End=void(*)(const vise_host_api_v1*);
        auto init=std::bit_cast<Init>(GetProcAddress(h,"vise_plugin_init"));
        auto end=std::bit_cast<End>(GetProcAddress(h,"vise_plugin_shutdown"));
        REQUIRE(init&&end);vise_host_api_v1 host{};vise_plugin_info_v1 info{};
        host.abi_major=VISE_ABI_MAJOR;host.abi_minor=VISE_ABI_MINOR;host.size=sizeof(host);
        host.log=event;host.register_tick=reg;host.unregister_tick=unreg;
        host.invoke_native=nat;host.target_image=image;
        REQUIRE(init(nullptr,&info)==VISE_ERR_ABI_MISMATCH);
        REQUIRE(init(&host,&info)==VISE_OK);
        REQUIRE(init(&host,&info)==VISE_ERR_ALREADY_REGISTERED);
        mismatch=i==0;ready=false;called=0;
        tick(nullptr,0.016);REQUIRE(!called);
        ready=true;tick(nullptr,0.016);REQUIRE(called==(mismatch?0:2));
        end(&host);REQUIRE(!tick);FreeLibrary(h);
    }
    REQUIRE(registered==2);puts("PASS Windows DLL, missing game, rejected mismatch, simulated frame and unload");
}
