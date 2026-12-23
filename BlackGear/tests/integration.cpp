#define OFFLINE
#include "../src/plugin.cpp"
#undef NDEBUG
#include <assert.h>

namespace {
struct Property { bool present; U value; };
struct Rider { U identity; bool male; U enteringCar, current, bag, slot; };
U version=1794606036u;
L missing, currentNative, args[8], result[2], vehicles[4], bagModels[4];
Rider actors[2];
Property state[4][2];
U observedKit=0x8BCE06CA;
int count,writes,removals,observations,failures;
U active,partner;
void setup(){
    active=1;partner=2;writes=removals=observations=failures=0;
    actors[0]={Jason,true,0,0,0,0};
    actors[1]={Lucia,false,0,0,0,0};
    vehicles[1]=0x10D323D555AC74DBULL; // Sanchez
    vehicles[2]=0xABC6A0AF403D7B74ULL; // Zombie Bobber
    vehicles[3]=0x1234;
    memset(state,0,sizeof state);
}
L* entity(U id){result[0]=id;result[1]=id?0x1234567800000000ULL+id:0;return result;}
L* number(L n){result[0]=n;result[1]=0;return result;}
}
extern "C" void nativeInit(L id){ currentNative=id;count=0;memset(args,0,sizeof args); }
extern "C" void nativePush64(L v){assert(count<8);args[count++]=v;}
extern "C" BOOL nativeExists(L id){return id!=missing;}
extern "C" U getGameVersion(){return version;}
extern "C" void logLine(const char* s){if(strstr(s,"(observed)")){
    char expected[20];
    snprintf(expected,sizeof expected,"kit=%08X",observedKit);
    assert(strstr(s,expected)); ++observations;
}}
extern "C" L* nativeCall(){
    L id=currentNative;
    U a=(U)args[0];
    if(id==playerIndex){assert(!count);return number(7);}
    if(id==playerHash){assert(count==1 && a==7);return number(actors[active-1].identity);}
    if(id==playerPed){assert(!count);return entity(active);}
    if(id==partnerActive){assert(!count);return number(partner!=0);}
    if(id==partnerPed){assert(!count && partner);return entity(partner);}
    if(id==partnerHash){assert(!count && partner);return number(actors[partner-1].identity);}
    if(id==registeredInt){assert(count==2 && args[1]==3);return number(1);}
    if(id==kitHash){
        Entity e=*reinterpret_cast<Entity*>(args[0]);
        assert(count==1 && e.a>=21 && e.a<=23 && e.b==0x1234567800000000ULL+e.a);
        return number(observedKit);
    }
    assert(count>=2 && a && args[1]==0x1234567800000000ULL+a);
    if(id==exists) return number(1);
    if(id==dead){assert(count==3);return number(0);}
    if(id==isVehicle) return number(a>=11 && a<=13);
    if(id==isObject) return number(a>=21 && a<=23);
    if(id==getModel) return number(a>=21?bagModels[a-20]:vehicles[a-10]);
    if(id==itemHash||id==getTint){assert(a>=21 && a<=23);return number(0);}
    if(a<=2){
        const auto &r=actors[a-1];
        if(id==isMale)return number(r.male);
        assert(count==3);
        if(id==attachment) return entity(r.bag && args[2]==slots[r.slot]?20+r.bag:0);
        assert((id==entering||id==usingVehicle) && args[2]==1);
        U v=id==entering?r.enteringCar:r.current;
        return entity(v?10+v:0);
    }
    assert(a>=11 && a<=13 && (args[2]==maleKey||args[2]==femaleKey));
    auto& p=state[a-10][args[2]==maleKey];
    if(id==hasInt){assert(count==3);return number(p.present);}
    if(id==readInt){assert(count==3 && p.present);return number(p.value);}
    if(id==removeInt){assert(count==3);p={};++removals;return number(1);}
    assert(id==writeInt && count==4);
    ++writes;
    if(failures){--failures;return number(0);}
    p={true,(U)args[3]};return number(1);
}

int main(){
    Game game{}; Engine engine{};
    version=0;assert(!ready(game));version=1794606036u;
    for(L n:required){missing=n;assert(!ready(game));}
    missing=getTint;assert(ready(game)&&!game.observe);
    missing=0;assert(ready(game)&&game.observe);
    setup();
    state[1][1]={true,0xEA67792D};
    actors[0].enteringCar=actors[1].enteringCar=1;
    frame(game,engine);
    assert(writes==2 && state[1][1].value==0xDC20DCA0 && state[1][0].value==0x431EBB22);
    actors[0].enteringCar=actors[1].enteringCar=0;
    actors[0].current=actors[1].current=1;
    active=2;partner=1;
    for(int i=0;i<120;i++)frame(game,engine);
    assert(writes==2);
    actors[0].current=actors[1].current=0;
    frame(game,engine);
    assert(state[1][1].value==0xEA67792D && removals==1 && !state[1][0].present);
    setup();
    actors[0].enteringCar=2;
    frame(game,engine);assert(state[2][1].value==0x28C5D58E);
    actors[0].enteringCar=0;
    frame(game,engine);assert(removals==1);
    actors[1].current=2;
    frame(game,engine);assert(state[2][0].value==0xA1730F3C);
    state[2][0]={true,1234};
    frame(game,engine);
    partner=0;
    frame(game,engine);assert(state[2][0].value==1234 && writes==2);
    setup();actors[0].current=3;actors[1].current=1;actors[1].identity=123;
    frame(game,engine);assert(!writes);
    actors[0].identity=8;actors[0].current=1;
    frame(game,engine);assert(!writes);
    setup();actors[0].current=2;failures=8;
    for(int i=0;i<20;i++) frame(game,engine);
    assert(writes==3);
    active=0;frame(game,engine);assert(!removals);
    setup();
    bagModels[1]=duffleA;bagModels[2]=duffleB;bagModels[3]=0x57147A01FDD70491ULL;
    actors[0].bag=1;actors[1].bag=2;
    for(int i=0;i<20;i++)frame(game,engine);
    assert(observations==2);
    actors[1].slot=1;actors[0].bag=3;frame(game,engine);
    assert(observations==3 && !writes);
    // Existing blue/grey bags remain untouched through every carry slot.
    U variants[]={0xDDDB48F9,0x8946555A,0x8BCE06CA};
    actors[1].bag=0;
    for(U kit:variants){
        observedKit=kit;
        actors[0].bag=1;
        U order[]={1,0,2};
        for(U slot:order){
            actors[0].slot=slot;
            frame(game,engine);
        }
    }
    assert(observations==12 && !writes && !removals);
    setup();
    int passes=0;
    for(auto m:models){
        vehicles[1]=m.hash;
        for(int round=0;round<20;round++){
            actors[0].current=actors[1].current=1;
            frame(game,engine);
            if(m.hash==0x6034E585C058FD02ULL){
                assert(!state[1][0].present && !state[1][1].present);
            }else{
                const U j=m.kind==Kind::Half?0x28C5D58E:m.kind==Kind::OffRoad?0xDC20DCA0:
                    m.kind==Kind::Skate?0xBDBCCAD3:0x79485834;
                const U l=m.kind==Kind::Half?0xA1730F3C:m.kind==Kind::Skate?0xA2CEE74C:0x431EBB22;
                assert(state[1][0].value==l && state[1][1].value==j);
            }
            actors[0].current=actors[1].current=0;
            frame(game,engine);
            assert(!state[1][0].present && !state[1][1].present);
            passes++;
        }
    }
    assert(helmet(Kind::Half,true,0x247B4D11)==0x247B4D11);
    setup(); actors[0].current=actors[1].current=1;
    state[1][0]={true,0};
    frame(runtime,controller);
    assert(writes==2);
    cleanup();cleanup();
    assert(!state[1][1].present && state[1][0].present && !state[1][0].value);
    assert(removals==1 && writes==3);
    setup(); actors[0].male=false;actors[0].current=1;actors[1].current=2;
    frame(runtime,controller);assert(writes==2 && state[1][0].value==0x431EBB22 && state[2][0].value==0xA1730F3C);
    actors[0].current=2;frame(runtime,controller);
    assert(writes==2 && removals==1 && !state[1][0].present);
    cleanup();assert(removals==2);
    printf("PASS: %d simulated two-rider trips, switching, overrides, cancellation, errors, bag filters\n",passes);
}
