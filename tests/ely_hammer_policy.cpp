#include "../src/game/client/components/bestclient/hammer_policy.h"
#include <cassert>
#include <iostream>

int main()
{
    using namespace ElyHammer;
    assert(InSwing(62.99f, 0, 1, 0));
    assert(!InSwing(63, 0, 1, 0));
    assert(!InSwing(-30, 0, 1, 0));
    assert(InSwing(0, 0, 1, 0));
    assert(InSwing(0, -60, 0, -1));
    const char *List = "Name with spaces\tИгрок\t[clan] X";
    assert(Names(List).size() == 3);
    assert(Contains(List, "Игрок"));
    assert(!Contains(List, "Name"));
    assert(Allowed(0, List, "anyone", false, true));
    assert(!Allowed(0, List, "anyone", true, true));
    assert(Allowed(1, List, "Игрок", false, false));
    assert(!Allowed(1, List, "someone", false, false));
    assert(!Allowed(2, List, "Игрок", false, false));
    assert(Allowed(2, List, "someone", true, false));
    float X = 0, Y = 0;
    assert(!SelectTarget({}, X, Y));
    assert(!SelectTarget({{63, 0, true}}, X, Y));
    assert(SelectTarget({{60, 0, true}}, X, Y) && X == 1 && Y == 0);
    assert(!SelectTarget({{50, 0, true}, {40, 0, false}}, X, Y)); // protected collateral
    assert(SelectTarget({{50, 0, true}, {-50, 0, true}, {40, 0, false}}, X, Y) && X == -1);
    assert(SelectTarget({{60, 0, true}, {0, 35, true}}, X, Y) && X == 0 && Y == 1); // nearest
    CFireState Fire;
    int Out = 0;
    assert(Fire.Update(0, true, 10, 16, 63, Out) && Out == 1);
    assert(Fire.Update(0, true, 11, 16, 63, Out) && Out == 2);
    assert(!Fire.Update(0, true, 25, 16, 63, Out) && Out == 2);
    assert(Fire.Update(0, true, 26, 16, 63, Out) && Out == 3);
    assert(Fire.Update(0, false, 27, 16, 63, Out) && Out == 4); // disabled/menu/death releases
    assert(!Fire.Update(0, false, 100, 16, 63, Out) && Out == 4);
    assert(!Fire.Update(1, true, 101, 16, 63, Out) && Out == 5); // manual press owns aim/fire
    assert(!Fire.Update(1, true, 102, 16, 63, Out) && Out == 5);
    assert(!Fire.Update(2, true, 103, 16, 63, Out) && Out == 6); // manual release
    assert(Fire.Update(2, true, 104, 16, 63, Out) && Out == 7);
    CFireState Other;
    int OtherOut;
    assert(!Other.Update(0, false, 104, 16, 63, OtherOut) && OtherOut == 0);
    // Protocol wrap and every synthetic press/release remain forward by exactly one.
    Fire = {};
    int Last = 0;
    for(int Tick = 0; Tick < 400; ++Tick)
    {
        assert(Fire.Update(0, true, Tick, 1, 63, Out));
        assert(((Out - Last) & 63) == 1);
        Last = Out;
    }
    std::cout << "PASS: reach boundaries, exact names, all/include/exclude, frozen filter, cooldown, manual priority, release, connections and counter wrap\n";
}
