static unsigned char fakeImage[duffle::infoRva+160];
static duffle::Handler intercepted, fill;
static int watched;
static L received[8];
static int countCreated;
static void fakeCreate(duffle::Call* c){
    memcpy(received,c->args,sizeof received);
    c->out[0]=0x5632871256345566ULL;
    ++countCreated;
}
static void fakeInfo(duffle::Call* c){
    U* out=reinterpret_cast<U*>(c->args[1]);
    out[1]=0x5E6761A0;
    out[6]=duffle::kitFor(U(c->args[0]));
    c->out[0]=1;
}
extern "C" void* getGameImage(size_t* size){*size=sizeof fakeImage;return fakeImage;}
extern "C" BOOL nativeWatch(L,Watch fn){
    assert(fn==duffle::watch); ++watched; return TRUE;
}
extern "C" int hookInstall(HMODULE,void* target,void* detour,void** prev,const void* signature,int n){
    assert(n==16);
    if(memcmp(target,signature,n)!=0)return 0;
    bool kit=target==fakeImage+duffle::createRva;
    assert(kit || target==fakeImage+duffle::infoRva);
    *prev=reinterpret_cast<void*>(kit?fakeCreate:fakeInfo);
    (kit?intercepted:fill)=reinterpret_cast<duffle::Handler>(detour);
    return 1;
}
static constexpr L xy=0xc234210041341100ULL, height=0x40311200;
static void requestBag(L model=duffleA){
    L a[2]={model,0};
    duffle::watch(duffle::request,a,2,nullptr);
}
static void queryPosition(Entity ped){
    L a[3]={ped.a,ped.b,0},out[2]={xy,height};
    duffle::watch(duffle::coords,a,3,out);
}
static void checkBag(U from,U want,L at=xy,int argc=8,L flags=1,int retc=1){
    L a[8]={from,at,height,0,0,flags,0,0x3114513},copy[8],out=0;
    memcpy(copy,a,sizeof a);
    duffle::Call call{a,&out,argc,retc};
    int prior=countCreated;
    intercepted(&call);
    assert(out==0x5632871256345566ULL && countCreated==prior+1);
    assert(memcmp(copy,a,sizeof a)==0 && received[0]==want);
    assert(memcmp(copy+1,received+1,sizeof(L)*7)==0);
}
static void beginBag(Entity ped,bool scanFirst=true,bool newBag=true){
    L a[]={ped.a,ped.b,20},yes=1;
    if(scanFirst) duffle::watch(duffle::scan,a,3,nullptr);
    if(newBag) duffle::watch(duffle::isPed,a,2,&yes);
}
static void valid(U item){
    L a[]={item,0},yes=1;
    duffle::watch(duffle::validKey,a,2,&yes);
}
static U readBag(U item,U* result){
    L a[]={item,reinterpret_cast<L>(result),0};
    memset(result,0x61,40);
    duffle::Call c{a,a,3,4}; // VM may reuse argument storage
    fill(&c);
    assert(a[0]==1 && result[1]==0x5E6761A0);
    for(int i=0;i<10;i++)if(i!=1 && i!=6)assert(result[i]==0x61616161);
    return result[6];
}
static U lookupPair(U item){
    U a[10],b[10];
    valid(item);
    assert(readBag(item,a)==duffle::kitFor(item));
    U result=readBag(item,b);
    valid(item); valid(item);
    assert(readBag(item,a)==duffle::kitFor(item));
    return result;
}
static DWORD WINAPI isolatedWorker(void*){
    checkBag(0xDDDB48F9,0xDDDB48F9);
    return 0;
}
static void testDuffels(){
    using namespace duffle;
    auto ptr=fakeImage+createRva, ptr2=fakeImage+infoRva;
    assert(!start(nullptr));
    memcpy(ptr+121,&create,sizeof create);
    memcpy(ptr,expected,sizeof expected);
    assert(!start(nullptr));
    memcpy(ptr2+77,&info,sizeof info);
    memcpy(ptr2,infoExpected,sizeof infoExpected);
    missing=request;assert(!start(nullptr));missing=0;
    watched=0;assert(start(nullptr) && watched==5);
    Actor j{{137,22},Jason,true,{},0},l{{590,11},Lucia,false,{},0};
    Entity npc{137,23};
    Actor players[]={j,l};
    for(auto player:players){
        publish(player);
        for(unsigned i=0;i<15;i++){
            U item=items[i], normal=kits[i];
            beginBag(player.ped);
            U kit=lookupPair(item);
            assert(kit==black); // before REQUEST_MODEL or creation
            requestBag();queryPosition(player.ped);checkBag(kit,black);
            checkBag(normal,normal);
            beginBag(npc);assert(lookupPair(item)==normal);
            requestBag();queryPosition(npc);checkBag(normal,normal);
            beginBag(player.ped,true,false); // reused prop, no new-owner check
            assert(lookupPair(item)==normal);requestBag();queryPosition(player.ped);
            checkBag(normal,normal);
            beginBag(player.ped,false);
            assert(lookupPair(item)==normal);
            requestBag();queryPosition(player.ped);checkBag(normal,black,xy,8,1,4);
        }
    }
    assert(early==28 && fallback==28);
    publish(j);
    U normal=0xDDDB48F9,item=0x970D49AE;
    beginBag(l.ped);assert(lookupPair(item)==normal); // inactive partner
    requestBag();queryPosition(l.ped);checkBag(normal,normal);
    // A handoff, pickup or simple prop spawn cannot authorize a recolor.
    requestBag();queryPosition(j.ped);checkBag(normal,normal);
    beginBag(j.ped);next.stamp-=100;assert(lookupPair(item)==normal);
    beginBag(j.ped);publish(l);assert(lookupPair(item)==normal);publish(j);
    U a[10],b[10];
    beginBag(j.ped);valid(item);readBag(item,a);assert(readBag(item,a)==normal);
    beginBag(j.ped);valid(item);readBag(item,a);assert(readBag(items[1],b)==kits[1]);
    beginBag(j.ped);assert(lookupPair(0x1234)==0);
    auto prepare=[&](L model=duffleA){
        beginBag(j.ped,false);assert(lookupPair(item)==normal);requestBag(model);queryPosition(j.ped);
    };
    prepare(duffleB);checkBag(normal,normal);
    prepare();queryPosition(npc);checkBag(normal,normal);
    prepare();checkBag(normal,normal,xy+1);
    prepare();checkBag(normal,normal,xy,7);
    prepare();checkBag(normal,normal,xy,8,0);
    prepare();checkBag(0x16C71334,0x16C71334);
    prepare();next.stamp-=50;checkBag(normal,normal);
    prepare();roster.stamp-=250;checkBag(normal,normal);publish(j);
    prepare();
    HANDLE worker=CreateThread(nullptr,0,isolatedWorker,nullptr,0,nullptr);
    assert(worker && WaitForSingleObject(worker,3000)==WAIT_OBJECT_0);
    CloseHandle(worker);
    publish({});checkBag(normal,normal);
    assert(early==28 && fallback==28);
    report();
    puts("PASS: both playable roles, all 15 kits before model request, guarded creation, reuse/NPC/partner exclusions, stale/foreign worker, original item fields and task results");
}
