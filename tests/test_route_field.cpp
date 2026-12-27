#include "bf3xenon/route_field.hpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <cstdint>
#include <iostream>
#include <limits>
#include <vector>

using namespace xenon::nav;

namespace {
using Matrix = std::array<std::array<std::uint32_t, max_nodes>, max_nodes>;
std::uint64_t digest = UINT64_C(14695981039346656037);
std::uint64_t fields = 0, checked_routes = 0, settled_nodes = 0, checked_hops = 0;
std::uint32_t rng = 0x913bcad7u;

std::uint32_t random_word() {
    rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
    return rng;
}
void mix(std::uint32_t x) {
    for (unsigned i = 0; i < 4; ++i) {
        digest ^= (x >> (8 * i)) & 255u;
        digest *= UINT64_C(1099511628211);
    }
}
bool equal(Route a, Route b) {
    return a.status == b.status && a.next == b.next && a.distance == b.distance;
}

// Independent all-pairs dynamic-programming oracle, no heap, frontier,
// incoming-edge list or incremental planning state shared with production.
Matrix oracle(std::size_t n, const std::vector<Edge>& edges) {
    Matrix d{};
    for (auto& row : d) row.fill(no_distance);
    for (std::size_t i = 0; i < n; ++i) d[i][i] = 0;
    for (Edge e : edges) d[e.from][e.to] = e.cost;
    for (std::size_t k = 0; k < n; ++k)
        for (std::size_t i = 0; i < n; ++i) {
            if (d[i][k] == no_distance) continue;
            for (std::size_t j = 0; j < n; ++j)
                if (d[k][j] != no_distance)
                    d[i][j] = std::min(d[i][j], d[i][k] + d[k][j]);
        }
    return d;
}
Route expected(const Matrix& d, const std::vector<Edge>& edges, Node start, Node goal) {
    if (start == goal) return {RouteStatus::arrived, no_node, 0};
    if (d[start][goal] == no_distance)
        return {RouteStatus::unreachable, no_node, no_distance};
    Node next = no_node;
    for (Edge e : edges)
        if (e.from == start && d[e.to][goal] != no_distance &&
            e.cost + d[e.to][goal] == d[start][goal])
            next = std::min(next, e.to);
    assert(next != no_node);
    return {RouteStatus::move, next, d[start][goal]};
}

void verify_field(RouteField& f, const Matrix& d, const std::vector<Edge>& edges,
                  Node n, Node goal, unsigned schedule) {
    assert(f.begin(goal));
    assert(f.state() == FieldState::planning);
    assert(f.query(goal).status == RouteStatus::not_ready);
    assert(f.step(0).status == StepStatus::invalid_budget);
    assert(f.step(max_nodes + 1).status == StepStatus::invalid_budget);
    std::uint32_t total = 0, calls = 0;
    while (f.state() == FieldState::planning) {
        const std::size_t budget = schedule == 0 ? 1 : schedule == 1 ? 3 :
                                   schedule == 2 ? max_nodes : 1 + (calls % 11);
        const StepResult r = f.step(budget);
        assert(r.settled > 0 && r.settled <= budget);
        total += r.settled;
        assert(++calls <= n && total <= n);
        if (r.status == StepStatus::working) {
            assert(r.settled == budget);
            assert(f.state() == FieldState::planning);
            assert(f.query(goal).status == RouteStatus::not_ready);
        } else {
            assert(r.status == StepStatus::complete && f.state() == FieldState::ready);
        }
    }
    const auto done = f.step(1);
    assert(done.status == StepStatus::complete && done.settled == 0);
    std::uint32_t reachable = 0;
    for (Node start = 0; start < n; ++start) {
        const Route r = f.query(start), ref = expected(d, edges, start, goal);
        assert(equal(r, ref));
        ++checked_routes;
        mix(start); mix(goal); mix(static_cast<std::uint32_t>(r.status));
        mix(r.next); mix(r.distance);
        if (r.status == RouteStatus::unreachable) continue;
        ++reachable;
        // Every chosen edge must exist; repeated next hops must decrease the
        // remaining cost exactly and arrive with no loops or skipped nodes.
        Node pos = start;
        std::uint32_t hops = 0, cost = 0;
        while (pos != goal) {
            const Route cur = f.query(pos);
            assert(cur.status == RouteStatus::move && cur.next < n);
            auto e = std::find_if(edges.begin(), edges.end(), [&](Edge x) {
                return x.from == pos && x.to == cur.next;
            });
            assert(e != edges.end());
            const Route after = f.query(cur.next);
            assert(after.distance < cur.distance && after.distance + e->cost == cur.distance);
            cost += e->cost;
            pos = cur.next;
            assert(++hops < n);
        }
        assert(f.query(pos).status == RouteStatus::arrived && cost == r.distance);
        checked_hops += hops;
    }
    assert(total == reachable);
    assert(f.query(n).status == RouteStatus::invalid_start);
    assert(f.query(no_node).status == RouteStatus::invalid_start);
    settled_nodes += total;
    ++fields;
}

// Graph enumeration order, caller-owned storage lifetime, and time slicing
// must not change the results. All verification uses the original graph.
void verify_graph(Node n, const std::vector<Edge>& edges, bool every_goal = true) {
    const Matrix d = oracle(n, edges);
    auto shuffled = edges;
    RouteField f;
    for (unsigned schedule = 0; schedule != 4; ++schedule) {
        if (schedule == 1) std::reverse(shuffled.begin(), shuffled.end());
        if (schedule == 2)
            for (std::size_t i = shuffled.size(); i > 1; --i)
                std::swap(shuffled[i - 1], shuffled[random_word() % i]);
        assert(f.configure(n, shuffled.data(), shuffled.size()));
        assert(f.state() == FieldState::idle);
        assert(f.step(1).status == StepStatus::not_started);
        auto saved = shuffled;
        // Mutating caller's edge storage after configuration is harmless.
        std::fill(shuffled.begin(), shuffled.end(), Edge{no_node, no_node, 0});
        if (every_goal) {
            for (Node goal = 0; goal < n; ++goal)
                verify_field(f, d, edges, n, goal, schedule);
        } else {
            for (Node goal : {Node{0}, static_cast<Node>(n / 2), static_cast<Node>(n - 1)})
                verify_field(f, d, edges, n, goal, schedule);
        }
        shuffled.swap(saved);
    }
}

void fault_and_replan_tests() {
    RouteField f;
    assert(!f.begin(0));
    assert(f.state() == FieldState::unconfigured);
    assert(f.step(1).status == StepStatus::not_started);
    assert(f.query(0).status == RouteStatus::invalid_start);
    // Equal-cost branches, deterministic lowest successor, fallback after
    // dropping an edge, partial field revoked on begin/reconfigure.
    const Edge valid[] = {{0, 1, 2}, {1, 3, 3}, {0, 2, 1}, {2, 3, 4}};
    assert(f.configure(4, valid, 4));
    assert(f.begin(3));
    assert(f.step(1).status == StepStatus::working);
    assert(f.query(0).status == RouteStatus::not_ready);
    assert(!f.begin(4));
    assert(f.state() == FieldState::idle);
    assert(f.step(1).status == StepStatus::not_started);
    assert(f.begin(3) && f.step(max_nodes).status == StepStatus::complete);
    assert(equal(f.query(0), {RouteStatus::move, 1, 5}));
    const Edge alternate[] = {{0, 2, 1}, {2, 3, 4}};
    assert(f.configure(4, alternate, 2));
    assert(f.query(0).status == RouteStatus::not_ready);
    assert(f.begin(3) && f.step(max_nodes).status == StepStatus::complete);
    assert(equal(f.query(0), {RouteStatus::move, 2, 5}));
    assert(f.step(0).status == StepStatus::invalid_budget);
    assert(equal(f.query(0), {RouteStatus::move, 2, 5}));
    assert(!f.begin(no_node));
    assert(f.state() == FieldState::idle && f.query(0).status == RouteStatus::not_ready);
    assert(f.begin(3) && f.step(1).status == StepStatus::working);
    assert(!f.configure(4, nullptr, 1)); // invalidate a partial computation too
    assert(f.state() == FieldState::unconfigured && !f.begin(3));
    // Explicit rejection, including invalid edges preceded by valid data.
    const Edge malformed[][2] = {
        {{0, 1, 2}, {0, 1, 3}}, // duplicate
        {{0, 1, 2}, {2, 2, 3}}, // self
        {{0, 1, 2}, {2, 3, 0}}, // zero cost
        {{0, 1, 2}, {4, 3, 2}}, // source bounds
        {{0, 1, 2}, {2, 4, 2}}, // destination bounds
        {{0, 1, 2}, {no_node, 3, 2}}
    };
    const auto reject = [&](std::size_t n, const Edge* p, std::size_t count) {
        assert(f.configure(4, valid, 4));
        assert(f.begin(3) && f.step(max_nodes).status == StepStatus::complete);
        assert(!f.configure(n, p, count));
        assert(f.state() == FieldState::unconfigured);
        assert(f.query(0).status == RouteStatus::invalid_start);
        assert(!f.begin(3) && f.step(1).status == StepStatus::not_started);
    };
    for (const auto& e : malformed) reject(4, e, 2);
    reject(0, valid, 4); reject(max_nodes + 1, valid, 4);
    reject(4, valid, max_edges + 1);
    reject(4, valid, std::numeric_limits<std::size_t>::max());
    reject(4, nullptr, 1);
    assert(f.configure(1, nullptr, 0));
    assert(f.begin(0) && f.step(1).status == StepStatus::complete);
    assert(equal(f.query(0), {RouteStatus::arrived, no_node, 0}));
}
}

int main() {
    fault_and_replan_tests();
    verify_graph(1, {});
    verify_graph(8, {}); // isolated goals
    verify_graph(5, {{0,1,1},{1,4,4},{0,2,3},{2,4,2},{1,2,1},{2,1,1}});
    verify_graph(7, {{0,1,1},{1,2,1},{2,0,1},{3,4,2},{5,6,3}});
    for (unsigned g = 0; g < 80; ++g) {
        const Node n = static_cast<Node>(2 + random_word() % 31);
        std::vector<Edge> edges;
        const unsigned threshold = (g % 8 + 1) * 12;
        for (Node a = 0; a < n; ++a)
            for (Node b = 0; b < n; ++b)
                if (a != b && random_word() % 100 < threshold && edges.size() < max_edges)
                    edges.push_back({a, b, static_cast<std::uint16_t>(1 + random_word() % 31)});
        verify_graph(n, edges);
    }
    std::vector<Edge> chain, full;
    for (Node a = 0; a + 1u < max_nodes; ++a)
        chain.push_back({a, static_cast<Node>(a + 1), UINT16_MAX});
    verify_graph(max_nodes, chain, false); // maximum simple-path cost
    for (Node a = 0; a < max_nodes; ++a)
        for (Node delta = 1; delta <= 4; ++delta)
            full.push_back({a, static_cast<Node>((a + delta) % max_nodes), UINT16_MAX});
    assert(full.size() == max_edges);
    verify_graph(max_nodes, full, false); // full edge and node capacity
    assert(fields == 6108 && checked_routes == 142788 && settled_nodes == 130796 &&
           checked_hops == 387316 && digest == UINT64_C(0xde7167f8fd733355));
    std::cout << "PASS: " << fields << " completed fields, " << checked_routes
              << " oracle-matched starts, " << settled_nodes << " settled nodes, "
              << checked_hops << " checked path hops; digest=" << std::hex << digest
              << std::dec << "\nroute_field_bytes=" << sizeof(RouteField)
              << " (host or emulator ABI; not native console measurement)\n";
}
