#pragma once
#include "bridge.hpp"
namespace assassin {
struct Purse {
    L inventory,query;
    Time cash;
    bool same(const Purse& other) const {
        return inventory && inventory==other.inventory && query && query==other.query;
    }
};
enum class Transfer { accepted, refused, uncertain };
enum class Progress { idle, wait, deferred, submitted, confirmed, unknown, diskFailure };
// Save the intent before entering the game transaction, then require an exact delta.
struct Payment {
    U job,index,amount;
    L until;
    Entity actor;
    Hero character;
    Purse original;
    template<class Wallet,class Save>
    Progress poll(Contract& c,const Frame& f,L ms,Wallet& wallet,Save save){
        if(job){
            if(!f.free || f.ped!=actor || f.hero!=character || c.serial!=job || ms>until){
                job=0;
                return Progress::unknown;
            }
            Purse current{};
            if(!wallet.read(f,current))return Progress::wait;
            if(!original.same(current)){job=0;return Progress::unknown;}
            if(current.cash==original.cash)return Progress::wait;
            job=0;
            if(current.cash!=original.cash+amount || !c.receipt(c.serial,index,character,amount))
                return Progress::unknown;
            if(!save())return Progress::diskFailure;
            wallet.notify();
            return Progress::confirmed;
        }
        if(!f.free || !valid(f.hero) || !f.ped || !c.sent)return Progress::idle;
        for(U i=0;i<c.count;++i)
            if(c.target[i].result==Result::submitted)return Progress::idle;
        for(U i=0;i<c.count;++i){
            const auto& t=c.target[i];
            if(t.result!=Result::owed || t.who!=f.hero)continue;
            Purse p{};
            if(!wallet.read(f,p) || !p.inventory || !p.query || p.cash<0 || p.cash>20000-Time(t.dollars))
                return Progress::deferred;
            U value=c.submit(c.serial,i,f.hero);
            if(!value)return Progress::idle;
            if(!save()){c.target[i].result=Result::owed;return Progress::diskFailure;}
            Transfer r=wallet.credit(f,p,value);
            if(r==Transfer::refused){
                c.target[i].result=Result::owed;
                return save()?Progress::deferred:Progress::diskFailure;
            }
            if(r!=Transfer::accepted)return Progress::unknown;
            *this={c.serial,i,value,ms+3000,f.ped,f.hero,p};
            return Progress::submitted;
        }
        return Progress::idle;
    }
};
}
