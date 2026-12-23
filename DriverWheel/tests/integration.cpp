// SPDX-License-Identifier: GPL-3.0-only
#include "../src/plugin.cpp"
#include <assert.h>
namespace {
uint8_t* image;
hud::Entry rows[3];
uint8_t mgr[64],component[3][64],vt[64];
template<class T> void put(uint8_t* p,T v){memcpy(p,&v,sizeof v);}
void setup(){
    image=(uint8_t*)VirtualAlloc(nullptr,184995840,MEM_RESERVE,PAGE_NOACCESS);
    assert(image);
    base=uintptr_t(image);
    const U pages[]={0x09848000,0x0abbe000,0x07446000,0x0999a000};
    for(U page:pages)assert(VirtualAlloc(image+page,4096,MEM_COMMIT,PAGE_READWRITE));
    put(image+hud::manager,uintptr_t(mgr));put(mgr+32,uintptr_t(rows));put(mgr+40,uint16_t(3));
    put(vt+40,base+hud::standardState);
    const U keys[]={hud::pause,hud::quick,hud::shop};
    for(int i=0;i<3;i++){
        rows[i]={keys[i],0,uintptr_t(component[i])};
        put(component[i],uintptr_t(vt));
        component[i][58]=i==1?2:0;
    }
}
bool passenger,plane,heli,cinema,menu,failNative,unsupported;
U picks,action,disabled,stops,high=7;
vise_tick_fn registered;
void logger(void*,vise_log_level_t,vise_str_view_t msg){printf("%.*s\n",int(msg.len),msg.data);}
vise_status_t reg(void*,vise_tick_fn fn,void*,vise_handle_t* h){
    assert(!registered && fn);registered=fn;*h={1,1};return VISE_OK;
}
vise_status_t stop(void*,vise_handle_t h){assert(h.id==1);registered=nullptr;++stops;return VISE_OK;}
vise_status_t getMenu(void*,int32_t* m){*m=menu;return VISE_OK;}
vise_status_t targetInfo(void*,vise_target_image_info_v1* t){
    t->base_address=base;t->image_size=184995840;t->coff_timestamp=unsupported?0:0x6af783d4;
    t->build=str("1.0.2.1");return VISE_OK;
}
vise_status_t native(void*,W id,vise_native_ctx_v1* c){
    if(failNative)return VISE_ERR_UNAVAILABLE;
    auto a=c->args;auto r=c->returns;
    c->return_count=1;
    switch(id){
    case PLAYER::PLAYER_PED_ID:r[0]=2;r[1]=high;c->return_count=2;break;
    case PED::GET_VEHICLE_PED_IS_USING:
        assert(c->arg_count==3 && a[0]==2 && a[1]==high && !a[2]);r[0]=3;r[1]=9;c->return_count=2;break;
    case VEHICLE::GET_PED_IN_VEHICLE_SEAT:
        assert(c->arg_count==3 && a[0]==3 && a[1]==9 && a[2]==UINT32_MAX);
        r[0]=2;r[1]=passenger?99:high;c->return_count=2;break;
    case ENTITY::GET_ENTITY_MODEL:r[0]=123;break;
    case VEHICLE::IS_THIS_MODEL_A_HELI:r[0]=heli;break;
    case VEHICLE::IS_THIS_MODEL_A_PLANE:r[0]=plane;break;
    case CAMERA::IS_CINEMATIC_CAM_RENDERING:r[0]=cinema;break;
    case PAD::SET_CONTROL_VALUE_NEXT_FRAME:
        assert(c->arg_count==3 && a[0]==0 && a[2]==0x3f800000);
        ++picks;action=U(a[1]);r[0]=1;break;
    case PAD::DISABLE_CONTROL_ACTION:
        assert(c->arg_count==3 && !a[0] && a[2]==1);
        for(U k:fire)if(a[1]==k)disabled|=1;
        for(U k:aim)if(a[1]==k)disabled|=2;
        break;
    default:assert(false);
    }
    return VISE_OK;
}
void frame(unsigned mouse,bool tab=true,bool radio=false,bool focus=true){
    disabled=0;
    session.poll(focus,[&](int key){
        return key==VK_LBUTTON ? (mouse&1)!=0 : key==VK_RBUTTON ? (mouse&2)!=0 :
               key==VK_TAB ? tab : key=='1' && radio;
    });
}
void skip(){U before=picks;frame(0);frame(1);assert(picks==before && !disabled);frame(0);}
}
template<class T> T symbol(HMODULE dll,const char* name){
    auto raw=GetProcAddress(dll,name);
    T fn;static_assert(sizeof fn==sizeof raw);
    memcpy(&fn,&raw,sizeof fn);return fn;
}
int main(){
    setup();
    FILE* bad=fopen("test-bindings.ini","w+");assert(bad);
    fputs("Enabled=1\nKeyboardDriving=1\nLB=Tab\nRT=Mouse1\nLT=Mouse2\nVehicleAim=Mouse2\nLB=Alt\n",bad);
    rewind(bad);assert(!bindings(bad));fclose(bad);
    puts("PASS remapped Tab rejected");
    vise_host_api_v1 host{};
    host.size=sizeof host;host.abi_major=VISE_ABI_MAJOR;host.abi_minor=VISE_ABI_MINOR;
    host.log=logger;host.invoke_native=native;host.is_menu_open=getMenu;host.target_image=targetInfo;
    host.register_tick=reg;host.unregister_tick=stop;
    vise_plugin_info_v1 info{};
    auto mod=LoadLibraryW(L"DriverWheel.asi");assert(mod);
    auto start=symbol<vise_plugin_entry_fn>(mod,"vise_plugin_init");
    auto finish=symbol<vise_plugin_shutdown_fn>(mod,"vise_plugin_shutdown");
    assert(start && finish);
    unsupported=true;assert(start(&host,&info)==VISE_ERR_NOT_SUPPORTED && !registered);
    unsupported=false;
    assert(start(&host,&info)==VISE_OK && registered);finish(&host);
    assert(!registered && stops==1 && FreeLibrary(mod));
    puts("PASS Windows ASI load, wrong build rejection, VISE registration and shutdown");
    assert(vise_plugin_init(&host,&info)==VISE_OK);
    int keyReads=0;
    Session idle{};
    auto keys=[&](int){++keyReads;return false;};
    for(int i=0;i<100;i++)idle.poll(true,keys);
    assert(keyReads==200 && !idle.last && !idle.owned);
    idle.poll(false,keys);
    assert(keyReads==200 && idle.last==3);
    frame(1);assert(!picks);frame(0);
    frame(1,false);frame(0,false);frame(2,false);frame(0,false);assert(!picks && !disabled);
    frame(1);assert(picks==1 && action==0x1dfc62af && disabled==1);
    for(int i=0;i<80;++i)frame(1);
    frame(1,false);assert(picks==1 && disabled==1);
    frame(0,false);assert(!disabled);
    frame(2);assert(picks==2 && action==0x038ac8cf && disabled==2);
    ++high;frame(2);assert(!disabled);
    frame(0);frame(3);assert(picks==2 && !disabled);
    frame(0);frame(1,false);frame(1);assert(picks==2 && !disabled);
    frame(0);frame(1,true,true);assert(!disabled && picks==2);
    frame(0);frame(2,true,false,false);frame(2);assert(!disabled && picks==2);
    puts("PASS left/right mapping, no repeats or stale clicks, release guard, player change, focus and radio");
    component[1][58]=0;skip();component[1][58]=2;
    component[1][52]=1;skip();component[1][52]=0;
    component[1][56]=1;skip();component[1][56]=0;
    component[0][58]=2;skip();component[0][58]=0;
    component[2][58]=2;skip();component[2][58]=0;
    image[0x0abbe2e0]=1;skip();image[0x0abbe2e0]=0;
    put(vt+40,uintptr_t(0));skip();put(vt+40,base+hud::standardState);
    put(mgr+40,uint16_t(4097));skip();put(mgr+40,uint16_t(3));
    put(mgr+32,uintptr_t(0x11111111));skip();put(mgr+32,uintptr_t(rows));
    bool* cases[]={&menu,&passenger,&plane,&heli,&cinema,&failNative};
    for(auto flag:cases){*flag=true;skip();*flag=false;}
    frame(2);assert(picks==3 && disabled==2);
    vise_plugin_shutdown(&host);assert(!registered && !session.owned);
    puts("PASS hidden HUD, paused/shop/menu, stale pointers, passenger, flight, cinema, native failure and recovery");
    assert(VirtualFree(image,0,MEM_RELEASE));
}
