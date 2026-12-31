#include "bf3xenon/route_follow.hpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <cstdint>
#include <iostream>
#include <limits>
#include <vector>
using namespace xenon::nav;

namespace {
std::uint64_t digest = UINT64_C(14695981039346656037);
std::uint64_t runs = 0, samples = 0, moves = 0, waits = 0, arrivals = 0,
              unreachable = 0, transitions = 0;
std::uint32_t rng = 0xd2a83f19u;
std::uint32_t random_word() {
    rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng;
}
void mix(std::uint64_t v) {
    for (unsigned b = 0; b < 8; ++b) {
        digest ^= (v >> (8 * b)) & 255u;
        digest *= UINT64_C(1099511628211);
    }
}
bool same(Point a, Point b) { return a.x == b.x && a.y == b.y; }

// Test arithmetic deliberately uses wider types than the fixed-point code.
std::int64_t abs64(std::int64_t v) { return v < 0 ? -v : v; }
std::int64_t metric(Point a, Point b) {
    return std::max(abs64(std::int64_t(a.x) - b.x), abs64(std::int64_t(a.y) - b.y));
}
void zero(const MotionIntent& m, FollowStatus expected) {
    assert(m.status == expected && m.axis_x == 0 && m.axis_y == 0);
    if (expected != FollowStatus::awaiting_node)
        assert(m.target == no_node && m.actor.slot == 0 && m.actor.generation == 0 &&
               m.revision == 0 && m.tick == 0);
}
void direction(const MotionIntent& m, const MotionObservation& o, Point dest) {
    assert(m.status == FollowStatus::moving && m.target != no_node);
    assert(m.actor.slot == o.actor.slot && m.actor.generation == o.actor.generation);
    assert(m.revision == o.revision && m.tick == o.tick);
    const auto d = metric(dest, o.position);
    assert(d > 0);
    assert(m.axis_x == (std::int64_t(dest.x) - o.position.x) * axis_full / d);
    assert(m.axis_y == (std::int64_t(dest.y) - o.position.y) * axis_full / d);
    assert(std::max(abs64(m.axis_x), abs64(m.axis_y)) == axis_full);
}
void ready(WaypointPlan& p, Node goal) {
    assert(p.begin(goal) && !p.ready());
    const auto rev = p.revision();
    std::size_t calls = 0;
    while (!p.ready()) {
        const auto r = p.step(1 + calls % 17);
        assert(r.status == StepStatus::working || r.status == StepStatus::complete);
        assert(++calls <= max_nodes);
        assert(p.revision() == rev);
    }
}
constexpr Point p0{0, 0}, p1{10, 0}, p2{20, 0}, p3{0, 30};
constexpr Point points[] = {p0, p1, p2, p3};
constexpr Edge edges[] = {{0, 1, 1}, {1, 2, 1}};
constexpr ActorKey actor{3, 7};
constexpr FollowConfig conf{0, 1, 3};

MotionObservation obs(const WaypointPlan& p, std::uint64_t tick, Node n, Point pos) {
    return {actor, p.revision(), tick, n, pos};
}
void fault_cases() {
    WaypointPlan p;
    RouteFollower f;
    Point out{1, 2};
    assert(!p.position(0, out) && same(out, {}));
    assert(!f.start(p, actor, 0));
    zero(f.advance(p, obs(p, 0, 0, p0)), FollowStatus::idle);
    assert(p.configure(4, points, edges, 2));
    assert(!f.start(p, actor, 0));
    ready(p, 2);
    const auto valid_rev = p.revision();
    assert(!p.position(no_node, out) && same(out, {}));
    assert(!f.start(p, {0, 1}, 0) && !f.start(p, {3, 0}, 0) &&
           !f.start(p, {3, UINT32_MAX}, 0) &&
           !f.start(p, actor, UINT64_MAX) && !f.start(p, actor, 0, {0, 0, 3}) &&
           !f.start(p, actor, 0, {0, 1, 0}) &&
           !f.start(p, actor, 0, {UINT16_MAX, 1, 3}) &&
           !f.start(p, actor, 0, {0, UINT16_MAX, 3}));

    // Keep the six-byte configuration at a stable call boundary: exercise a
    // constexpr lvalue, a mutable lvalue, a temporary, and the default. The
    // follower must copy rather than retain the caller's configuration.
    assert(f.start(p, actor, 99, conf));
    assert(f.start(p, actor, 99, FollowConfig{0, 1, 3}));
    assert(f.start(p, actor, 99));
    assert(f.start(p, actor, 99, FollowConfig{65534, 65534, 65535}));
    FollowConfig mutable_config{0, 2, 3};
    assert(f.start(p, actor, 100, mutable_config));
    mutable_config = {65534, 1, 1};
    for (std::uint64_t tick = 100; tick < 104; ++tick) {
        const auto movement=f.advance(p,obs(p,tick,0,{0,0}));
        if (tick < 103) {
            assert(movement.status==FollowStatus::moving && movement.axis_x==axis_full);
        } else {
            zero(movement, FollowStatus::stalled);
        }
    }

    // Every rejected observation revokes the controller until explicit start.
    for (unsigned fault = 0; fault < 10; ++fault) {
        assert(f.start(p, actor, 100, conf));
        assert(f.status() == FollowStatus::awaiting_sample);
        MotionObservation first = obs(p, 100, 0, p0);
        direction(f.advance(p, first), first, p1);
        MotionObservation bad = obs(p, 101, 0, {1, 0});
        FollowStatus reason = FollowStatus::invalid_observation;
        switch (fault) {
            case 0: bad.tick = 100; break; // duplicate
            case 1: bad.tick = 102; break; // skipped
            case 2: ++bad.actor.generation; break;
            case 3: ++bad.actor.slot; break;
            case 4: bad.position.x = INT32_MIN; break;
            case 5: bad.position.y = INT32_MAX; break;
            case 6: bad.node = no_node; break;
            case 7: bad.node = 2; bad.position = p2; break; // skip next hop
            case 8: bad.node = 1; bad.position = p0; break; // false arrival
            case 9: --bad.revision; reason = FollowStatus::stale_plan; break;
        }
        zero(f.advance(p, bad), reason);
        zero(f.advance(p, obs(p, 101, 0, {1, 0})), reason);
    }

    // A distinct plan with the same numeric revision is not this binding.
    WaypointPlan other;
    assert(other.configure(4, points, edges, 2)); ready(other, 2);
    assert(other.revision() == valid_rev);
    assert(f.start(p, actor, 0, conf));
    zero(f.advance(other, obs(other, 0, 0, p0)), FollowStatus::stale_plan);
    // A changed goal invalidates even a still-usable prior field.
    assert(f.start(p, actor, 1, conf)); ready(p, 1);
    zero(f.advance(p, obs(p, 1, 0, p0)), FollowStatus::stale_plan);

    // Invalid begin and malformed configuration revoke even ready routes.
    assert(f.start(p, actor, 0, conf));
    const auto revision = p.revision();
    assert(!p.begin(no_node) && p.revision() == revision + 1 && !p.ready());
    zero(f.advance(p, obs(p, 0, 0, p0)), FollowStatus::stale_plan);
    const Point dup[] = {p0, p0, p2, p3};
    const Point huge[] = {{INT32_MIN, 0}, p1, p2, p3};
    for (unsigned kind = 0; kind < 9; ++kind) {
        assert(p.configure(4, points, edges, 2)); ready(p, 2);
        assert(f.start(p, actor, 0, conf));
        const auto before = p.revision();
        bool result = false;
        const Edge bad[] = {{0, 4, 1}};
        switch (kind) {
            case 0: result = p.configure(4, dup, edges, 2); break;
            case 1: result = p.configure(4, huge, edges, 2); break;
            case 2: result = p.configure(4, nullptr, edges, 2); break;
            case 3: result = p.configure(0, points, edges, 2); break;
            case 4: result = p.configure(max_nodes + 1, points, edges, 2); break;
            case 5: result = p.configure(4, points, edges, max_edges + 1); break;
            case 6: result = p.configure(4, points, nullptr, 1); break;
            case 7: result = p.configure(4, points, bad, 1); break;
            case 8: result = p.configure(4, points, edges, std::numeric_limits<std::size_t>::max()); break;
        }
        assert(!result && !p.ready() && p.revision() == before + 1);
        assert(p.query(0).status == RouteStatus::invalid_start);
        assert(p.step(1).status == StepStatus::not_started);
        zero(f.advance(p, obs(p, 0, 0, p0)), FollowStatus::stale_plan);
    }

    // Copy input coordinates and graph; damage the caller's temporary arrays.
    Point copied[] = {p0, p1, p2, p3};
    Edge copied_edges[] = {{0, 1, 1}, {1, 2, 1}};
    assert(p.configure(4, copied, copied_edges, 2));
    copied[1] = {INT32_MAX, INT32_MAX}; copied_edges[0] = {0, 4, 0};
    ready(p, 2); assert(p.position(1, out) && same(out, p1));

    assert(f.start(p, actor, 0, conf));
    zero(f.advance(p, obs(p, 0, 3, p3)), FollowStatus::unreachable);
    zero(f.advance(p, obs(p, 1, 0, p0)), FollowStatus::unreachable);
    // Reach the target position but require an actual localization update.
    assert(f.start(p, actor, 0, conf));
    auto o = obs(p, 0, 0, p0); direction(f.advance(p, o), o, p1);
    zero(f.advance(p, obs(p, 1, 0, p1)), FollowStatus::awaiting_node);
    for (std::uint64_t t = 2; t < 4; ++t)
        zero(f.advance(p, obs(p, t, 0, p1)), FollowStatus::awaiting_node);
    zero(f.advance(p, obs(p, 4, 0, p1)), FollowStatus::stalled);
    zero(f.advance(p, obs(p, 5, 1, p1)), FollowStatus::stalled);

    // Cumulative progress, not mere movement/jitter, renews the stall budget.
    assert(f.start(p, actor, 0, {0, 2, 3}));
    const Point progress[] = {{0,0},{1,0},{2,0},{1,0},{3,0},{2,0}};
    for (std::uint64_t t = 0; t < 5; ++t) {
        o = obs(p, t, 0, progress[t]); direction(f.advance(p, o), o, p1);
    }
    zero(f.advance(p, obs(p, 5, 0, progress[5])), FollowStatus::stalled);

    // A localized goal alone isn't sufficient; require spatial arrival.
    assert(f.start(p, actor, 0, {2, 1, 3}));
    o = obs(p, 0, 2, {17, 1}); direction(f.advance(p, o), o, p2);
    zero(f.advance(p, obs(p, 1, 2, {18, 2})), FollowStatus::arrived);
    zero(f.advance(p, obs(p, 2, 2, {0, 0})), FollowStatus::arrived);

    // Fail closed at the reserved tick and invalid start.
    assert(f.start(p, actor, UINT64_MAX - 1, conf));
    o = obs(p, UINT64_MAX - 1, 0, p0); direction(f.advance(p, o), o, p1);
    zero(f.advance(p, obs(p, UINT64_MAX, 0, p0)), FollowStatus::tick_exhausted);
    assert(f.start(p, actor, 0, conf));
    assert(!f.start(p, {0, 0}, 1, conf));
    zero(f.advance(p, obs(p, 0, 0, p0)), FollowStatus::idle);

    // A new topology may solve a stalled route. Only a fresh explicit
    // binding can use it, and a replacement actor must carry its own identity.
    const Edge detour[] = {{0, 3, 1}, {3, 2, 1}};
    assert(f.start(p, actor, 0, conf));
    o = obs(p, 0, 0, p0); direction(f.advance(p, o), o, p1);
    assert(p.configure(4, points, detour, 2));
    ready(p, 2);
    zero(f.advance(p, obs(p, 1, 0, p0)), FollowStatus::stale_plan);
    const ActorKey replacement{actor.slot, actor.generation + 1};
    assert(f.start(p, replacement, 1, conf));
    zero(f.advance(p, obs(p, 1, 0, p0)), FollowStatus::invalid_observation);
    assert(f.start(p, replacement, 1, conf));
    o = {replacement, p.revision(), 1, 0, p0};
    auto rerouted = f.advance(p, o);
    assert(rerouted.target == 3); direction(rerouted, o, p3);
    o = {replacement, p.revision(), 2, 3, p3};
    auto next = f.advance(p, o);
    assert(next.target == 2); direction(next, o, p2);

    // Largest legal positive and negative deltas; sanitizer checks products.
    const Point extreme[] = {{-coordinate_limit,-coordinate_limit},
                             {coordinate_limit,coordinate_limit}};
    const Edge both[] = {{0,1,1},{1,0,1}};
    assert(p.configure(2, extreme, both, 2)); ready(p, 1);
    assert(f.start(p, actor, 0, conf));
    o = obs(p, 0, 0, extreme[0]); direction(f.advance(p, o), o, extreme[1]);
    ready(p, 0); assert(f.start(p, actor, 0, conf));
    o = obs(p, 0, 1, extreme[1]); direction(f.advance(p, o), o, extreme[0]);
}

// Independent, idealized point plant: speed is in abstract coordinate units.
// We deliberately do not model a real engine, collision, acceleration or
// network. Localization is delayed to verify that control waits for readback.
void exercise(unsigned scenario, Node n, Node goal, unsigned population) {
    std::vector<Point> xy(n);
    for (Node i = 0; i < n; ++i)
        xy[i] = {static_cast<std::int32_t>(i % 16) * 31 - 211,
                 static_cast<std::int32_t>(i / 16) * 47 + static_cast<std::int32_t>(i % 17) - 143};
    std::vector<Edge> links;
    // The last node is isolated on purpose. Other nodes can reach each other.
    for (Node i = 0; i < n - 1; ++i) {
        if (i + 1 < n - 1) {
            links.push_back({i, static_cast<Node>(i + 1), static_cast<std::uint16_t>(1 + random_word() % 13)});
            links.push_back({static_cast<Node>(i + 1), i, static_cast<std::uint16_t>(1 + random_word() % 13)});
        }
        if (i + 5 < n - 1)
            links.push_back({i, static_cast<Node>(i + 5), static_cast<std::uint16_t>(1 + random_word() % 17)});
    }
    WaypointPlan plan;
    assert(plan.configure(n, xy.data(), links.data(), links.size()));
    ready(plan, goal);
    struct Simulation {
        RouteFollower follower;
        ActorKey actor;
        Node node;
        Point pos;
        unsigned wait = 0;
        bool done = false;
    };
    std::array<Simulation, max_nodes> agents{};
    for (unsigned a = 0; a < population; ++a) {
        auto& agent = agents[a];
        agent.actor = {a + 1, 1 + scenario};
        agent.node = a % 9 == 0 ? static_cast<Node>(n - 1) :
                     static_cast<Node>(random_word() % (n - 1));
        agent.pos = xy[agent.node];
        assert(agent.follower.start(plan, agent.actor, 0, {0, 1, 8}));
    }
    unsigned remaining = population;
    for (std::uint64_t tick = 0; remaining; ++tick) {
        assert(tick < 10000);
        for (unsigned a = 0; a < population; ++a) {
            auto& agent = agents[a];
            if (agent.done) continue;
            const MotionObservation o{agent.actor, plan.revision(), tick, agent.node, agent.pos};
            const MotionIntent m = agent.follower.advance(plan, o);
            ++samples;
            mix(scenario); mix(a); mix(tick); mix(o.node);
            mix(static_cast<std::uint32_t>(o.position.x)); mix(static_cast<std::uint32_t>(o.position.y));
            mix(static_cast<std::uint8_t>(m.status)); mix(m.target);
            mix(static_cast<std::uint16_t>(m.axis_x)); mix(static_cast<std::uint16_t>(m.axis_y));
            const auto route = plan.query(agent.node);
            if (m.status == FollowStatus::unreachable) {
                zero(m, FollowStatus::unreachable);
                assert(agent.node == n - 1 && route.status == RouteStatus::unreachable);
                ++unreachable; agent.done = true; --remaining; continue;
            }
            if (m.status == FollowStatus::arrived) {
                zero(m, FollowStatus::arrived);
                assert(agent.node == goal && same(agent.pos, xy[goal]));
                ++arrivals; agent.done = true; --remaining; continue;
            }
            assert(route.status == RouteStatus::move && m.target == route.next);
            const Point dest = xy[m.target];
            if (m.status == FollowStatus::awaiting_node) {
                zero(m, FollowStatus::awaiting_node);
                assert(same(agent.pos, dest));
                assert(m.actor.slot == o.actor.slot && m.actor.generation == o.actor.generation &&
                       m.revision == o.revision && m.tick == o.tick);
                ++waits;
                if (++agent.wait >= 1 + a % 3) {
                    agent.node = m.target; agent.wait = 0; ++transitions;
                }
            } else {
                direction(m, o, dest); ++moves;
                const auto old_distance = metric(agent.pos, dest);
                const auto speed = std::min<std::int64_t>(7 + a % 11, old_distance);
                agent.pos.x += static_cast<std::int32_t>(std::int64_t(m.axis_x) * speed / axis_full);
                agent.pos.y += static_cast<std::int32_t>(std::int64_t(m.axis_y) * speed / axis_full);
                assert(metric(agent.pos, dest) < old_distance);
            }
        }
    }
    ++runs;
}
}

int main() {
    fault_cases();
    const Node sizes[] = {4, 8, 16, 32, 64, 128};
    for (unsigned i = 0; i < 48; ++i) {
        const Node n = sizes[i % 6];
        const auto goal = static_cast<Node>(random_word() % (n - 1));
        const unsigned population = sizes[(i / 6) % 6];
        exercise(i, n, goal, population);
    }
    assert(samples == moves + waits + arrivals + unreachable);
    assert(runs == 48 && samples == 137907 && moves == 111522 &&
           waits == 24801 && transitions == 11786 && arrivals == 1386 &&
           unreachable == 198 && digest == UINT64_C(0x6c2f27dda7bce57b));
    std::cout << "PASS: " << runs << " shared-plan sessions, " << samples
              << " observations, " << moves << " movement intents, " << waits
              << " localization holds, " << transitions << " confirmed hops, "
              << arrivals << " arrivals, " << unreachable << " unreachable; digest="
              << std::hex << digest << std::dec << "\n"
              << "waypoint_plan_bytes=" << sizeof(WaypointPlan)
              << " follower_bytes=" << sizeof(RouteFollower)
              << " (host or emulator ABI; not native console measurement)\n";
}
