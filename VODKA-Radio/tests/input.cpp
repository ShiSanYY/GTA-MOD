// SPDX-License-Identifier: GPL-3.0-only
#include "../src/input.hpp"
#include <cassert>
#include <cstdio>
using namespace radio;
int main(){
    Mouse m{};
    m.arm(0);
    for(unsigned i=0;i<19;++i){
        unsigned button=1u<<(i%2);
        m.poll(button,20*i+1);
        m.poll(button,20*i+2);
        m.poll(0,20*i+3);
        assert(m.take()==(button==1?Move::Left:Move::Right));
        assert(m.take()==Move::None);
    }
    // Delayed messages after sampling do not repeat a click.
    m.press(1,360);m.release(1,361);
    assert(m.take()==Move::None);
    m.arm(0);m.poll(1,380);m.release(1,379);m.poll(1,381);
    assert(m.take()==Move::Left && m.take()==Move::None);
    m.arm(1);m.poll(1,401);assert(m.take()==Move::None);
    m.poll(0,410);
    m.press(1,420);m.poll(1,425);m.release(1,427);m.poll(0,430);
    assert(m.take()==Move::Left && m.take()==Move::None);
    // A complete tap between two game frames.
    m.press(2,431);m.release(2,432);m.poll(0,445);
    assert(m.take()==Move::Right && m.take()==Move::None);
    m.wheel(60);m.wheel(60);m.wheel(-240);
    assert(m.take()==Move::Up && m.take()==Move::Down && m.take()==Move::Down);
    m.wheel(90);m.wheel(-60);m.wheel(-60);assert(m.take()==Move::Down);
    m.wheel(120*20);assert(m.dropped>0);
    m.arm(0);assert(m.take()==Move::None);
    puts("PASS 19 edges, held before menu, delayed messages, sub-frame tap, wheel and reset");
}
