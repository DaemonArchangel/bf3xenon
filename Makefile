CXX ?= c++
CPPFLAGS += -Iinclude
CXXFLAGS ?= -O2 -g
CXXFLAGS += -std=c++17 -Wall -Wextra -Wpedantic
BUILD := build

.PHONY: all test clean
all: $(BUILD)/xex-inspect

$(BUILD):
	mkdir -p $@

$(BUILD)/xex-inspect: src/main.cpp src/xex.cpp include/bf3xenon/xex.hpp | $(BUILD)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) src/main.cpp src/xex.cpp $(LDFLAGS) -o $@

$(BUILD)/test-xex: tests/test_xex.cpp src/xex.cpp include/bf3xenon/xex.hpp | $(BUILD)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) tests/test_xex.cpp src/xex.cpp $(LDFLAGS) -o $@

$(BUILD)/test-bot: tests/test_bot.cpp src/bot_policy.cpp include/bf3xenon/bot_policy.hpp | $(BUILD)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) tests/test_bot.cpp src/bot_policy.cpp $(LDFLAGS) -o $@

test: $(BUILD)/test-xex $(BUILD)/test-bot $(BUILD)/xex-inspect
	./$(BUILD)/test-xex
	./$(BUILD)/test-bot
	./$(BUILD)/xex-inspect --help

clean:
	rm -rf $(BUILD)
