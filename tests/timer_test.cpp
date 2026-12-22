#include "../src/timer.h"
#include <cassert>
#include <iostream>
int main() {
    using E = ReminderTimer::Event;
    ReminderTimer t;
    assert(t.tick(9000, 0, 10000, 3000, 5000, 8) == E::None);
    assert(t.tick(1000, 0, 10000, 3000, 5000, 8) == E::Add);
    assert(t.tick(3000, 3000, 10000, 3000, 5000, 8) == E::None);
    assert(t.tick(3000, 0, 10000, 3000, 5000, 8) == E::Add);
    assert(t.tick(1000, 5000, 10000, 3000, 5000, 8) == E::Clear);
    assert(t.count == 0 && t.elapsed == 0);
    assert(t.tick(100000, 6000, 10000, 3000, 5000, 8) == E::None);
    assert(t.tick(1000, 0, 10000, 3000, 5000, 8) == E::None);
    for (int i=0;i<100;i++) t.tick(1000,0,10000,3000,5000,8);
    assert(t.count == 8);
    t.reset();
    // Reading without input still counts right up to the rest threshold.
    assert(t.tick(6000, 0, 10000, 3000, 5000, 8) == E::None);
    assert(t.tick(4000, 4999, 10000, 3000, 5000, 8) == E::Add);
    assert(t.tick(3000,3000,10000,3000,5000,8) == E::None);
    assert(t.tick(1,0,10000,3000,5000,8) == E::Add);
    t.reset();
    // Rest wins if the first reminder would be due on the same tick.
    assert(t.tick(9000, 4000, 10000, 3000, 5000, 8) == E::None);
    assert(t.tick(1000, 5000, 10000, 3000, 5000, 8) == E::None);
    assert(t.elapsed == 0 && t.count == 0 && t.resting);
    assert(t.tick(1000, 0, 10000, 3000, 5000, 8) == E::None);
    assert(t.elapsed == 0 && !t.resting);
    std::cout << "Timer scenarios passed\n";
}
