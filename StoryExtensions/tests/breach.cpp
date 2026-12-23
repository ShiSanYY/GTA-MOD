// SPDX-License-Identifier: GPL-3.0-or-later
#include "flow.hpp"
#include <cstdlib>
using namespace breach;
#define CHECK(x) do{if(!(x)){printf("FAIL %s:%d %s\n",__FILE__,__LINE__,#x);std::exit(1);}}while(0)
static constexpr Q id=0x5544332211223344ULL;
static constexpr U key=0x3CB08584;
struct Mock:Game {
    vise_host_api_v1 v{};
    State d{id,0x10000000,Locks,{},false};
    bool mission{},foreign{},done{},refuse{},open{},hit{},running{},ready=true,cut{},car{},death{},lost{},wrong{},shell{},playerInside{},existing{},fail{},missing{},noMap{};
    U now=100,hero=0x072b3ff4,sets{},groups{},jobs{},pins{},writes{},clears{},unsub{},labels{},actions{};
    float y=0;
    bool collisionOnly{},raised{},recess{},partition{},leafInside{},thirdRoom{};
    Mock(){
        api=&v;v.ctx=this;v.invoke_native=dispatch;
    }
    static vise_status_t dispatch(void* arg,Q hash,vise_native_ctx_v1* c){
        return static_cast<Mock*>(arg)->answer(hash,c);
    }
    bool freeRoam()const{return !mission;}
    State inspect(Q hash)const{CHECK(hash==id);return d;}
    U scriptKey(Q hash){CHECK(hash==id);return noMap?0:key;}
    bool replace(Q hash,Addr p,Layer from,Layer to){
        CHECK(hash==id&&p==d.object&&from==d.slot);
        if(to.mask){++writes;CHECK(done);CHECK(!d.script);}
        else ++clears;
        d.slot=to;d.flags=to.mask?to.value:Locks;return true;
    }
    vise_status_t answer(Q f,vise_native_ctx_v1 *c){
        auto a=c->args;auto out=c->returns;
        auto vec=[&](float x,float y,float z){out[0]=pair(x,y);out[1]=bits(z);};
        switch(f){
        case N::MISC::GET_GAME_TIMER:out[0]=now;break;
        case N::CAMERA::IS_SCREEN_FADED_IN:case N::CAMERA::IS_GAMEPLAY_CAM_RENDERING:
        case N::ENTITY::DOES_ENTITY_EXIST:case N::PLAYER::IS_PLAYER_PLAYING:
        case N::OBJECT::_IS_PROP_A_DOOR:case N::INTERIOR::IS_VALID_INTERIOR:out[0]=1;break;
        case N::ANIMSCENE::_IS_CUTSCENE_PLAYING:out[0]=cut;break;
        case N::ENTITY::IS_ENTITY_DEAD:out[0]=death;break;
        case N::CAMERA::IS_CINEMATIC_CAM_RENDERING:case N::CLOCK::_IS_CLOCK_PAUSED:
        case N::STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS:
        case N::PED::IS_PED_RAGDOLL:case N::PED::IS_PED_SWIMMING:case N::PED::IS_PED_FALLING:
        case N::PED::IS_PED_CLIMBING:case N::PED::IS_PED_JUMPING:break;
        case N::PED::IS_PED_ON_FOOT:out[0]=!car;break;
        case N::PLAYER::GET_PLAYER_INDEX:out[0]=2;break;
        case N::PLAYER::_GET_PLAYER_CHARACTER_HASH:out[0]=hero;break;
        case N::PLAYER::PLAYER_PED_ID:out[0]=11;out[1]=12;break;
        case N::INTERIOR::GET_INTERIOR_FROM_ENTITY:out[0]=(a[0]==11?playerInside:leafInside)?29:0;break;
        case N::ENTITY::GET_ENTITY_COORDS:vec(0,a[0]==11?y:1.5f,2);break;
        case N::ENTITY::GET_ENTITY_FORWARD_VECTOR:vec(0,1,0);break;
        case N::ITEMSETS::CREATE_ITEMSET:++sets;out[0]=7;break;
        case N::ENTITY::_GET_ENTITIES_NEAR_POINT:CHECK(a[4]==3&&a[3]==7);if(fail)return VISE_ERR_UNAVAILABLE;break;
        case N::ITEMSETS::GET_ITEMSET_SIZE:out[0]=1;break;
        case N::ITEMSETS::GET_INDEXED_ITEM_IN_ITEMSET:out[0]=9;break;
        case N::MISC::_GET_OBJECT_FROM_INDEXED_ITEM:CHECK(a[0]==9);out[0]=31;out[1]=32;break;
        case N::ITEMSETS::DESTROY_ITEMSET:CHECK(sets==1);--sets;break;
        case N::OBJECT::_GET_DOOR_FROM_ENTITY:out[0]=lost?0:id;break;
        case N::OBJECT::_GET_DOOR_FROM_HASH:CHECK(a[0]==key);out[0]=wrong?0:id;break;
        case N::OBJECT::_IS_BREACHABLE_DOOR:out[0]=existing;break;
        case N::OBJECT::_IS_DOOR_OPEN:CHECK(a[0]==id);out[0]=open;break;
        case N::ENTITY::IS_ENTITY_A_MISSION_ENTITY:out[0]=foreign;break;
        case N::INTERIOR::GET_INTERIOR_AT_COORDS:
        case N::INTERIOR::GET_INTERIOR_FROM_COLLISION:
            CHECK(c->arg_count==2);
            if(shell||(collisionOnly&&f==N::INTERIOR::GET_INTERIOR_AT_COORDS)||
               (raised&&a[1]<bits(2.5f)))break;
            out[0]=partition||(a[0]>>32)>bits(recess?3.0f:1.5f)?29:(thirdRoom?57:0);break;
        case N::INTERIOR::IS_INTERIOR_READY:out[0]=ready;break;
        case N::INTERIOR::PIN_INTERIOR_IN_MEMORY:CHECK(a[0]==29);pins++;break;
        case N::INTERIOR::UNPIN_INTERIOR:CHECK(pins==1);--pins;break;
        case N::PLAYER::_REGISTER_INTERACTION_GROUP:
            CHECK(c->arg_count==12&&a[0]==0xAF7C55A7&&a[3]==31&&a[4]==32&&a[7]==1);
            out[0]=401;groups++;break;
        case N::PLAYER::_IS_INTERACTION_GROUP_VALID:CHECK(a[0]==401);out[0]=groups;break;
        case N::PLAYER::_SET_PLAYER_ACTION_POINT_APPEARANCE:case N::PLAYER::_ADD_INTERACTION_GROUP_FLAG:break;
        case N::PLAYER::_ADD_INTERACTION_OPTION:CHECK(a[0]==401&&a[1]==0xC808C9D9);out[0]=missing?0:503;break;
        case N::PLAYER::_SET_PLAYER_ACTION_PROMPT_LABEL:CHECK(a[0]==503&&a[1]==0xFC97A913);++labels;break;
        case N::PLAYER::_ADD_INTERACTION_OPTION_FLAG:CHECK(a[0]==503);++actions;break;
        case N::PLAYER::_UNREGISTER_INTERACTION_GROUP:CHECK(a[0]==401&&groups==1);groups--;unsub++;break;
        case N::PLAYER::IS_PLAYER_CONTROL_ON:case N::PLAYER::_GET_HAS_INTERACTION_BEEN_COMPLETED:
            CHECK(a[0]==503);out[0]=done;break;
        case N::OBJECT::_GET_DOOR_ENTITY_FLAG:CHECK(a[0]==id&&a[1]==1);out[0]=hit;break;
        case N::PED::_IS_PED_DOING_FORCED_ENTRY:out[0]=running;break;
        case N::TASK::GET_SCRIPT_TASK_STATUS:CHECK(a[2]==33);out[0]=running?1:8;break;
        case N::TASK::_BREACH_DOOR:CHECK(c->arg_count==4&&a[0]==11&&a[1]==12&&a[2]==key&&a[3]==1);
            CHECK(d.locked()&&groups==0&&done);out[0]=!refuse;++jobs;break;
        default:CHECK(false);
        }
        return VISE_OK;
    }
    Session<Mock> s{*this};
    void tick(U ms=40){now+=ms;s.step();CHECK(!sets);if(fault)s.shutdown("failed");}
    void approach(){tick();CHECK(groups==1&&s.phase==Phase::Ready&&labels==1&&actions==4&&!writes);}
    void ask(){approach();done=true;tick();CHECK(jobs==1&&d.locked()&&s.phase==Phase::Kicking);}
    void enter(){ask();running=true;tick();CHECK(d.locked());hit=true;tick();open=true;tick();CHECK(s.hasGrants()&&!d.locked()&&jobs==1);}
    void clean(){s.shutdown("end");CHECK(!groups&&!sets&&!pins&&!d.slot.mask&&!s.hasGrants());}
};
int main(){
    {Mock m;m.approach();for(int i=0;i<500;++i)m.tick();CHECK(m.jobs==0&&m.writes==0&&m.groups==1);m.clean();}
    puts("PASS proximity cannot open a door; no repeated prompts");
    for(int i=0;i<12;++i){
        Mock m;
        switch(i){
        case 0:m.d.flags=0;break;case 1:m.mission=true;break;case 2:m.foreign=true;break;
        case 3:m.shell=true;break;case 4:m.d.script=true;break;case 5:m.wrong=true;break;
        case 6:m.existing=true;m.d.flags=1;break;case 7:m.d.slot={1,1};break;
        case 8:m.open=true;break;case 9:m.car=true;break;case 10:m.noMap=true;break;case 11:m.hero=7;break;
        }
        m.done=true;m.tick();CHECK(!m.writes&&!m.jobs&&!m.groups);
    }
    puts("PASS 12 exclusions (including original, mission, wrong mapping and facade)");
    {Mock m;m.collisionOnly=true;m.enter();m.clean();}
    {Mock m;m.raised=true;m.enter();m.clean();}
    {Mock m;m.recess=true;m.enter();m.clean();}
    {Mock m;m.partition=m.playerInside=m.leafInside=true;m.enter();m.clean();}
    {Mock m;m.partition=m.playerInside=true;m.tick();CHECK(!m.groups&&!m.writes);}
    {Mock m;m.leafInside=m.shell=true;m.tick();CHECK(!m.groups&&!m.writes);}
    {Mock m;m.thirdRoom=true;m.tick();CHECK(!m.groups&&!m.writes);}
    {Mock m;m.collisionOnly=true;m.approach();m.done=m.shell=true;m.tick();CHECK(!m.jobs&&!m.writes);m.clean();}
    puts("PASS collision, height, recess, confirmed partition and rejection of ambiguous or stale interior");
    {Mock m;m.fail=true;m.tick();CHECK(m.fault&&!m.writes);m.clean();}
    {Mock m;m.missing=true;m.tick();CHECK(m.unsub==1);m.clean();}
    {Mock m;m.ready=false;m.tick();CHECK(m.pins==1&&!m.groups);m.tick(4100);m.clean();}
    {Mock m;m.ready=false;m.tick();m.ready=true;m.tick();CHECK(m.groups==1);m.clean();}
    {Mock m;m.approach();m.shell=true;m.done=true;m.tick();CHECK(!m.jobs&&!m.writes);m.clean();}
    {Mock m;m.approach();m.y=-3;m.done=true;m.tick();CHECK(!m.jobs);m.clean();}
    puts("PASS scan error, option failure, delayed streaming, changed interior and distance");
    {Mock m;m.approach();m.done=true;m.refuse=true;m.tick();CHECK(m.jobs==1&&m.clears==1&&m.d.locked());m.clean();}
    {Mock m;m.ask();m.tick(3000);CHECK(m.clears==1);m.clean();}
    {Mock m;m.ask();m.hit=true;m.open=true;m.tick();CHECK(m.d.locked());m.clean();}
    {Mock m;m.ask();m.running=true;m.tick();m.running=false;m.tick();CHECK(m.clears==1);m.clean();}
    {Mock m;m.ask();m.running=true;m.hit=true;m.tick();m.tick(2000);CHECK(m.d.locked()&&m.clears==1);m.clean();}
    puts("PASS refusal, no start, unrelated opening, cancellation, unconfirmed passage");
    {Mock m;m.ask();m.running=true;m.tick();m.running=false;m.hit=true;m.tick();CHECK(m.writes==1&&m.d.locked());m.clean();}
    for(int i=0;i<4;++i){
        Mock m;m.ask();m.running=m.hit=true;m.tick();CHECK(m.s.phase==Phase::Through);
        m.open=true;
        switch(i){
        case 0:m.running=false;m.open=false;break;case 1:m.ready=false;break;
        case 2:m.car=true;break;case 3:m.y=-5;break;
        }
        m.tick();CHECK(!m.s.hasGrants()&&m.d.locked()&&m.clears==1);m.clean();
    }
    puts("PASS late hit, interrupted impact, missing interior, vehicle and distance before passage");
    for(int i=0;i<9;++i){
        Mock m;m.ask();
        switch(i){
        case 0:m.hero=0xD058819F;break;case 1:m.death=true;break;case 2:m.mission=true;break;
        case 3:m.cut=true;break;case 4:m.lost=true;break;case 5:m.car=true;break;
        case 6:m.y=30;break;case 7:m.d.script=true;break;case 8:m.now=0;break;
        }
        m.tick(1);CHECK(m.clears==1&&m.d.locked());m.clean();
    }
    puts("PASS 9 interruptions including death, reload, takeover, character switch and teleport");
    {Mock m;m.ask();m.d.slot={2,2};m.tick();CHECK(m.clears==0&&m.d.slot.mask==2);}
    {Mock m;m.ask();m.d.object++;m.tick();CHECK(m.clears==0);}
    {Mock m;m.enter();m.clean();CHECK(m.d.locked()&&m.clears==1);}
    {Mock m;m.hero=0xD058819F;m.enter();m.playerInside=true;m.running=false;
        for(int i=0;i<5;i++){m.y+=8;m.tick(500);}CHECK(!m.d.locked());
        m.playerInside=false;m.tick(500);CHECK(m.d.locked()&&m.clears==1);m.clean();}
    puts("PASS ownership, recycled door, both protagonists, inside retention and unload");
    {Mock m;
        struct Entry{U key,pad;Q value;Addr next;} row{key,0,id,0};
        Addr buckets[7]{};buckets[key%7]=(Addr)&row;
        struct Table{Addr buckets;U count;} table{(Addr)buckets,7};
        m.base=(Addr)&table-0x7c22890;
        CHECK(m.Game::scriptKey(id)==key);m.wrong=true;CHECK(m.Game::scriptKey(id)==0);
        row.next=(Addr)&row;CHECK(m.Game::scriptKey(id)==0);
    }
    puts("PASS 64-bit door to 32-bit task key round trip and cyclic index rejection");
}
