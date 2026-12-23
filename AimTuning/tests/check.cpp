#include <initializer_list>
#include "../src/plugin.cpp"
#include <cassert>
#include <cmath>
namespace {
struct State {
    bool aiming=true,first=false,rifle=false,gun=true,menu=false,dead=false,fade=false,swap=false,cinema=false,missing=false;
    bool pedAim=false;
    float zoom=0, fov=50;
    Word fail=0;
} s;
unsigned opticsReads=0;
vise_status_t native(void*,Word id,vise_native_ctx_v1* c) {
    if(id==CAMERA::IS_FIRST_PERSON_AIM_CAM_ACTIVE || id==CAMERA::_GET_CAMERA_AIM_ZOOM_BLEND)
        ++opticsReads;
    if(id==s.fail) return VISE_ERR_UNAVAILABLE;
    c->return_count=1;
    auto r=c->returns;
    switch(id) {
        case CAMERA::IS_AIM_CAM_ACTIVE:*r=s.aiming;break;
        case CAMERA::IS_FIRST_PERSON_AIM_CAM_ACTIVE:*r=s.first;break;
        case CAMERA::_GET_CAMERA_AIM_ZOOM_BLEND:*r=bits(s.zoom);break;
        case CAMERA::GET_FINAL_RENDERED_CAM_FOV:*r=bits(s.fov);break;
        case CAMERA::IS_SCREEN_FADED_OUT:*r=s.fade;break;
        case CAMERA::IS_CINEMATIC_CAM_RENDERING:*r=s.cinema;break;
        case STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS:*r=s.swap;break;
        case PLAYER::PLAYER_PED_ID:r[0]=s.missing?0:11;r[1]=22;c->return_count=2;break;
        case PED::_IS_PED_AIMING:assert(c->arg_count==2);*r=s.pedAim;break;
        case PED::IS_PED_DEAD_OR_DYING:assert(c->arg_count==3 && c->args[2]==1);*r=s.dead;break;
        case WEAPON::GET_SELECTED_PED_WEAPON:
            assert(c->arg_count==2 && c->args[0]==11 && c->args[1]==22);
            *r=s.rifle?0x2f824957:0x63701876;break;
        case WEAPON::_IS_WEAPON_SNIPER:assert(c->arg_count==1);*r=c->args[0]==0x2f824957;break;
        case WEAPON::IS_WEAPON_A_GUN:*r=s.gun;break;
        default:assert(false);
    }
    return VISE_OK;
}
vise_status_t menu(void*,int32_t* m){*m=s.menu;return VISE_OK;}
void logger(void*,vise_log_level_t,vise_str_view_t){}
}
int main(){
    // Read the executable as ordinary file bytes. Nothing from vodka.exe is executed.
    HANDLE file=CreateFileW(L"E:\\GTA\\VODKA\\vodka.exe",GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
    assert(file!=INVALID_HANDLE_VALUE);
    auto buf=new unsigned char[4096];DWORD n;
    assert(ReadFile(file,buf,4096,&n,nullptr) && n==4096);
    auto* nt=reinterpret_cast<IMAGE_NT_HEADERS64*>(buf+reinterpret_cast<IMAGE_DOS_HEADER*>(buf)->e_lfanew);
    auto& code=*IMAGE_FIRST_SECTION(nt);
    DWORD stamp=nt->FileHeader.TimeDateStamp,size=nt->OptionalHeader.SizeOfImage;
    assert(size==0x50d5000 && code.VirtualAddress+code.SizeOfRawData<size);
    auto mem=(unsigned char*)VirtualAlloc(nullptr,size,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE);
    assert(mem && SetFilePointer(file,code.PointerToRawData,nullptr,FILE_BEGIN)!=INVALID_SET_FILE_POINTER);
    assert(ReadFile(file,mem+code.VirtualAddress,code.SizeOfRawData,&n,nullptr) && n==code.SizeOfRawData);
    CloseHandle(file);delete[] buf;
    assert(resolve(mem,stamp,size)==(volatile LONG*)(mem+sensRva));
    assert(!resolve(mem,stamp+1,size) && !resolve(mem,stamp,size-1));
    // Refuse a stale or mistyped sensitivity location, even if all three byte checks match.
    for(auto end:{0x2d4be0+6,0x1015e88+6,0x108cd9d+8}) {
        int32_t displacement;
        memcpy(&displacement,mem+end-4,sizeof displacement);
        assert(size_t(end+displacement)==sensRva);
    }
    for(auto off:{0x2d4be0,0x1015e88,0x108cd9d}) {
        mem[off]^=1;assert(!resolve(mem,stamp,size));mem[off]^=1;
    }
    VirtualFree(mem,0,MEM_RELEASE);
    puts("PASS exact VODKA file, mismatched builds and 3 modified references");
    HMODULE dll=LoadLibraryW(L"dist\\AimTuning.asi");
    assert(dll && GetProcAddress(dll,"vise_plugin_shutdown"));
    auto entry=GetProcAddress(dll,"vise_plugin_init");
    decltype(&vise_plugin_init) init{};
    static_assert(sizeof init==sizeof entry);
    memcpy(&init,&entry,sizeof init);
    assert(init && init(nullptr,nullptr)==VISE_ERR_ABI_MISMATCH);
    FreeLibrary(dll);
    assert(!liveSlot());
    vise_target_image_info_v1 target{};
    target.base_address=1;target.image_size=184995840;target.coff_timestamp=0x6af783d4;
    target.build=sv("1.0.2.1");assert(supported(target));target.build=sv("1.0.2.0");assert(!supported(target));
    puts("PASS Windows ASI exports, ABI and game version checks");
    vise_host_api_v1 h{};
    h.log=logger;h.invoke_native=native;h.is_menu_open=menu;api=&h;
    LONG temp=bits(.0015f);gain.slot=&temp;
    auto check=[&](float v,bool held=true){
        gain.update(choose(held)); assert(fabsf(number(temp)-v)<1e-9f);
    };
    check(.0015f,false);s.aiming=false;check(.0015f);
    s.pedAim=true;check(.0012f);s.pedAim=false;check(.0015f);
    opticsReads=0;
    s.aiming=true;check(.0012f);s.first=true;check(.0012f);
    assert(!opticsReads); // ordinary gun, already confirmed by aim camera
    s.rifle=true;check(.000225f);s.aiming=false;check(.000225f);
    for(int i=0;i<5000;i++)check(.000225f);
    s.first=false;s.zoom=.8f;check(.000225f);s.zoom=0;check(.0015f);
    s.aiming=true;check(.0012f);s.fov=16;check(.000225f);
    s.rifle=false;check(.0012f);s.gun=false;check(.0015f);s.gun=true;
    for(bool* flag:{&s.dead,&s.fade,&s.menu,&s.swap,&s.missing,&s.cinema}) {
        check(.0012f);*flag=true;check(.0015f);*flag=false;
    }
    s.fail=WEAPON::GET_SELECTED_PED_WEAPON;check(.0015f);s.fail=0;
    check(.0012f);temp=bits(.002f);check(.0016f);check(.002f,false);
    check(.0016f);temp=bits(.0011f);check(.0011f,false);
    temp=0;check(0);temp=bits(.0015f);
    for(int i=0;i<1000;i++){s.rifle=true;check(.000225f);s.rifle=false;check(.0012f);check(.0015f,false);}
    s.rifle=true;check(.000225f);vise_plugin_shutdown(&h);assert(temp==bits(.0015f));
    puts("PASS scope/normal/free, zoom, rapid swaps, external changes, gates, native failure, unload");
}
