// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <stdint.h>
namespace radio {
enum class Move { None,Left,Right,Up,Down };
struct Mouse {
    Move buffer[12]{};
    unsigned read=0,count=0,dropped=0,held=0,sampled=0;
    uint32_t stamp[2]{};
    int remainder=0;
    void arm(unsigned buttons){
        *this=Mouse{};
        held=buttons;
    }
    void push(Move move){
        if(count==12){++dropped;return;}
        buffer[(read+count++)%12]=move;
    }
    Move take(){
        if(!count)return Move::None;
        auto move=buffer[read];
        read=(read+1)%12;--count;
        return move;
    }
    void wheel(int delta){
        if((delta<0 && remainder>0)||(delta>0 && remainder<0))remainder=0;
        remainder+=delta;
        while(remainder>=120 || remainder<=-120){
            push(remainder>0?Move::Up:Move::Down);
            remainder+=remainder>0?-120:120;
        }
    }
    void press(unsigned bit,uint32_t t){
        if((sampled&bit) && int32_t(t-stamp[bit-1])<=0)return;
        if(!(held&bit))push(bit==1?Move::Left:Move::Right);
        held|=bit;
    }
    void release(unsigned bit,uint32_t t){
        if((sampled&bit) && int32_t(t-stamp[bit-1])<=0)return;
        held&=~bit;
    }
    void poll(unsigned buttons,uint32_t now){
        unsigned edges=buttons&~held;
        held=buttons;
        for(unsigned bit=1;bit<=2;bit*=2)if(edges&bit){
            stamp[bit-1]=now;sampled|=bit;
            push(bit==1?Move::Left:Move::Right);
        }
    }
};
}
