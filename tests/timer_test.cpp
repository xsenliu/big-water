#include "../src/timer.h"
#include <cassert>
#include <iostream>
int main() {
    using E = ReminderTimer::Event;
    ReminderTimer t;
    assert(t.tick(9000, 0, 10000, 3000, 5000, true, 8) == E::None);
    assert(t.tick(1000, 0, 10000, 3000, 5000, true, 8) == E::Add);
    assert(t.tick(3000, 3000, 10000, 3000, 5000, true, 8) == E::None);
    assert(t.tick(3000, 0, 10000, 3000, 5000, true, 8) == E::Add);
    assert(t.tick(1000, 5000, 10000, 3000, 5000, true, 8) == E::Clear);
    assert(t.count == 0 && t.elapsed == 0);
    assert(t.tick(100000, 6000, 10000, 3000, 5000, false, 8) == E::None);
    assert(t.tick(1000, 0, 10000, 3000, 5000, true, 8) == E::None);
    for (int i=0;i<100;i++) t.tick(1000,0,10000,3000,5000,true,8);
    assert(t.count == 8);
    t.reset();
    assert(t.tick(10000,3000,10000,3000,5000,false,8) == E::Add);
    assert(t.tick(3000,3000,10000,3000,5000,false,8) == E::None);
    assert(t.tick(1,0,10000,3000,5000,false,8) == E::Add);
    std::cout << "Timer scenarios passed\n";
}
