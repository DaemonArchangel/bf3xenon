#include "bf3xenon/goal_pool.hpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <iostream>
#include <limits>
#include <vector>

using namespace xenon::nav;
namespace {
std::uint64_t digest = UINT64_C(14695981039346656037);
std::uint64_t calls = 0, settlements = 0, completed = 0, queries = 0, shared = 0;
std::uint32_t seed = 0x3f19a712u;
std::uint32_t word() {
    seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return seed;
}
void mix(std::uint64_t v) {
    for (unsigned b = 0; b < 8; ++b) {
        digest ^= (v >> (8 * b)) & 255u;
        digest *= UINT64_C(1099511628211);
    }
}

void faults() {
    const Point xy[] = {{0,0}, {10,0}, {20,0}, {30,0}, {40,0}};
    const Edge edges[] = {{0,1,1}, {1,2,1}, {2,3,1}, {3,0,1}};
    GoalPool pool, foreign;
    assert(pool.request(0).status == GoalRequestStatus::unavailable);
    assert(pool.step(1).status == PoolStepStatus::idle);
    assert(pool.configure(5, xy, edges, 4) && foreign.configure(5, xy, edges, 4));
    assert(pool.request(no_node).status == GoalRequestStatus::invalid_goal);
    assert(pool.request(5).status == GoalRequestStatus::invalid_goal);
    auto a = pool.request(1);
    auto b = pool.request(2);
    auto c = pool.request(3);
    auto d = pool.request(4); // isolated goal, needs just one settlement
    for (auto r : {a,b,c,d}) {
        assert(r.status == GoalRequestStatus::started);
        assert(pool.state(r.ticket) == GoalState::planning && !pool.ready_plan(r.ticket));
    }
    assert(a.ticket.revision == b.ticket.revision && !same_ticket(a.ticket,b.ticket));
    auto duplicate = pool.request(1);
    assert(duplicate.status == GoalRequestStatus::shared && same_ticket(duplicate.ticket,a.ticket));
    assert(pool.request(0).status == GoalRequestStatus::full);
    assert(!pool.release({}) && !pool.release({&pool, a.ticket.slot, a.ticket.revision + 1}) &&
           !pool.release({&pool, max_goals, a.ticket.revision}) &&
           !pool.release({&pool, std::numeric_limits<std::size_t>::max(), a.ticket.revision}));
    auto outsider = foreign.request(1);
    assert(outsider.ticket.revision == a.ticket.revision &&
           pool.state(outsider.ticket) == GoalState::stale && !pool.release(outsider.ticket));
    for (auto n : {std::size_t{0}, max_nodes + 1, std::numeric_limits<std::size_t>::max()}) {
        const auto step = pool.step(n);
        assert(step.status == PoolStepStatus::invalid_budget && !step.settled && !step.completed);
    }
    auto r = pool.step(3);
    assert(r.status == PoolStepStatus::working && r.settled == 3 && !r.completed);
    r = pool.step(1); // persistent cursor reaches isolated goal before repeating
    assert(r.status == PoolStepStatus::working && r.settled == 1 && r.completed == 1);
    assert(pool.state(d.ticket) == GoalState::ready);
    assert(pool.ready_plan(d.ticket)->query(0).status == RouteStatus::unreachable);
    assert(pool.release(c.ticket)); // retire partially computed field
    auto replacement = pool.request(0);
    assert(replacement.status == GoalRequestStatus::started &&
           replacement.ticket.slot == c.ticket.slot &&
           replacement.ticket.revision > c.ticket.revision);
    assert(pool.state(c.ticket) == GoalState::stale && !pool.ready_plan(c.ticket) &&
           !pool.release(c.ticket));
    r = pool.step(max_nodes);
    assert(r.status == PoolStepStatus::complete && r.settled == 10 && r.completed == 3);
    assert(pool.step(1).status == PoolStepStatus::idle);
    const auto* p = pool.ready_plan(a.ticket);
    const auto* q = pool.ready_plan(b.ticket);
    assert(p && q && p->query(0).next == 1 && q->query(1).next == 2);
    RouteFollower first, second;
    const ActorKey actor{7,1};
    assert(first.start(*p, actor, 0) && second.start(*q, {8,1}, 0));
    auto intent = first.advance(*p, {actor, a.ticket.revision, 0, 0, xy[0]});
    assert(intent.status == FollowStatus::moving && intent.target == 1);
    // Even equal numeric revisions cannot cross the plan identity boundary.
    assert(first.advance(*q, {actor, b.ticket.revision, 1, 1, xy[1]}).status ==
           FollowStatus::stale_plan);
    assert(first.start(*p, actor, 2));
    assert(pool.release(a.ticket) && !pool.release(a.ticket));
    assert(first.advance(*p, {actor, a.ticket.revision, 2, 0, xy[0]}).status ==
           FollowStatus::stale_plan);
    // Unrelated reservations remain usable; no global stall on release.
    assert(second.advance(*q, {{8,1}, b.ticket.revision, 0, 1, xy[1]}).status ==
           FollowStatus::moving);
    const auto same = pool.request(1);
    assert(same.status == GoalRequestStatus::started && same.ticket.slot == a.ticket.slot &&
           same.ticket.revision != a.ticket.revision);
    assert(pool.step(4).status == PoolStepStatus::complete);
    assert(!pool.ready_plan(a.ticket) && pool.ready_plan(same.ticket));

    // Bad graph explicitly invalidates all active reservations/followers.
    Point bad[] = {{0,0},{0,0}};
    assert(!pool.configure(2, bad, nullptr, 0));
    for (auto old : {same,b,d,replacement})
        assert(pool.state(old.ticket) == GoalState::stale && !pool.ready_plan(old.ticket) &&
               !pool.release(old.ticket));
    assert(second.advance(*q, {{8,1}, b.ticket.revision, 1, 2, xy[2]}).status ==
           FollowStatus::stale_plan);
    assert(pool.request(0).status == GoalRequestStatus::unavailable &&
           pool.step(max_nodes).status == PoolStepStatus::idle);
    assert(pool.configure(1, xy, nullptr, 0));
    auto only = pool.request(0);
    assert(only.status == GoalRequestStatus::started);
    r = pool.step(max_nodes);
    assert(r.status == PoolStepStatus::complete && r.settled == 1 && r.completed == 1);
    assert(pool.ready_plan(only.ticket)->query(0).status == RouteStatus::arrived);
}

// All-pairs oracle is deliberately separate from reverse Dijkstra. The
// reference scheduler knows only how many reachable nodes remain in each
// goal field, then checks the exact aggregate work and completion schedule.
void exercise(Node n, const std::vector<Edge>& links, unsigned scenario) {
    std::vector<Point> points(n);
    for (Node i = 0; i < n; ++i) points[i] = {int(i) * 7, int(i % 3) * 5};
    std::vector<std::uint32_t> dist(std::size_t(n)*n, no_distance);
    auto at = [&](Node a, Node b) -> std::uint32_t& { return dist[std::size_t(a)*n+b]; };
    for (Node a = 0; a < n; ++a) at(a,a) = 0;
    for (auto e : links) at(e.from,e.to) = e.cost;
    for (Node k = 0; k < n; ++k)
        for (Node a = 0; a < n; ++a)
            for (Node b = 0; b < n; ++b)
                if (at(a,k) != no_distance && at(k,b) != no_distance)
                    at(a,b) = std::min(at(a,b), at(a,k)+at(k,b));
    GoalPool pool;
    assert(pool.configure(n, points.data(), links.data(), links.size()));
    struct Entry {
        GoalTicket ticket{};
        Node goal = no_node;
        unsigned left = 0;
    };
    std::array<Entry,max_goals> entries{};
    std::vector<GoalTicket> retired;
    unsigned cursor = 0;
    auto check = [&](const Entry& e) {
        assert(e.goal != no_node && !e.left);
        const auto* p = pool.ready_plan(e.ticket);
        assert(p);
        for (Node a = 0; a < n; ++a) {
            const auto route = p->query(a);
            Node next = no_node;
            if (a == e.goal) assert(route.status == RouteStatus::arrived && route.distance == 0);
            else if (at(a,e.goal) == no_distance) assert(route.status == RouteStatus::unreachable);
            else {
                for (auto edge : links)
                    if (edge.from == a && at(edge.to,e.goal) != no_distance &&
                        edge.cost + at(edge.to,e.goal) == at(a,e.goal))
                        next = std::min(next,edge.to);
                assert(next != no_node && route.status == RouteStatus::move);
            }
            assert(route.distance == at(a,e.goal) && route.next == next);
            ++queries;
            mix(a); mix(e.goal); mix(route.distance); mix(route.next);
        }
    };
    auto request = [&](Node goal) {
        unsigned free = max_goals;
        for (unsigned i = 0; i < max_goals; ++i) {
            if (entries[i].goal == goal) {
                const auto r = pool.request(goal);
                assert(r.status == GoalRequestStatus::shared && same_ticket(r.ticket,entries[i].ticket));
                ++shared; return;
            }
            if (free == max_goals && entries[i].goal == no_node) free = i;
        }
        const auto r = pool.request(goal);
        if (free == max_goals) {
            assert(r.status == GoalRequestStatus::full && !r.ticket.owner); return;
        }
        assert(r.status == GoalRequestStatus::started);
        auto& e = entries[free];
        e = {r.ticket, goal, 0};
        for (Node a = 0; a < n; ++a) if (at(a,goal) != no_distance) ++e.left;
        assert(e.left);
    };
    auto retire = [&](unsigned index) {
        auto& e = entries[index];
        if (e.goal == no_node) return;
        assert(pool.release(e.ticket));
        retired.push_back(e.ticket);
        e = {};
    };
    auto step = [&](unsigned budget) {
        unsigned work = 0, done = 0;
        // A separate model of cyclic servicing with remaining-work counters.
        for (unsigned unit = 0; unit < budget; ++unit) {
            unsigned selected = max_goals;
            for (unsigned i = 0; i < max_goals; ++i) {
                unsigned j = (cursor+i)%max_goals;
                if (entries[j].left) { selected=j; break; }
            }
            if (selected == max_goals) break;
            cursor = (selected+1)%max_goals;
            ++work;
            if (!--entries[selected].left) ++done;
        }
        bool pending = false;
        for (auto& e : entries) pending |= e.left != 0;
        auto actual = pool.step(budget);
        assert(actual.settled == work && actual.completed == done);
        assert(actual.status == (!work ? PoolStepStatus::idle :
                                 pending ? PoolStepStatus::working : PoolStepStatus::complete));
        ++calls; settlements += work; completed += done;
        mix(scenario); mix(budget); mix(work); mix(done);
        for (auto& e : entries) if (e.goal != no_node) {
            assert(pool.state(e.ticket) == (e.left ? GoalState::planning : GoalState::ready));
            if (e.left) assert(!pool.ready_plan(e.ticket));
            else check(e);
        }
        for (auto old : retired)
            assert(pool.state(old) == GoalState::stale && !pool.ready_plan(old));
    };
    // Fill capacity and allow exact completion, then mix churn, sharing and
    // constrained budgets. Final drain must finish all surviving fields.
    for (Node goal = 0; goal < max_goals && goal < n; ++goal) request(goal);
    for (unsigned i = 0; i < max_goals; ++i) step(max_nodes);
    for (unsigned k = 0; k < 80; ++k) {
        if (k % 3 == 0) retire(word() % max_goals);
        request(static_cast<Node>(word() % n));
        step(1 + word() % 19);
    }
    for (unsigned i = 0; i < max_goals; ++i) step(max_nodes);
    for (auto& e : entries) if (e.goal != no_node) assert(!e.left);
}
}

int main() {
    faults();
    exercise(12, {}, 0);
    for (unsigned g = 1; g <= 24; ++g) {
        Node n = static_cast<Node>(5 + word()%28);
        std::vector<Edge> edges;
        for (Node a = 0; a < n; ++a)
            for (Node b = 0; b < n; ++b)
                if (a != b && word()%100 < g*3 && edges.size() < max_edges)
                    edges.push_back({a,b,static_cast<std::uint16_t>(1+word()%127)});
        exercise(n,edges,g);
    }
    std::vector<Edge> full;
    for (Node a=0; a<max_nodes; ++a)
        for (Node d=1; d<=4; ++d)
            full.push_back({a,static_cast<Node>((a+d)%max_nodes),UINT16_MAX});
    exercise(max_nodes,full,25);
    assert(calls == 2288 && settlements == 14554 && completed == 736 &&
           queries == 150190 && shared == 445 && digest == UINT64_C(0x92f0a29203d180ff));
    std::cout << "PASS: " << calls << " pool steps, " << settlements << " settlements, "
              << completed << " completed fields, " << queries << " oracle queries, "
              << shared << " shared requests; digest=" << std::hex << digest << std::dec
              << "\ngoal_pool_bytes=" << sizeof(GoalPool) << " (host or emulator ABI)\n";
}
