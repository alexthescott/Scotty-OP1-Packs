CXX ?= clang++
FLAGS = -std=gnu++11 -O1 -Wall -Werror -Wno-unused-function -Wno-unused-variable -fwrapv -Ihost -I..
BUILD = build
SRC = ../sirena.cpp ../sirena.h ../sirena_tables.inc ../sirena_presets.inc host/build_r6e_card.h
$(BUILD)/render: host/render_main.cpp $(SRC)
	mkdir -p $(BUILD)
	$(CXX) $(FLAGS) $(CRUNCH) -o $@ host/render_main.cpp ../sirena.cpp
check: $(BUILD)/render
	$(BUILD)/render > $(BUILD)/now.txt
	diff -u goldens.txt $(BUILD)/now.txt && echo "render: all scenarios bit-exact"
goldens: $(BUILD)/render
	$(BUILD)/render > goldens.txt
stats: $(BUILD)/render
	$(BUILD)/render
pitch: host/pitch_test.cpp ../sirena.cpp
	mkdir -p $(BUILD)
	$(CXX) $(FLAGS) -o $(BUILD)/pitch_test host/pitch_test.cpp && $(BUILD)/pitch_test
.PHONY: check goldens stats pitch
