#include "bf3xenon/bot_policy.hpp"
#include <cassert>
#include <iostream>

using namespace xenon::bot;
int main() {
    Observation o;
    assert(decide(o)==Intent::hold);
    o.objective_available=true;
    assert(decide(o)==Intent::hold); // ammo constraint
    o.ammo=4;
    assert(decide(o)==Intent::advance_objective);
    o.opponent_visible=true;
    assert(decide(o)==Intent::engage);
    o.health_pct=20; o.cover_available=true;
    assert(decide(o)==Intent::move_to_cover);
    o.cover_available=false;
    assert(decide(o)==Intent::disengage);
    o.health_pct=100; o.ammo=0; o.supply_available=true;
    assert(decide(o)==Intent::resupply);
    o.supply_available=false;
    assert(decide(o)==Intent::disengage);
    o.ammo=4; o.health_pct=65; o.cover_available=true;
    assert(decide(o,Config{70})==Intent::move_to_cover);
    assert(decide(o,Config{30})==Intent::engage);
    o.health_pct=0;
    assert(decide(o)==Intent::hold);
    std::cout << "PASS: independent bot-policy reference cases\n";
}
