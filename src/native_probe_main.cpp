// Standalone Free60 homebrew candidate only. Never linked into a retail title.
// Original main requests no persistent storage writes, networking, keys,
// executable patching or clock changes. Public SDK display/exit may interact
// with hardware and existing launcher storage; see M2l lifecycle review.
#include "bf3xenon/standalone_probe.hpp"
#include <console/console.h>
#include <xenos/xenos.h>
#include <time/time.h>
#include <new>

namespace {
bool screen(void*, const char* bytes, std::size_t size) noexcept {
    for (std::size_t i=0;i<size;++i) {
        if (bytes[i]=='\n') console_putch('\r');
        console_putch(bytes[i]);
    }
    return true; // console_putch has no failure receipt; capture is external
}
alignas(xenon::standalone::Workspace)
static unsigned char storage[sizeof(xenon::standalone::Workspace)];
}

int main() {
    if (!xenos_is_initialized()) xenos_init(VIDEO_MODE_AUTO);
    console_init();
    unsigned width=0,height=0;
    console_get_dimensions(&width,&height);
    console_clrscr();
    // Fifteen short lines, with space left for a human-readable bottom marker.
    if (width<41 || height<17) {
        constexpr char message[]="BXH4 DISPLAY TOO SMALL\n";
        screen(nullptr,message,sizeof(message)-1);
        delay(20);
        return 7;
    }
    auto* w=::new(storage) xenon::standalone::Workspace{};
    const auto status=xenon::standalone::run(*w,screen,nullptr);
    // Hold the bounded result on-screen before normal upstream CRT exit.
    // Upstream libxenon exit may reload XeLL or reboot; no custom boot writes.
    delay(20);
    return static_cast<int>(status);
}
