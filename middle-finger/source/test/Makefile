# Host test of mf_core.h and the factory pages: `make check`. Needs only a C++ compiler.
CXX ?= c++
BUILD = build

check: $(BUILD)/host_test
	$(BUILD)/host_test

$(BUILD)/host_test: host_test.cpp ../mf_core.h ../mf_factory.h ../mf_factory_black.h
	mkdir -p $(BUILD)
	$(CXX) -std=c++11 -Wall -Wextra -o $@ host_test.cpp

.PHONY: check
