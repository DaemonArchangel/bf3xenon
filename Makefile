CXX ?= c++
CPPFLAGS += -Iinclude
CXXFLAGS ?= -O2 -g
CXXFLAGS += -std=c++17 -Wall -Wextra -Wpedantic
BUILD := build

.PHONY: all test test-json bench clean
all: $(BUILD)/xex-inspect $(BUILD)/bot-bench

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

test: $(BUILD)/test-scheduler $(BUILD)/test-xex $(BUILD)/test-bot $(BUILD)/xex-inspect
	./$(BUILD)/test-xex
	./$(BUILD)/test-bot
	./$(BUILD)/test-scheduler
	./$(BUILD)/xex-inspect --help

test-json: $(BUILD)/xex-inspect
	python3 tests/test_jsonl.py

clean:
	rm -rf $(BUILD)
