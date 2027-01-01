#include "bf3xenon/standalone_probe.hpp"

namespace xenon::standalone {
namespace {
constexpr char hex[] = "0123456789abcdef";
template<std::size_t N>
bool line(WriteLine sink, void* context, const char (&s)[N]) noexcept {
    return sink(context, s, N - 1);
}
bool record(WriteLine sink, void* context, char tag, unsigned index,
            const std::uint8_t* bytes) noexcept {
    // Exactly 16 bytes per line; 40 characters plus newline.
    char s[41] = {'B','X','H','4',' ',tag,static_cast<char>('0' + index),' '};
    for (unsigned i = 0; i < 16; ++i) {
        s[8 + 2 * i] = hex[bytes[i] >> 4];
        s[9 + 2 * i] = hex[bytes[i] & 15];
    }
    s[40] = '\n';
    return sink(context, s, sizeof(s));
}
Status finish(WriteLine sink, void* context, Status status) noexcept {
    char s[] = "BXH4 END 00\n";
    const auto code = static_cast<unsigned>(status);
    s[9] = hex[code >> 4]; s[10] = hex[code & 15];
    return sink(context, s, sizeof(s) - 1) ? status : Status::output_failed;
}
template<std::size_t N>
bool filled(const std::array<std::uint8_t, N>& a, std::uint8_t value) noexcept {
    for (auto b : a) if (b != value) return false;
    return true;
}
template<std::size_t N>
bool guards(const std::array<std::uint8_t, N>& a) noexcept {
    return a.front() == 0xcd && a.back() == 0xcd;
}
template<std::size_t N>
bool match(const std::uint8_t* p, const std::array<std::uint8_t, N>& a) noexcept {
    for (std::size_t i = 0; i < N; ++i) if (p[i] != a[i]) return false;
    return true;
}
template<std::size_t N>
bool emit(WriteLine sink, void* context, char tag,
          const std::array<std::uint8_t, N>& guarded) noexcept {
    static_assert(N >= 18 && (N - 2) % 16 == 0 && (N - 2) / 16 <= 10);
    for (unsigned i = 0; i < (N - 2) / 16; ++i)
        if (!record(sink, context, tag, i, guarded.data() + 1 + i * 16)) return false;
    return true;
}

bool architecture(std::array<std::uint8_t, arch::report_bytes + 2>& a) noexcept {
    a.fill(0xcd);
    if (arch::bx_probe_entry(a.data()+1, arch::report_bytes-1) != arch::Status::invalid ||
        !filled(a, 0xcd)) return false;
    if (arch::bx_probe_entry(a.data()+1, arch::report_bytes) != arch::Status::ok ||
        !guards(a)) return false;
    constexpr std::array<std::uint8_t, 32> golden{{
        0x12,0x34,0x56,0x78,0xb7,0x91,0xf3,0xdd,0x8a,0xcf,0x13,0x57,0x9b,0xde,0x02,0x46,
        0x29,0x06,0x8d,0x11,0x2d,0x5c,0xd4,0xd3,0x12,0x34,0x56,0x78,0x00,0x00,0x00,0x01}};
    const auto* p=a.data()+1;
    return p[0]=='B' && p[1]=='X' && p[2]=='A' && p[3]=='1' && p[4]==1 &&
           (p[5]==1 || p[5]==2) && p[6]==sizeof(void*) && p[7]==sizeof(long) &&
           match(p+16, golden);
}
bool workload(Workspace& w, std::array<std::uint8_t, portable::workload_report_bytes+2>& a) noexcept {
    using portable::WorkloadStatus;
    constexpr auto size = sizeof(portable::WorkloadWorkspace);
    w.raw.fill(0xcd);
    a.fill(0xcd);
    // Calling into undersized, unaligned or overlapping storage must not mutate it.
    if (portable::bx_workload_entry(w.raw.data(), size-1, a.data()+1, a.size()-2) != WorkloadStatus::invalid ||
        portable::bx_workload_entry(w.raw.data()+1, size, a.data()+1, a.size()-2) != WorkloadStatus::invalid ||
        portable::bx_workload_entry(w.raw.data(), size, w.raw.data()+1, a.size()-2) != WorkloadStatus::invalid ||
        !filled(w.raw, 0xcd) || !filled(a, 0xcd)) return false;
    if (portable::bx_workload_entry(w.raw.data(), size, a.data()+1, a.size()-2) != WorkloadStatus::ok ||
        !guards(a) || w.raw.back() != 0xcd) return false;
    auto second = a;
    second.fill(0xcd);
    if (portable::bx_workload_entry(w.raw.data(), size, second.data()+1, second.size()-2) != WorkloadStatus::ok ||
        a != second || w.raw.back() != 0xcd) return false;
    // Canonical part of BXP1; its layout sizes are intentionally ABI-dependent.
    constexpr std::array<std::uint8_t,40> golden{{
        0,0,1,0,0,0,7,0,0,0,0,208,0,0,1,208,
        0xcb,0x5d,0xc9,0x1e,0xf6,0xd2,0x1b,0xfc,
        0xcc,0xaf,0x2c,0x08,0x93,0x6e,0x3a,0x18,
        0xd1,0xcc,0x8d,0x49,0x01,0x5d,0x00,0x8a}};
    const auto* p=a.data()+1;
    return p[0]=='B' && p[1]=='X' && p[2]=='P' && p[3]=='1' && p[4]==1 &&
           p[5]==0 && p[6]==0 && p[7]==0 && match(p+24,golden);
}
bool navigation(Workspace& w, std::array<std::uint8_t,18>& a) noexcept {
    using namespace nav;
    constexpr Point points[] = {{0,0},{10,0},{10,10},{20,10},{-10,0}};
    constexpr Edge edges[] = {{0,1,1},{1,2,1},{2,3,1},{0,2,5}};
    if (!w.plan.configure(5,points,edges,4) || !w.plan.begin(3)) return false;
    const auto p1=w.plan.step(2), p2=w.plan.step(2);
    if (p1.status!=StepStatus::working || p2.status!=StepStatus::complete ||
        p1.settled!=2 || p2.settled!=2 || !w.plan.ready()) return false;
    const auto route=w.plan.query(0), isolated=w.plan.query(4);
    if (route.status!=RouteStatus::move || route.next!=1 || route.distance!=3 ||
        isolated.status!=RouteStatus::unreachable) return false;
    const ActorKey actor{1,1}, replacement{1,2};
    if (!w.follower.start(w.plan,actor,0,{0,1,4})) return false;
    struct Check { Node node; Point pos; FollowStatus status; Node target; std::int16_t x,y; };
    constexpr Check checks[] = {
        {0,points[0],FollowStatus::moving,1,32767,0},
        {0,points[1],FollowStatus::awaiting_node,1,0,0},
        {1,points[1],FollowStatus::moving,2,0,32767},
        {1,points[2],FollowStatus::awaiting_node,2,0,0},
        {2,points[2],FollowStatus::moving,3,32767,0},
        {2,points[3],FollowStatus::awaiting_node,3,0,0},
        {3,points[3],FollowStatus::arrived,no_node,0,0},
        {3,points[3],FollowStatus::arrived,no_node,0,0}
    };
    unsigned moves=0, waits=0, stops=0;
    const auto revision=w.plan.revision();
    for (unsigned t=0;t<sizeof(checks)/sizeof(checks[0]);++t) {
        const auto c=checks[t];
        const auto m=w.follower.advance(w.plan,{actor,revision,t,c.node,c.pos});
        if (m.status!=c.status || m.target!=c.target || m.axis_x!=c.x || m.axis_y!=c.y) return false;
        if (c.status==FollowStatus::moving || c.status==FollowStatus::awaiting_node) {
            if (m.actor.slot!=actor.slot || m.actor.generation!=actor.generation ||
                m.revision!=revision || m.tick!=t) return false;
            if(c.status==FollowStatus::moving) ++moves; else ++waits;
        } else ++stops;
    }
    if (!w.follower.start(w.plan,replacement,9,{0,1,4})) return false;
    auto rejected=w.follower.advance(w.plan,{actor,revision,9,0,points[0]});
    if (rejected.status!=FollowStatus::invalid_observation || rejected.axis_x || rejected.axis_y) return false;
    ++stops;
    if (!w.follower.start(w.plan,replacement,9,{0,1,4}) || !w.plan.begin(2)) return false;
    rejected=w.follower.advance(w.plan,{replacement,revision,9,0,points[0]});
    if (rejected.status!=FollowStatus::stale_plan || rejected.axis_x || rejected.axis_y) return false;
    ++stops;
    a.fill(0); a.front()=a.back()=0xcd;
    auto* r=a.data()+1;
    r[0]='B';r[1]='X';r[2]='N';r[3]='1';r[4]=1;
    r[5]=static_cast<std::uint8_t>(p1.settled+p2.settled);
    r[6]=static_cast<std::uint8_t>(moves);r[7]=static_cast<std::uint8_t>(waits);
    r[8]=static_cast<std::uint8_t>(stops);r[9]=1; // verified isolated route
    return true;
}
}

Status run(Workspace& w, WriteLine sink, void* context) noexcept {
    if (!sink) return Status::invalid_sink;
    if (!line(sink,context,"BXH4 BEGIN\n")) return Status::output_failed;
    std::array<std::uint8_t,arch::report_bytes+2> a{};
    if (!architecture(a)) return finish(sink,context,Status::architecture_failed);
    if (!emit(sink,context,'A',a)) return Status::output_failed;
    std::array<std::uint8_t,portable::workload_report_bytes+2> p{};
    if (!workload(w,p)) return finish(sink,context,Status::workload_failed);
    if (!emit(sink,context,'W',p)) return Status::output_failed;
    std::array<std::uint8_t,18> n{};
    if (!navigation(w,n)) return finish(sink,context,Status::navigation_failed);
    if (!emit(sink,context,'N',n)) return Status::output_failed;
    if (!motion_probe::run(w.motion)) return finish(sink,context,Status::motion_failed);
    std::uint8_t m[motion_probe::report_bytes]{};
    motion_probe::encode(w.motion.counts,m);
    for (unsigned i=0;i<sizeof(m)/16;++i)
        if (!record(sink,context,'M',i,m+i*16)) return Status::output_failed;
    std::uint8_t c[motion_probe::control_report_bytes]{};
    motion_probe::encode_controls(w.motion.counts,c);
    for (unsigned i=0;i<sizeof(c)/16;++i)
        if (!record(sink,context,'C',i,c+i*16)) return Status::output_failed;
    return finish(sink,context,Status::ok);
}
}
