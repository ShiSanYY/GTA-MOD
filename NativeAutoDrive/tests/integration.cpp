#define TEST_HOST
#include "../src/plugin.cpp"
#include <stdlib.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"line %d failed: %s\n",__LINE__,#x);exit(1);}}while(0)
static KeyHandler handler;
static bool legacyStub;
static int legacyCalls, viseCalls;
static int32_t capability;
static vise_status_t result=VISE_ERR_UNAVAILABLE;
static vise_status_t VISE_CALL queryHooks(void*,vise_str_view_t name,int32_t* out) {
    CHECK(name.len==5 && !memcmp(name.data,"hooks",5));
    *out=capability;
    return VISE_OK;
}
static Dispatch dispatch;
static Byte* image;
static constexpr size_t size=layout::localPlayer+8;
static Byte ped[256],car[256],taskData[0x400],ctrl[16],foreign[256];
static Byte *state=taskData+0x2c4,*driver=ped;
static Byte &phase=state[0x10], &gear=state[0x11];
static bool allow=true,forceEnd=false,refuse=false,enabled=true,missing=false;
static int messages=0,ticks=0,ends=0,requests=0;
static int hints=0,parts=0,blocks=0;
static bool cinema=false;
static float aspect=16.f/9;
static uint64_t id;
void setId(Byte* data,uint32_t n){memcpy(data+0x9c,&n,4);}
void nativeTick(Byte* s,Byte* task) {
    CHECK(s==state && task==taskData);
    ticks++;
    s[0x1c]=0xfd;
    if(!(ctrl[5]&4)) return;
    requests++;
    ctrl[5]|=0x40; // A concurrent game flag must survive restoration.
    if(forceEnd || refuse) phase=0;
    else if(!phase){phase=1;gear=1;}
    else if(phase==1) phase=2;
}
void releaseTask(Byte* s,Byte* task,Byte* vehicle) {
    CHECK(s==state && task==taskData && vehicle==car && phase==2);
    ends++; phase=0;
}
Byte* getDriver(uint32_t n){ CHECK(n==read<uint32_t>(car+0x9c));return driver; }
Byte* getSettings(uint32_t n){ CHECK(n==9);return missing?nullptr:ctrl; }
extern "C" {
void scriptRegister(HMODULE,void(*)()){}
void scriptUnregister(HMODULE){}
void unloadHandlerRegister(HMODULE,void(*)()){}
void scriptWait(DWORD){}
void keyboardHandlerRegister(KeyHandler h){handler=h;}
void keyboardHandlerUnregister(KeyHandler){handler=nullptr;}
void nativeInit(uint64_t n){id=n;}
void nativePush64(uint64_t){CHECK(id==disableAction);}
uint64_t* nativeCall(){
    static uint64_t value;
    if(id==disableAction) ++blocks;
    value=id==layout::cinematic?cinema:id==layout::active?phase==2:id==layout::canDrive?allow:id==layout::visible;
    return &value;
}
BOOL nativeExists(uint64_t){return enabled;}
void showNotification(const char*){messages++;}
float getTextWidth(const char* text,float size){
    float units=0;
    for(const unsigned char* p=(const unsigned char*)text;*p;++p)
        if(*p<128) units+=.58f; else if((*p&0xc0)!=0x80) units+=1;
    return units*size/aspect;
}
static bool live[16]{};
static int created,released,lastRing=-1;
int createTextureFromPixels(const void* pixels,int w,int h){
    int id=-1;
    for(int i=0;i<3;++i) if(pixels==hud::gears[i])id=i;
    for(int i=0;i<13;++i) if(pixels==hud::rings[i])id=i+3;
    CHECK(id>=0 && !live[id]);
    CHECK((id<3 && w==556 && h==232) || (id>=3 && w==116 && h==116));
    auto data=static_cast<const unsigned char*>(pixels);
    CHECK(!data[3] && !data[w*h*4-1]);
    if(id<3)CHECK(data[4*(w*108+200)+3]==0); // Empty space between lines.
    live[id]=true;++created;return id;
}
void releaseTexture(int id){
    CHECK(id>=0 && id<16 && live[id]);live[id]=false;++released;
}
bool nearPixel(float a,float b){return a-b<.05f && b-a<.05f;}
void drawImage(int id,float x,float y,float w,float h,float alpha){
    CHECK(!cinema && phase==2 && session.mode==Mode::driving);
    CHECK(id>=0 && id<16 && live[id] && alpha==1.f);
    float width=1440*aspect;
    CHECK(nearPixel((x-43.f/2560)*width,parts?220.f:0.f));
    CHECK(nearPixel(y*1440,parts?96.f:38.f));
    CHECK(nearPixel(w*width,parts?58.f:278.f));
    CHECK(nearPixel(h*1440,parts?58.f:116.f));
    if(!parts){CHECK(id==hudGear-1);parts=1;}
    else{CHECK(id>=3);lastRing=id-3;parts=0;++hints;}
}
void logLine(const char*){}
uint32_t getGameVersion(){return layout::build;}
void* getGameImage(size_t* n){*n=size;return image;}
int hookInstall(HMODULE,void* addr,void* fn,void** out,const void* bytes,int len){
    CHECK(addr==image+layout::update && len==14 && !memcmp(bytes,addr,len));
    ++legacyCalls;
    if(legacyStub){*out=nullptr;return 0;}
    *out=reinterpret_cast<void*>(&nativeTick);
    dispatch=reinterpret_cast<Dispatch>(fn);
    return 1;
}
}
static vise_hud_fn display;
static vise_draw_api_v1 draw{};
static int slots[3]={-1,-1,-1};
static int directDraws;
static vise_status_t VISE_CALL regHud(void*,vise_hud_fn fn,void*,vise_handle_t* handle){
    CHECK(!display);display=fn;*handle={2,1};return VISE_OK;
}
static void simulateFrame(){
    frame();
    if(display){
        draw.viewport_width=1440*aspect;
        display(nullptr,&draw);
    }
}
#define frame simulateFrame
void home(){handler(VK_HOME,1,0,TRUE,FALSE,FALSE,FALSE);frame();}
void step(){
    dispatch(state,taskData);
    if(involved && session.mode==Mode::driving) CHECK(hudGear==gear+1 && state[0x1c]==0xf1);
    frame();
}
void startDrive(){
    CHECK(phase==0);
    home();step();CHECK(phase==1 && gear==1 && !(ctrl[5]&4));
    step();CHECK(phase==2 && gear==2 && session.mode==Mode::driving);
    CHECK(ctrl[5]==0x40);
}
static vise_status_t VISE_CALL regDrive(void* ctx,const vise_hook_desc_v1* desc,vise_handle_t* handle){
    CHECK(ctx==image && desc->size==sizeof(*desc) && !desc->flags && !desc->reserved);
    CHECK(desc->target_rva==layout::update && desc->expected_len==14);
    CHECK(!memcmp(desc->expected,image+layout::update,14) && desc->original && desc->detour);
    ++viseCalls;
    if(result!=VISE_OK) return result;
    *desc->original=reinterpret_cast<void*>(&nativeTick);
    dispatch=reinterpret_cast<Dispatch>(desc->detour);
    *handle={1,1};
    return VISE_OK;
}
int main(int argc,char**){
    CHECK(conflicting("auto_drive_key = HOME ; toggle") && conflicting("keybind.5=Home|none"));
    CHECK(!conflicting("# Home") && !conflicting("auto_drive_key=none"));
    image=static_cast<Byte*>(calloc(1,size));
    CHECK(image);
    for(auto& sig:layout::checks)memcpy(image+sig.offset,sig.bytes,14);
    CHECK(!layout::matches(image,size-1,layout::build));
    CHECK(!layout::matches(image,size,1234));
    for(auto& sig:layout::checks){
        image[sig.offset]^=1; CHECK(!install() && !handler); image[sig.offset]^=1;
    }
    enabled=false;CHECK(!install());enabled=true;
    vise_host_api_v1 api{};
    if(argc>1){
        legacyStub=true;
        CHECK(!install() && !handler && !dispatch && !listening && legacyCalls==1);
        vise_plugin_info_v1 info{};
        CHECK(vise_plugin_init(&api,&info)==VISE_ERR_ABI_MISMATCH);
        api.size=sizeof(api);api.abi_major=VISE_ABI_MAJOR;api.abi_minor=VISE_ABI_MINOR;
        CHECK(vise_plugin_init(&api,&info)==VISE_ERR_NOT_SUPPORTED);
        api.ctx=image;api.query_capability=queryHooks;api.register_hook=regDrive;
        CHECK(vise_plugin_init(&api,&info)==VISE_OK && info.name.len==strlen(info.name.data));
        CHECK(!install() && !handler && !dispatch && !listening);
        capability=1;
        CHECK(!install() && !handler && !dispatch && !listening);
        CHECK(viseCalls==4);
        result=VISE_ERR_NOT_SUPPORTED;
        CHECK(!install() && !handler && !dispatch && !listening && viseCalls==5);
        api.register_hud=regHud;
        draw.size=sizeof(draw);draw.viewport_height=1440;
        draw.create_canvas=[](void*,uint32_t w,uint32_t h)->uint32_t{
            CHECK((w==556 && h==232)||(w==116 && h==116));return w==556?1:2;
        };
        draw.destroy_canvas=[](void*,uint32_t slot){
            CHECK(slot==1 || slot==2);
            if(slots[slot]>=0)releaseTexture(slots[slot]);
            slots[slot]=-1;
        };
        draw.update_canvas=[](void*,uint32_t slot,const uint8_t* data,size_t bytes,uint32_t stride)->int32_t{
            CHECK(slot==1 || slot==2);
            int w=slot==1?556:116,h=slot==1?232:116;
            CHECK(bytes==size_t(w*h*4) && stride==uint32_t(w*4));
            if(slots[slot]>=0)releaseTexture(slots[slot]);
            slots[slot]=createTextureFromPixels(data,w,h);return 1;
        };
        draw.draw_canvas=[](void*,uint32_t slot,float x,float y,float w,float h,float r,float g,float b,float a)->int32_t{
            CHECK(slot==1 || slot==2); CHECK(r==1 && g==1 && b==1 && a==1);
            ++directDraws;
            drawImage(slots[slot],x/draw.viewport_width,y/1440,w/draw.viewport_width,h/1440,a);
            return 1;
        };
        result=VISE_OK;
    }
    CHECK(install() && handler && dispatch && listening && legacyCalls==1);
    puts(argc>1?"PASS: VISE stub regression, ABI, capability, refusal, native host registration":"PASS: standalone ViceHook registration");
    driverFor=getDriver;settingsFor=getSettings;nativeStop=releaseTask;
    auto veh=car,player=ped;
    memcpy(image+layout::localPlayer,&player,sizeof player);
    memcpy(taskData+0x10,&veh,sizeof veh);
    setId(car,7);setId(ped,9);
    handler(VK_END,1,0,0,0,0,0);handler(VK_HOME,1,0,0,1,0,0);
    handler(VK_HOME,1,0,0,0,1,0);handler(VK_HOME,1,0,0,0,0,1);
    frame();step();CHECK(phase==0 && !requests && !messages);
    allow=false;home();step();CHECK(!requests && messages==1);allow=true;
    home();home();step();CHECK(!requests);
    driver=foreign;home();step();CHECK(!requests);driver=ped;
    missing=true;step();CHECK(!requests);missing=false;
    session.since=GetTickCount64()-2000;step();CHECK(!requests && session.mode==Mode::idle);
    refuse=true;home();step();CHECK(!phase && session.mode==Mode::idle);refuse=false;
    startDrive();
    gear=0;handler(VK_HOME,2,0,0,0,1,0);frame();step();
    CHECK(phase==2 && gear==0);home();step();CHECK(!phase && ends==1);
    startDrive();forceEnd=true;step();forceEnd=false;
    CHECK(session.mode==Mode::idle && !phase);step();CHECK(!phase);
    startDrive();setId(car,33);step();CHECK(session.mode==Mode::idle && ends==1);
    home();step();CHECK(session.mode==Mode::idle && phase==2);
    phase=0;ctrl[5]=16;home();step();CHECK(ctrl[5]==16 && !phase);
    ctrl[5]=0;startDrive();ctrl[5]=4;step();CHECK(ctrl[5]==0x44 && session.mode==Mode::idle);
    ctrl[5]=0;phase=0;
    auto quiet=messages;
    int before=hints;
    startDrive();
    CHECK(hints==before+1 && !parts);
    aspect=21.f/9;frame();CHECK(hints==before+2);
    aspect=4.f/3;frame();CHECK(hints==before+3);
    aspect=16.f/9;
    simulated.left=true;frame();step();CHECK(gear==1);
    step();step();CHECK(gear==1);
    simulated.left=false;frame();simulated.left=true;frame();step();CHECK(gear==0);
    simulated.left=false;frame();simulated.left=true;frame();step();CHECK(gear==0);
    simulated={};frame();simulated.right=true;frame();step();CHECK(gear==1);
    simulated={};frame();simulated.right=true;frame();step();CHECK(gear==2);
    simulated={};frame();simulated.right=true;frame();step();CHECK(gear==2);
    simulated={};frame();simulated.radio=simulated.left=true;frame();step();CHECK(gear==2);
    simulated={};frame();simulated.wheel=simulated.left=true;frame();step();CHECK(gear==2);
    simulated.wheel=false;frame();step();CHECK(gear==2); // Tab released first
    simulated={};frame();simulated.left=true;frame();step();CHECK(gear==1);
    simulated={};frame();simulated.wheel=simulated.right=true;frame();step();CHECK(gear==1);
    simulated={};frame();simulated.right=true;frame();step();CHECK(gear==2);
    simulated={};frame();simulated.x=true;frame();step();CHECK(phase==2);
    CHECK(lastRing==0);
    controls.xSince=GetTickCount64()-300;frame();CHECK(lastRing==6);
    simulated.x=false;frame();CHECK(lastRing==0);
    simulated.x=true;frame();
    before=hints;
    controls.xSince=GetTickCount64()-601;frame();step();CHECK(!phase && ends==2);
    CHECK(hints==before && !parts);
    puts("PASS: upper-left two-line HUD, full opacity, key hold ring, live gear, 4:3 / 16:9 / 21:9, hide on exit");
    simulated={};
    for(const char* k="WASD";*k;++k){
        startDrive();
        handler(*k,1,0,0,0,0,0);
        if(*k!='W') frame();
        step();CHECK(!phase && session.mode==Mode::idle);
    }
    startDrive();simulated.move=true;frame();step();CHECK(!phase);
    simulated={};home();handler('S',1,0,0,0,0,0);frame();step();
    CHECK(!phase && session.mode==Mode::idle && messages==quiet);
    puts("PASS: both mouse buttons, limits, repeats, radio, WASD, X hold, silent start and stop");
    phase=0;ctrl[5]=0;cinema=true;
    auto blocked=blocks;before=hints;int calls=requests;
    home();step();CHECK(!phase && state[0x1c]==0xfd && session.mode==Mode::idle);
    phase=2;gear=1;home();step();
    CHECK(phase==2 && requests==calls && hints==before && blocks==blocked && gear==1);
    phase=0;cinema=false;home();step();cinema=true;frame();step();
    CHECK(phase==1 && session.mode==Mode::idle && state[0x1c]==0xfd);
    cinema=false;phase=0;startDrive();simulated.left=true;frame();
    CHECK(controls.shift==-1);
    blocked=blocks;before=hints;calls=requests;
    cinema=true;handler('W',1,0,0,0,0,0);
    AcquireSRWLockExclusive(&guard);home();ReleaseSRWLockExclusive(&guard);
    CHECK(yielding);dispatch(state,taskData);frame();step();
    CHECK(!yielding && !involved && !manual && !controls.shift && session.mode==Mode::idle);
    CHECK(gear==2 && phase==2 && state[0x1c]==0xfd && blocks==blocked && hints==before && requests==calls && ends==7);
    cinema=false;simulated={};step();CHECK(session.mode==Mode::idle && ends==7);
    puts("PASS: cinematic Home, native prompts, pending start, ownership transfer, contention, no input suppression");
    ctrl[5]=0;phase=0;startDrive();cleanup();if(display)display(nullptr,&draw);CHECK(created>=5 && created==released);step();CHECK(!(ctrl[5]&4) && ends==7);
    printf("PASS: dispatcher, Home, repeats, cancellation, speed 3, manual speed, native exit, owner changes, timeout, unload (%d ticks)\n",ticks);
    if(argc>1){
        CHECK(display && directDraws>0 && directDraws==2*hints);
        draw.size=offsetof(vise_draw_api_v1,create_canvas);
        display(nullptr,&draw);CHECK(hud::drawResult==-2);
        driveHints(3,0);CHECK(!hud::direct);hud::clear();CHECK(created==released);
        puts("PASS: VISE HUD callback, original pixels, missing canvas fallback, cleanup");
        vise_plugin_shutdown(&api);CHECK(!viseHost && !listening && !involved);}
    free(image);
    return 0;
}
