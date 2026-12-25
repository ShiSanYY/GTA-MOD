// SPDX-License-Identifier: GPL-3.0-only
// Mock target layout and ABI scaffold adapted from DriverWheel/tests/integration.cpp.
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
    }
}
bool menu,dead,cut,loading,unsupported,deny,fail,switching,denyMove;
U high=7,vehicle=3,opens,lamps,picks,action,disabled,stops,calls,station=4;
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
    ++calls;
    if(fail)return VISE_ERR_UNAVAILABLE;
    auto a=c->args;auto r=c->returns;
    c->return_count=1;
    switch(id){
    case PLAYER::PLAYER_PED_ID:r[0]=2;r[1]=high;c->return_count=2;break;
    case PED::GET_VEHICLE_PED_IS_USING:
        assert(c->arg_count==3 && a[0]==2 && a[1]==high && !a[2]);
        r[0]=vehicle;r[1]=vehicle?9:0;c->return_count=2;break;
    case PED::IS_PED_ON_FOOT:r[0]=!vehicle;break;
    case PED::IS_PED_DEAD_OR_DYING:r[0]=dead;break;
    case ANIMSCENE::_IS_CUTSCENE_PLAYING:r[0]=cut;break;
    case STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS:r[0]=switching;break;
    case DLC::GET_IS_LOADING_SCREEN_ACTIVE:r[0]=loading;break;
    case CAMERA::IS_SCREEN_FADED_IN:r[0]=1;break;
    case AUDIO::GET_PLAYER_RADIO_STATION_INDEX:r[0]=station;break;
    case PAD::SET_CONTROL_VALUE_NEXT_FRAME:
        assert(c->arg_count==3 && a[0]==0 && a[2]==0x3f800000);
        if(a[1]==hash("INPUT_VEH_OPEN_VEHICLE_MENU"))++opens;
        else if(a[1]==hash("INPUT_WEAPON_SPECIAL"))++lamps;
        else {++picks;action=U(a[1]);if(denyMove){r[0]=0;break;}}
        r[0]=!deny;break;
    case PAD::DISABLE_CONTROL_ACTION:
        assert(c->arg_count==3 && !a[0] && a[2]==1);
        if(a[1]==hash("INPUT_VEH_ATTACK"))disabled|=1;
        if(a[1]==hash("INPUT_VEH_AIM"))disabled|=2;
        break;
    default:assert(false);
    }
    return VISE_OK;
}
U timeMs=1;
void frame(bool one,unsigned mouse=0,bool shift=false,bool mod=false,bool focused=true){
    timeMs+=20;disabled=0;
    session.step({focused,one,shift,mod,mouse,timeMs});
}
void closeMenu(){component[1][58]=0;frame(false);}
void openMenu(){closeMenu();frame(true);component[1][58]=2;frame(true);}
}
template<class T> T symbol(HMODULE dll,const char* name){
    auto raw=GetProcAddress(dll,name);T fn;
    static_assert(sizeof fn==sizeof raw);memcpy(&fn,&raw,sizeof fn);return fn;
}
int main(){
    setup();
    vise_host_api_v1 host{};
    host.size=sizeof host;host.abi_major=VISE_ABI_MAJOR;host.abi_minor=VISE_ABI_MINOR;
    host.log=logger;host.invoke_native=native;host.is_menu_open=getMenu;host.target_image=targetInfo;
    host.register_tick=reg;host.unregister_tick=stop;
    vise_plugin_info_v1 info{};
    auto mod=LoadLibraryW(L"RadioInput.asi");assert(mod);
    auto start=symbol<vise_plugin_entry_fn>(mod,"vise_plugin_init");
    auto finish=symbol<vise_plugin_shutdown_fn>(mod,"vise_plugin_shutdown");
    assert(start && finish);
    unsupported=true;assert(start(&host,&info)==VISE_ERR_NOT_SUPPORTED && !registered);
    unsupported=false;
    assert(start(&host,&info)==VISE_OK && registered);finish(&host);
    assert(!registered && stops==1 && FreeLibrary(mod));
    assert(vise_plugin_init(&host,&info)==VISE_OK);
    FILE* bad=fopen("bad.ini","w+");assert(bad);
    fputs("Enabled=1\nKeyboardDriving=1\nLB=Tab\nRT=Mouse1\nLT=Mouse2\nVehicleAim=Mouse2\nDpadLeft=Left\nA=Shift,Enter\nX=Space,1\n",bad);
    rewind(bad);assert(!bindings(bad));fclose(bad);remove("bad.ini");
    for(int i=0;i<100;++i)frame(false);
    assert(!calls);
    frame(true,0,true);frame(true);closeMenu();
    frame(true,0,false,true);closeMenu();
    frame(true,1);closeMenu();frame(true,2);closeMenu();
    assert(!opens && !lamps);
    component[0][58]=2;frame(true);closeMenu();component[0][58]=0;
    put(mgr+32,uintptr_t(1));frame(true);closeMenu();put(mgr+32,uintptr_t(rows));
    assert(!opens);
    frame(true);frame(true,1);assert(!picks);
    component[1][58]=2;frame(true,1);assert(!picks);frame(true);
    for(U i=0;i<19;i++){
        unsigned button=1u<<(i%2);
        frame(true,button,i==3);
        assert(picks==i+1 && action==(button==1?0x7043ca3eu:0x2ceb131bu) && disabled==button);
        for(int j=0;j<6;j++)frame(true,button);
        assert(picks==i+1);frame(true);
        if(i==9)++station;
    }
    input.wheel(120);frame(true);assert(picks==20 && action==0x69cf4b1f);
    frame(true);input.wheel(-120);frame(true);assert(picks==21 && action==0x7e8db55c);
    frame(true);frame(true,2);frame(false,2);assert(disabled==2);
    frame(false);assert(!disabled && picks==22);
    puts("PASS HUD gate, 19 clicks, shift, wheel, held button and release isolation");
    closeMenu();component[1][58]=2;frame(true);frame(true,1);assert(picks==22);
    for(bool* flag:{&dead,&cut,&switching,&menu,&loading,&fail}){
        openMenu();*flag=true;frame(true,1);*flag=false;frame(true);frame(true,2);assert(picks==22);
    }
    openMenu();++high;frame(true,1);
    openMenu();++vehicle;frame(true,1);
    openMenu();frame(true,0,false,false,false);frame(true);frame(true,1);
    openMenu();component[0][58]=2;frame(true,1);component[0][58]=0;
    openMenu();frame(true,0,false,true);frame(true,2);
    openMenu();put(mgr+32,uintptr_t(1));frame(true,2);put(mgr+32,uintptr_t(rows));
    assert(picks==22);
    openMenu();deny=true;frame(true,1);deny=false;frame(true);frame(true,1);assert(picks==22);
    closeMenu();vehicle=0;frame(true,2);frame(true,2);frame(true);assert(lamps==1);
    closeMenu();frame(true);frame(true,2);assert(lamps==1);
    closeMenu();vehicle=3;frame(true);timeMs+=1900;frame(true);
    component[1][58]=2;frame(true,1);assert(picks==22);
    openMenu();input.wheel(120);frame(false);openMenu();frame(true);assert(picks==22);
    openMenu();frame(true,1);assert(picks==23);
    openMenu();denyMove=true;frame(true,1);denyMove=false;frame(true);frame(true,2);assert(picks==24);
    vise_plugin_shutdown(&host);assert(!registered && stops==2);
    assert(VirtualFree(image,0,MEM_RELEASE));
    puts("PASS gameplay gates, HUD faults, change of owner, native rejection, lamp, recovery and Windows ASI load/unload");
}
