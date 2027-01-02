CXX ?= c++
CPPFLAGS += -Iinclude
CXXFLAGS ?= -O2 -g
CXXFLAGS += -std=c++17 -Wall -Wextra -Wpedantic
BUILD := build

.PHONY: all test test-json bench pipeline-bench arch-object arch-link workload-object workload-link adapter-object portable-probes clean
all: $(BUILD)/xex-inspect $(BUILD)/bot-bench $(BUILD)/pipeline-bench

$(BUILD):
	mkdir -p $@

$(BUILD)/xex-inspect: src/main.cpp src/xex.cpp include/bf3xenon/xex.hpp | $(BUILD)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) src/main.cpp src/xex.cpp $(LDFLAGS) -o $@

$(BUILD)/test-xex: tests/test_xex.cpp src/xex.cpp include/bf3xenon/xex.hpp | $(BUILD)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) tests/test_xex.cpp src/xex.cpp $(LDFLAGS) -o $@

$(BUILD)/test-bot: tests/test_bot.cpp src/bot_policy.cpp include/bf3xenon/bot_policy.hpp | $(BUILD)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) tests/test_bot.cpp src/bot_policy.cpp $(LDFLAGS) -o $@

BOT_SRCS := src/bot_policy.cpp src/bot_scheduler.cpp src/synthetic_workload.cpp
BOT_HEADERS := include/bf3xenon/bot_policy.hpp include/bf3xenon/bot_scheduler.hpp include/bf3xenon/synthetic_workload.hpp

$(BUILD)/test-scheduler: tests/test_scheduler.cpp $(BOT_SRCS) $(BOT_HEADERS) | $(BUILD)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) tests/test_scheduler.cpp $(BOT_SRCS) $(LDFLAGS) -o $@

$(BUILD)/bot-bench: src/bot_bench.cpp $(BOT_SRCS) $(BOT_HEADERS) | $(BUILD)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) src/bot_bench.cpp $(BOT_SRCS) $(LDFLAGS) -o $@

bench: $(BUILD)/bot-bench
	./$(BUILD)/bot-bench

PORTABLE_SRCS := src/snapshot.cpp
PORTABLE_HEADERS := include/bf3xenon/snapshot.hpp include/bf3xenon/spsc_queue.hpp

$(BUILD)/test-portable: tests/test_portable.cpp $(BOT_SRCS) $(BOT_HEADERS) $(PORTABLE_SRCS) $(PORTABLE_HEADERS) | $(BUILD)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -pthread tests/test_portable.cpp $(BOT_SRCS) $(PORTABLE_SRCS) $(LDFLAGS) -o $@

PIPELINE_SRCS := src/frame_pipeline.cpp
PIPELINE_HEADERS := include/bf3xenon/frame_pipeline.hpp

$(BUILD)/test-pipeline: tests/test_pipeline.cpp $(BOT_SRCS) $(BOT_HEADERS) $(PORTABLE_SRCS) $(PORTABLE_HEADERS) $(PIPELINE_SRCS) $(PIPELINE_HEADERS) | $(BUILD)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -pthread tests/test_pipeline.cpp $(BOT_SRCS) $(PORTABLE_SRCS) $(PIPELINE_SRCS) $(LDFLAGS) -o $@

$(BUILD)/pipeline-bench: src/pipeline_bench.cpp $(BOT_SRCS) $(BOT_HEADERS) $(PORTABLE_SRCS) $(PORTABLE_HEADERS) $(PIPELINE_SRCS) $(PIPELINE_HEADERS) | $(BUILD)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -pthread src/pipeline_bench.cpp $(BOT_SRCS) $(PORTABLE_SRCS) $(PIPELINE_SRCS) $(LDFLAGS) -o $@

ADAPTER_SRCS := src/match_adapter.cpp
ADAPTER_HEADERS := include/bf3xenon/match_adapter.hpp
CONFORMANCE_SRCS := src/provider_conformance.cpp
CONFORMANCE_HEADERS := include/bf3xenon/provider_conformance.hpp

$(BUILD)/test-match-adapter: tests/test_match_adapter.cpp $(ADAPTER_SRCS) $(ADAPTER_HEADERS) $(BOT_SRCS) $(BOT_HEADERS) $(PORTABLE_SRCS) $(PORTABLE_HEADERS) $(PIPELINE_SRCS) $(PIPELINE_HEADERS) | $(BUILD)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) tests/test_match_adapter.cpp $(ADAPTER_SRCS) $(BOT_SRCS) $(PORTABLE_SRCS) $(PIPELINE_SRCS) $(LDFLAGS) -o $@

$(BUILD)/test-provider-conformance: tests/test_provider_conformance.cpp $(CONFORMANCE_SRCS) $(CONFORMANCE_HEADERS) $(ADAPTER_SRCS) $(ADAPTER_HEADERS) $(BOT_SRCS) $(BOT_HEADERS) $(PORTABLE_SRCS) $(PORTABLE_HEADERS) $(PIPELINE_SRCS) $(PIPELINE_HEADERS) | $(BUILD)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) tests/test_provider_conformance.cpp $(CONFORMANCE_SRCS) $(ADAPTER_SRCS) $(BOT_SRCS) $(PORTABLE_SRCS) $(PIPELINE_SRCS) $(LDFLAGS) -o $@

NAV_SRCS := src/route_field.cpp
NAV_HEADERS := include/bf3xenon/route_field.hpp

$(BUILD)/test-route-field: tests/test_route_field.cpp $(NAV_SRCS) $(NAV_HEADERS) | $(BUILD)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) tests/test_route_field.cpp $(NAV_SRCS) $(LDFLAGS) -o $@

FOLLOW_SRCS := src/route_follow.cpp
FOLLOW_HEADERS := include/bf3xenon/route_follow.hpp

$(BUILD)/test-route-follow: tests/test_route_follow.cpp $(FOLLOW_SRCS) $(FOLLOW_HEADERS) $(NAV_SRCS) $(NAV_HEADERS) | $(BUILD)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) tests/test_route_follow.cpp $(FOLLOW_SRCS) $(NAV_SRCS) $(LDFLAGS) -o $@

GOAL_SRCS := src/goal_pool.cpp
GOAL_HEADERS := include/bf3xenon/goal_pool.hpp

$(BUILD)/test-goal-pool: tests/test_goal_pool.cpp $(GOAL_SRCS) $(GOAL_HEADERS) $(FOLLOW_SRCS) $(FOLLOW_HEADERS) $(NAV_SRCS) $(NAV_HEADERS) | $(BUILD)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) tests/test_goal_pool.cpp $(GOAL_SRCS) $(FOLLOW_SRCS) $(NAV_SRCS) $(LDFLAGS) -o $@

MOTION_SRCS := src/motion_bridge.cpp
MOTION_HEADERS := include/bf3xenon/motion_bridge.hpp
MOTION_PROBE_SRCS := src/motion_probe.cpp
MOTION_PROBE_HEADERS := include/bf3xenon/motion_probe.hpp
MOTION_DEPS := $(MOTION_PROBE_SRCS) $(MOTION_PROBE_HEADERS) $(MOTION_SRCS) $(MOTION_HEADERS) $(GOAL_SRCS) $(GOAL_HEADERS) $(FOLLOW_SRCS) $(FOLLOW_HEADERS) $(NAV_SRCS) $(NAV_HEADERS) $(ADAPTER_SRCS) $(ADAPTER_HEADERS) $(BOT_SRCS) $(BOT_HEADERS) $(PORTABLE_SRCS) $(PORTABLE_HEADERS) $(PIPELINE_SRCS) $(PIPELINE_HEADERS)

$(BUILD)/test-motion-bridge: tests/test_motion_bridge.cpp $(MOTION_DEPS) | $(BUILD)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) tests/test_motion_bridge.cpp $(MOTION_PROBE_SRCS) $(MOTION_SRCS) $(GOAL_SRCS) $(FOLLOW_SRCS) $(NAV_SRCS) $(ADAPTER_SRCS) $(BOT_SRCS) $(PORTABLE_SRCS) $(PIPELINE_SRCS) $(LDFLAGS) -o $@

DIAGNOSTIC_SRCS := src/diagnostic.cpp
DIAGNOSTIC_HEADERS := include/bf3xenon/diagnostic.hpp

$(BUILD)/test-diagnostic: tests/test_diagnostic.cpp $(BOT_SRCS) $(BOT_HEADERS) $(PORTABLE_SRCS) $(PORTABLE_HEADERS) $(PIPELINE_SRCS) $(PIPELINE_HEADERS) $(DIAGNOSTIC_SRCS) $(DIAGNOSTIC_HEADERS) | $(BUILD)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) tests/test_diagnostic.cpp $(BOT_SRCS) $(PORTABLE_SRCS) $(PIPELINE_SRCS) $(DIAGNOSTIC_SRCS) $(LDFLAGS) -o $@

pipeline-bench: $(BUILD)/pipeline-bench
	./$(BUILD)/pipeline-bench

# Independent freestanding probe: a relocatable object, never a console image.
ARCH_SRCS := src/arch_probe.cpp
ARCH_ENTRY := src/arch_entry.cpp
ARCH_HEADERS := include/bf3xenon/arch_probe.hpp
ARCHFLAGS ?=
ARCH_FREESTANDING := -ffreestanding -fno-exceptions -fno-rtti -fno-stack-protector -fno-unwind-tables -fno-asynchronous-unwind-tables

$(BUILD)/arch-probe.o: $(ARCH_SRCS) $(ARCH_HEADERS) | $(BUILD)
	$(CXX) $(CPPFLAGS) -O2 -std=c++17 -Wall -Wextra -Wpedantic $(ARCH_FREESTANDING) -fno-pic -fno-pie $(ARCHFLAGS) -c $(ARCH_SRCS) -o $@

arch-object: $(BUILD)/arch-probe.o

$(BUILD)/arch-entry.o: $(ARCH_ENTRY) $(ARCH_HEADERS) | $(BUILD)
	$(CXX) $(CPPFLAGS) -O2 -std=c++17 -Wall -Wextra -Wpedantic $(ARCH_FREESTANDING) -fno-pic -fno-pie $(ARCHFLAGS) -c $(ARCH_ENTRY) -o $@

# Static link experiment only; no operating-system entry protocol or runtime.
# PPC64 ELFv1 needs a different entry descriptor contract; do not use this script.
$(BUILD)/arch-probe-link.elf: $(BUILD)/arch-probe.o $(BUILD)/arch-entry.o src/arch_link.ld
	$(CXX) $(ARCHFLAGS) -nostdlib -nostartfiles -nodefaultlibs -no-pie -Wl,-T,src/arch_link.ld -Wl,--build-id=none -Wl,--no-undefined $(BUILD)/arch-probe.o $(BUILD)/arch-entry.o -o $@

arch-link: $(BUILD)/arch-probe-link.elf

WORKLOAD_SRCS := $(BOT_SRCS) $(PORTABLE_SRCS) $(PIPELINE_SRCS) $(DIAGNOSTIC_SRCS) src/workload_probe.cpp
WORKLOAD_HEADERS := $(BOT_HEADERS) $(PORTABLE_HEADERS) $(PIPELINE_HEADERS) $(DIAGNOSTIC_HEADERS) include/bf3xenon/workload_probe.hpp
WORKLOAD_OBJS := $(patsubst src/%.cpp,$(BUILD)/workload/%.o,$(WORKLOAD_SRCS))

STANDALONE_SRCS := src/standalone_probe.cpp
STANDALONE_HEADERS := include/bf3xenon/standalone_probe.hpp
STANDALONE_DEPS := $(MOTION_DEPS) $(STANDALONE_SRCS) $(STANDALONE_HEADERS) $(WORKLOAD_SRCS) $(WORKLOAD_HEADERS) $(ARCH_SRCS) $(ARCH_ENTRY) $(ARCH_HEADERS) $(NAV_SRCS) $(NAV_HEADERS) $(FOLLOW_SRCS) $(FOLLOW_HEADERS)

$(BUILD)/test-standalone: tests/test_standalone_probe.cpp $(STANDALONE_DEPS) | $(BUILD)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) tests/test_standalone_probe.cpp $(STANDALONE_SRCS) $(WORKLOAD_SRCS) $(ARCH_SRCS) $(ARCH_ENTRY) $(NAV_SRCS) $(FOLLOW_SRCS) $(GOAL_SRCS) $(MOTION_SRCS) $(MOTION_PROBE_SRCS) $(ADAPTER_SRCS) $(LDFLAGS) -o $@

$(BUILD)/test-workload: tests/test_workload_probe.cpp $(WORKLOAD_SRCS) $(WORKLOAD_HEADERS) | $(BUILD)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) tests/test_workload_probe.cpp $(WORKLOAD_SRCS) $(LDFLAGS) -o $@

$(BUILD)/workload/%.o: src/%.cpp $(WORKLOAD_HEADERS) | $(BUILD)
	mkdir -p $(BUILD)/workload
	$(CXX) $(CPPFLAGS) -O2 -std=c++17 -Wall -Wextra -Wpedantic $(ARCH_FREESTANDING) -fno-pic -fno-pie $(ARCHFLAGS) -fstack-usage -c $< -o $@

$(BUILD)/workload-core.o: $(WORKLOAD_OBJS)
	$(CXX) $(ARCHFLAGS) -nostdlib -nostartfiles -nodefaultlibs -no-pie -Wl,-r -Wl,--build-id=none $(WORKLOAD_OBJS) -o $@

workload-object: $(BUILD)/workload-core.o

# Candidate compile/link audit only; callbacks still require an actual provider.
$(BUILD)/workload/match_adapter.o: $(ADAPTER_SRCS) $(ADAPTER_HEADERS) $(WORKLOAD_HEADERS) | $(BUILD)
	mkdir -p $(BUILD)/workload
	$(CXX) $(CPPFLAGS) -O2 -std=c++17 -Wall -Wextra -Wpedantic $(ARCH_FREESTANDING) -fno-pic -fno-pie $(ARCHFLAGS) -fstack-usage -c $(ADAPTER_SRCS) -o $@

$(BUILD)/workload/provider_conformance.o: $(CONFORMANCE_SRCS) $(CONFORMANCE_HEADERS) $(ADAPTER_HEADERS) $(WORKLOAD_HEADERS) | $(BUILD)
	mkdir -p $(BUILD)/workload
	$(CXX) $(CPPFLAGS) -O2 -std=c++17 -Wall -Wextra -Wpedantic $(ARCH_FREESTANDING) -fno-pic -fno-pie $(ARCHFLAGS) -fstack-usage -c $(CONFORMANCE_SRCS) -o $@

$(BUILD)/workload/route_field.o: $(NAV_SRCS) $(NAV_HEADERS) | $(BUILD)
	mkdir -p $(BUILD)/workload
	$(CXX) $(CPPFLAGS) -O2 -std=c++17 -Wall -Wextra -Wpedantic $(ARCH_FREESTANDING) -fno-pic -fno-pie $(ARCHFLAGS) -fstack-usage -c $(NAV_SRCS) -o $@

$(BUILD)/workload/route_follow.o: $(FOLLOW_SRCS) $(FOLLOW_HEADERS) $(NAV_HEADERS) | $(BUILD)
	mkdir -p $(BUILD)/workload
	$(CXX) $(CPPFLAGS) -O2 -std=c++17 -Wall -Wextra -Wpedantic $(ARCH_FREESTANDING) -fno-pic -fno-pie $(ARCHFLAGS) -fstack-usage -c $(FOLLOW_SRCS) -o $@

$(BUILD)/workload/goal_pool.o: $(GOAL_SRCS) $(GOAL_HEADERS) $(FOLLOW_HEADERS) $(NAV_HEADERS) | $(BUILD)
	mkdir -p $(BUILD)/workload
	$(CXX) $(CPPFLAGS) -O2 -std=c++17 -Wall -Wextra -Wpedantic $(ARCH_FREESTANDING) -fno-pic -fno-pie $(ARCHFLAGS) -fstack-usage -c $(GOAL_SRCS) -o $@

$(BUILD)/workload/motion_bridge.o: $(MOTION_SRCS) $(MOTION_HEADERS) $(GOAL_HEADERS) $(FOLLOW_HEADERS) $(NAV_HEADERS) $(ADAPTER_HEADERS) $(WORKLOAD_HEADERS) | $(BUILD)
	mkdir -p $(BUILD)/workload
	$(CXX) $(CPPFLAGS) -O2 -std=c++17 -Wall -Wextra -Wpedantic $(ARCH_FREESTANDING) -fno-pic -fno-pie $(ARCHFLAGS) -fstack-usage -c $(MOTION_SRCS) -o $@

$(BUILD)/adapter-core.o: $(BUILD)/workload-core.o $(BUILD)/workload/match_adapter.o $(BUILD)/workload/provider_conformance.o $(BUILD)/workload/route_field.o $(BUILD)/workload/route_follow.o $(BUILD)/workload/goal_pool.o $(BUILD)/workload/motion_bridge.o
	$(CXX) $(ARCHFLAGS) -nostdlib -nostartfiles -nodefaultlibs -no-pie -Wl,-r -Wl,--build-id=none $^ -o $@

adapter-object: $(BUILD)/adapter-core.o

$(BUILD)/workload-memory.o: src/workload_memory.cpp | $(BUILD)
	$(CXX) $(CPPFLAGS) -O2 -std=c++17 -Wall -Wextra -Wpedantic $(ARCH_FREESTANDING) -fno-builtin -fno-pic -fno-pie $(ARCHFLAGS) -c $< -o $@

# Independent static link; only original test code, no runtime libraries.
$(BUILD)/workload-link.elf: $(BUILD)/workload-core.o $(BUILD)/workload-memory.o src/arch_link.ld
	$(CXX) $(ARCHFLAGS) -nostdlib -nostartfiles -nodefaultlibs -no-pie -Wl,-T,src/arch_link.ld -Wl,-e,bx_workload_entry -Wl,--build-id=none -Wl,--no-undefined $(BUILD)/workload-core.o $(BUILD)/workload-memory.o -o $@

workload-link: $(BUILD)/workload-link.elf

$(BUILD)/test-workload-memory: tests/test_workload_memory.cpp src/workload_memory.cpp | $(BUILD)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -DBX_MEMORY_TEST_NAMES -fno-builtin tests/test_workload_memory.cpp src/workload_memory.cpp $(LDFLAGS) -o $@

# Hosted wrapper execution is separate from the audited freestanding object.
# Respect CXXFLAGS here so ASan/UBSan can instrument the code.
$(BUILD)/test-arch: tests/test_arch_probe.cpp $(ARCH_SRCS) $(ARCH_ENTRY) $(ARCH_HEADERS) | $(BUILD)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) tests/test_arch_probe.cpp $(ARCH_SRCS) $(ARCH_ENTRY) $(LDFLAGS) -o $@

# Build only; invocation can be under a cross-architecture user-mode emulator.
portable-probes: $(BUILD)/test-motion-bridge $(BUILD)/test-goal-pool $(BUILD)/test-standalone $(BUILD)/test-route-follow $(BUILD)/test-route-field $(BUILD)/test-provider-conformance $(BUILD)/test-match-adapter $(BUILD)/test-workload-memory $(BUILD)/test-workload $(BUILD)/test-diagnostic $(BUILD)/test-arch $(BUILD)/pipeline-bench $(BUILD)/test-pipeline $(BUILD)/test-portable $(BUILD)/test-bot $(BUILD)/test-scheduler $(BUILD)/test-xex

test: $(BUILD)/test-motion-bridge $(BUILD)/test-goal-pool $(BUILD)/test-standalone $(BUILD)/test-route-follow $(BUILD)/test-route-field $(BUILD)/test-provider-conformance $(BUILD)/test-match-adapter $(BUILD)/test-workload-memory $(BUILD)/test-workload $(BUILD)/test-diagnostic $(BUILD)/test-arch $(BUILD)/pipeline-bench $(BUILD)/test-pipeline $(BUILD)/test-portable $(BUILD)/test-scheduler $(BUILD)/test-xex $(BUILD)/test-bot $(BUILD)/xex-inspect
	./$(BUILD)/test-xex
	./$(BUILD)/test-bot
	./$(BUILD)/test-scheduler
	./$(BUILD)/test-portable
	./$(BUILD)/test-pipeline
	./$(BUILD)/test-arch
	./$(BUILD)/test-diagnostic
	./$(BUILD)/test-workload
	./$(BUILD)/test-workload-memory
	./$(BUILD)/test-match-adapter
	./$(BUILD)/test-provider-conformance
	./$(BUILD)/test-route-field
	./$(BUILD)/test-route-follow
	./$(BUILD)/test-goal-pool
	./$(BUILD)/test-motion-bridge
	./$(BUILD)/test-standalone
	./$(BUILD)/pipeline-bench --verify
	./$(BUILD)/xex-inspect --help

test-json: $(BUILD)/xex-inspect $(BUILD)/test-standalone
	python3 tests/test_jsonl.py
	python3 tests/test_disc_inventory.py
	python3 tests/test_archive_inventory.py
	python3 tests/test_standalone_report.py $(BUILD)/test-standalone
	python3 tests/test_native_candidate_audit.py
	python3 tests/test_native_link_map.py
	python3 tests/test_native_provenance.py
	python3 tests/test_probe_font.py $(BUILD)/test-standalone

clean:
	rm -rf $(BUILD)
