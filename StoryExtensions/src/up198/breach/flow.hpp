// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "engine.hpp"
namespace breach {
enum class Phase { Idle, Ready, Kicking, Through };
struct Target {
    Handle entity{};Q id{};Addr address{};U script{},inside{};Pos origin{};
    Layer owned{};
};
struct Player { Handle ped{};Pos pos{};U hero{},interior{};};
template<typename Host> struct Session{
    Host& g; Phase phase{}; Target door{}; Player player{};
    U group{},option{},pin{},next{},start{},last{},lastDiag{};
    bool sawAction{},initialFlag{},hasClock{};
    struct Grant{Target leaf; U pin;};
    Grant grants[12]{};
    bool hasGrants() const {for(auto& a:grants)if(a.leaf.id)return true;return false;}
    bool full() const {for(auto& a:grants)if(!a.leaf.id)return false;return true;}
    void expire(bool all=false){
        for(auto& a:grants){
            const auto& t=a.leaf;
            if(!t.id)continue;
            auto s=g.inspect(t.id);
            bool own=s.object==t.address&&s.slot==t.owned;
            if(!all&&own&&!s.script&&(player.interior==t.inside||player.pos.dist2(t.origin)<=900.f))continue;
            if(own&&!g.replace(t.id,t.address,t.owned,{})){
                g.log("未能释放已通过门的本地门锁层",t.id);g.fault=true;
            }
            if(a.pin)g.call(N::INTERIOR::UNPIN_INTERIOR,{a.pin},true);
            g.log("释放已通过门的记录",t.id);
            a={};
        }
    }
    void shutdown(const char* why){reset(why);expire(true);}
    Pos lastPos{};
    Result n(Q id,std::initializer_list<Q> args={}){return g.call(id,args);}
    bool exists(Handle h){return h&&n(N::ENTITY::DOES_ENTITY_EXIST,{h.a,h.b}).yes();}
    Pos point(Handle h){return n(N::ENTITY::GET_ENTITY_COORDS,{h.a,h.b,1}).pos();}
    void note(const char* what,Q id,U detail=0){
        if(!lastDiag||U(last-lastDiag)>3500){g.log(what,id,detail);lastDiag=last?last:1;}
    }
    void hide(){
        if(group&&group!=~0u&&g.call(N::PLAYER::_IS_INTERACTION_GROUP_VALID,{group},true).yes())
            g.call(N::PLAYER::_UNREGISTER_INTERACTION_GROUP,{group},true);
        group=option=0;
    }
    void reset(const char* reason){
        hide();
        if(door.owned.mask){
            auto s=g.inspect(door.id);
            if(s.object==door.address && s.slot==door.owned){
                if(!g.replace(door.id,door.address,door.owned,{})){
                    g.log("恢复失败，请退出测试游戏",door.id);g.fault=true;
                }
            }else g.log("门已卸载或控制层已更换，跳过清除",door.id);
        }
        if(pin)g.call(N::INTERIOR::UNPIN_INTERIOR,{pin},true);
        if(phase!=Phase::Idle)g.log(reason,door.id);
        phase=Phase::Idle;door={};pin=0;sawAction=initialFlag=false;next=last+450;
    }
    bool sample(Player& p){
        if(!n(N::CAMERA::IS_SCREEN_FADED_IN).yes()||n(N::ANIMSCENE::_IS_CUTSCENE_PLAYING).yes()
           ||n(N::STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS).yes()||!g.freeRoam())return false;
        U id=n(N::PLAYER::GET_PLAYER_INDEX).word();
        if(!n(N::PLAYER::IS_PLAYER_PLAYING,{id}).yes())return false;
        p.hero=n(N::PLAYER::_GET_PLAYER_CHARACTER_HASH,{id}).word();
        if(p.hero!=0x072B3FF4&&p.hero!=0xD058819F)return false;
        p.ped=n(N::PLAYER::PLAYER_PED_ID).handle();auto [a,b]=p.ped;
        if(!exists(p.ped)||n(N::ENTITY::IS_ENTITY_DEAD,{a,b}).yes())return false;
        p.pos=point(p.ped);p.interior=n(N::INTERIOR::GET_INTERIOR_FROM_ENTITY,{a,b}).word();
        return p.pos.valid()&&!g.fault;
    }
    bool walking(){
        auto [a,b]=player.ped;
        return n(N::PED::IS_PED_ON_FOOT,{a,b}).yes()&&!n(N::PED::IS_PED_RAGDOLL,{a,b}).yes()
           &&!n(N::PED::IS_PED_FALLING,{a,b}).yes()&&!n(N::PED::IS_PED_SWIMMING,{a,b}).yes()
           &&!n(N::PED::IS_PED_CLIMBING,{a,b}).yes()&&!n(N::PED::IS_PED_JUMPING,{a,b}).yes();
    }
    bool facing(Pos p){
        auto [a,b]=player.ped;
        auto f=n(N::ENTITY::GET_ENTITY_FORWARD_VECTOR,{a,b}).pos();
        float dx=p.x-player.pos.x,dy=p.y-player.pos.y;
        float length=std::sqrt(dx*dx+dy*dy);
        return f.valid() && length<=2.25f && std::fabs(p.z-player.pos.z)<1.8f &&
            (length<0.40f||f.x*dx+f.y*dy>0.20f*length);
    }
    // Only accept an actual game interior immediately beyond this leaf.
    // No global uncap and no interior selection by nearest proxy centre.
    U behind(Handle h,Pos p,Q id){
        Pos f=n(N::ENTITY::GET_ENTITY_FORWARD_VECTOR,{h.a,h.b}).pos();
        float l=std::sqrt(f.x*f.x+f.y*f.y);
        if(!f.valid()||l<0.6f)return 0;
        f.x/=l;f.y/=l;
        float x=p.x-player.pos.x,y=p.y-player.pos.y;
        if(x*f.x+y*f.y<0){f.x=-f.x;f.y=-f.y;}
        float along=x*f.y-y*f.x;
        float shift=along>0?-0.48f:0.48f;
        auto valid=[&](U i){return i&&i!=~0u&&n(N::INTERIOR::IS_VALID_INTERIOR,{i}).yes();};
        U leaf=n(N::INTERIOR::GET_INTERIOR_FROM_ENTITY,{h.a,h.b}).word();
        if(!valid(leaf))leaf=0;
        // A door origin can be the hinge, at floor level or on a step.
        // Confirm both sides on the same line. Never accept a nearby room
        // merely because the door entity belongs to it.
        for(bool collision:{false,true})for(float dz:{0.f,0.72f}){
            for(float offset:{shift,0.f,-shift}){
                float cx=p.x+offset*f.y,cy=p.y-offset*f.x;
                auto at=[&](float t){
                    Q xy=pair(cx+t*f.x,cy+t*f.y);U z=bits(player.pos.z+dz);
                    return collision?n(N::INTERIOR::GET_INTERIOR_FROM_COLLISION,{xy,z}).word()
                                    :n(N::INTERIOR::GET_INTERIOR_AT_COORDS,{xy,z}).word();
                };
                for(float depth:{0.65f,1.30f,1.85f}){
                    U far=at(depth);
                    if(g.fault)return 0;
                    if(!valid(far))continue;
                    U near=at(-0.75f);
                    if(far!=player.interior&&near!=far&&(!valid(near)||near==player.interior)){
                        if(collision||dz||depth>1.30f)note("补充采样确认门后室内",id,far);
                        return far;
                    }
                    // Interior partitions can have one interior ID on both
                    // sides. Require the actual leaf and both collision
                    // samples to belong to that same loaded interior.
                    if(collision&&far==leaf&&far==player.interior&&near==far&&depth<=1.30f&&
                       n(N::INTERIOR::IS_INTERIOR_READY,{far}).yes())return far;
                }
            }
        }
        return 0;
    }
    bool open(Q id){return n(N::OBJECT::_IS_DOOR_OPEN,{id,bits(0.08f)}).yes();}
    bool linked(const Target& t){
        auto [a,b]=t.entity;
        if(!exists(t.entity)||!n(N::OBJECT::_IS_PROP_A_DOOR,{a,b}).yes()
           ||n(N::ENTITY::IS_ENTITY_A_MISSION_ENTITY,{a,b}).yes()
           ||n(N::OBJECT::_GET_DOOR_FROM_ENTITY,{a,b}).lo!=t.id
           ||n(N::OBJECT::_GET_DOOR_FROM_HASH,{t.script}).lo!=t.id)return false;
        auto s=g.inspect(t.id);
        return s.object==t.address&&!s.script&&s.slot==t.owned;
    }
    bool select(Target& t){
        auto p=player.pos;
        U set=n(N::ITEMSETS::CREATE_ITEMSET,{1}).word();
        if(set==~0u||g.fault)return false;
        n(N::ENTITY::_GET_ENTITIES_NEAR_POINT,{pair(p.x,p.y),bits(p.z),bits(3.0f),set,3});
        U count=n(N::ITEMSETS::GET_ITEMSET_SIZE,{set}).word();
        float best=10.f;
        for(U i=0; i<count&&i<96&&!g.fault;++i){
            U v=n(N::ITEMSETS::GET_INDEXED_ITEM_IN_ITEMSET,{i,set}).word();
            Handle h=n(N::MISC::_GET_OBJECT_FROM_INDEXED_ITEM,{v}).handle();
            if(!exists(h)||!n(N::OBJECT::_IS_PROP_A_DOOR,{h.a,h.b}).yes())continue;
            Pos at=point(h);float d=at.dist2(p);
            if(!at.valid()||d>=best||!facing(at))continue;
            Q id=n(N::OBJECT::_GET_DOOR_FROM_ENTITY,{h.a,h.b}).lo;
            if(!id)continue;
            auto s=g.inspect(id);
            if(!s.object||s.script||s.slot.mask||!s.locked()||open(id)||
               n(N::ENTITY::IS_ENTITY_A_MISSION_ENTITY,{h.a,h.b}).yes())continue;
            if(n(N::OBJECT::_IS_BREACHABLE_DOOR,{id}).yes() && (s.flags&0x380000)==0){
                note("保留原生可破门互动",id);continue;
            }
            U interior=behind(h,at,id);
            if(!interior){note("坐标和碰撞均未确认室内，保持锁闭，info 为主角室内编号",id,player.interior);continue;}
            U key=g.scriptKey(id);
            if(!key){note("门缺少可验证的破门任务编号",id);continue;}
            t={h,id,s.object,key,interior,at,{}};best=d;
        }
        g.call(N::ITEMSETS::DESTROY_ITEMSET,{set},true);
        return t.id&&!g.fault&&linked(t);
    }
    bool show(){
        // introboatchase.cs, case 2 (lines 4903-4918), using the actual entity.
        auto [a,b]=door.entity;
        group=n(N::PLAYER::_REGISTER_INTERACTION_GROUP,
          {0xAF7C55A7,0,0,a,b,pair(-0.05f,0.f),0,1,0,0,0,0}).word();
        if(!group||group==~0u||!n(N::PLAYER::_IS_INTERACTION_GROUP_VALID,{group}).yes())return false;
        n(N::PLAYER::_SET_PLAYER_ACTION_POINT_APPEARANCE,{group,0});
        for(U f:{0xF98FE819u,0x48A45453u})n(N::PLAYER::_ADD_INTERACTION_GROUP_FLAG,{group,f});
        option=n(N::PLAYER::_ADD_INTERACTION_OPTION,{group,0xC808C9D9}).word();
        if(!option||option==~0u)return false;
        n(N::PLAYER::_SET_PLAYER_ACTION_PROMPT_LABEL,{option,0xFC97A913}); // kick_door
        for(U f:{0x0636DE12u,0x832C49A4u,0x9B0BE938u,0x22BF81F1u})
            n(N::PLAYER::_ADD_INTERACTION_OPTION_FLAG,{option,f});
        return !g.fault;
    }
    bool stage(Layer to){
        auto before=door.owned;
        bool ok=g.replace(door.id,door.address,before,to);
        auto s=g.inspect(door.id);
        if(s.object==door.address&&s.slot==to)door.owned=to;
        return ok&&door.owned==to&&!s.script&&!g.fault;
    }
    void begin(){
        if(full()||!linked(door)||!g.inspect(door.id).locked()||open(door.id)||
           !n(N::INTERIOR::IS_INTERIOR_READY,{door.inside}).yes()||behind(door.entity,door.origin,door.id)!=door.inside
           ||g.fault){reset("目标或室内状态已变化");return;}
        hide();
        // Mirror the mission's break-in configuration, but keep bit 0 locked
        // until the engine actually reports an impact on this exact door.
        if(g.fault||!stage(prepare)||!g.inspect(door.id).locked()){reset("未取得独占门锁层");return;}
        initialFlag=n(N::OBJECT::_GET_DOOR_ENTITY_FLAG,{door.id,1}).yes();
        auto [a,b]=player.ped;
        if(!n(N::TASK::_BREACH_DOOR,{a,b,door.script,1}).yes()||g.fault){
            reset("游戏拒绝破门任务");return;
        }
        phase=Phase::Kicking;start=last;g.log("已提交原生破门任务",door.id,door.script);
    }
    void kick(){
        auto [a,b]=player.ped;
        U elapsed=last-start;
        if(elapsed>12000||!walking()||player.pos.dist2(door.origin)>16.f ||
           !n(N::INTERIOR::IS_INTERIOR_READY,{door.inside}).yes()){
            reset("破门中断或超时");return;
        }
        bool forced=n(N::PED::_IS_PED_DOING_FORCED_ENTRY,{a,b,0}).yes();
        U task=n(N::TASK::GET_SCRIPT_TASK_STATUS,{a,b,33,0}).word();
        bool active=forced || task==0 || task==1;
        bool event=n(N::OBJECT::_GET_DOOR_ENTITY_FLAG,{door.id,1}).yes();
        bool moved=open(door.id);
        if(active&&!sawAction)g.log("原生破门动作开始",door.id,task);
        sawAction|=active;
        if(!g.fault && sawAction && (moved||(active&&!initialFlag&&event))){
            if(!stage(passage)||g.inspect(door.id).locked()){reset("门锁复核失败");return;}
            phase=Phase::Through;start=last;
            g.log("目标门出现破门反馈，复核实际开合",door.id);
        }else if(!active&&((sawAction&&task==8)||(!sawAction&&elapsed>2800))){
            reset("动作未完成，恢复门锁");
        }
    }
    void step(){
        U now=n(N::MISC::GET_GAME_TIMER).word();
        if(g.fault){reset("原生调用异常");return;}
        if(hasClock && now==last)return;
        bool jump=hasClock&&U(now-last)>5000;hasClock=true;last=now;
        if(phase==Phase::Idle&&!jump&&next&&int32_t(now-next)<0)return;
        Player p;
        if(jump||!sample(p)||g.fault){
            shutdown("场景切换，恢复门锁");
            player={};next=last+400;return;
        }
        if((phase!=Phase::Idle||hasGrants())&&(p.ped!=player.ped||p.hero!=player.hero||p.pos.dist2(lastPos)>144.f)){
            shutdown("主角切换或传送");return;
        }
        player=p;lastPos=p.pos;expire();
        if(phase!=Phase::Idle&&!linked(door)){reset("门归属或实例变化");return;}
        if(phase==Phase::Through){
            if(!walking()||player.pos.dist2(door.origin)>16.f||
               !n(N::INTERIOR::IS_INTERIOR_READY,{door.inside}).yes()||g.inspect(door.id).locked()){
                reset("破门后目标状态已变化");return;
            }
            if(open(door.id)){
                for(auto& a:grants)if(!a.leaf.id){
                    a={door,pin};pin=0;door.owned={};
                    reset("原生破门成功，已确认目标门打开");return;
                }
                reset("本次记录已满");
            }else if(U(now-start)>1800 ||
                (!n(N::PED::_IS_PED_DOING_FORCED_ENTRY,{p.ped.a,p.ped.b,0}).yes() &&
                 n(N::TASK::GET_SCRIPT_TASK_STATUS,{p.ped.a,p.ped.b,33,0}).word()==8))
                reset("未观测到门打开，恢复原锁");
            return;
        }
        if(phase==Phase::Kicking){kick();return;}
        bool eligible=walking()&&n(N::CAMERA::IS_GAMEPLAY_CAM_RENDERING).yes()&&
          !n(N::CAMERA::IS_CINEMATIC_CAM_RENDERING).yes()&&!n(N::CLOCK::_IS_CLOCK_PAUSED).yes()&&
          !n(N::PED::_IS_PED_DOING_FORCED_ENTRY,{p.ped.a,p.ped.b,0}).yes();
        if(!eligible||g.fault){if(phase!=Phase::Idle)reset("互动已取消");else next=now+300;return;}
        if(phase==Phase::Idle){
            next=now+275;
            Target t;if(full()||!select(t))return;
            door=t;phase=Phase::Ready;start=now;
            if(!n(N::INTERIOR::IS_INTERIOR_READY,{door.inside}).yes()){
                n(N::INTERIOR::PIN_INTERIOR_IN_MEMORY,{door.inside});if(!g.fault)pin=door.inside;
            }
        }
        if(!facing(door.origin)||!g.inspect(door.id).locked()||open(door.id)||
            point(door.entity).dist2(door.origin)>0.5f){reset("离开互动范围或门已改变");return;}
        if(!n(N::INTERIOR::IS_INTERIOR_READY,{door.inside}).yes()){
            if(group||U(now-start)>4000)reset("室内尚未就绪");
            return;
        }
        if(!group){
            if(!show())reset("原生互动注册失败");
            else g.log("已注册原版踹门提示",door.id,door.script);
            return;
        }
        if(!n(N::PLAYER::_IS_INTERACTION_GROUP_VALID,{group}).yes()){reset("原生互动失效");return;}
        // This particular 1.0.2.1 native consumes the option ID, as in introboatchase.
        if(n(N::PLAYER::IS_PLAYER_CONTROL_ON,{option}).yes()&&
            n(N::PLAYER::_GET_HAS_INTERACTION_BEEN_COMPLETED,{option}).yes())begin();
    }
};
}

