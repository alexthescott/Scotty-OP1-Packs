# Host characterization of cz_render. `make check` compares against goldens.txt;
# `make goldens` rewrites it (only after a deliberate numeric change, reviewed with diff_raw.py).
CXX ?= clang++
FLAGS = -std=gnu++11 -O1 -Wall -Werror -Wno-unused-function -fwrapv -Ihost -I..
BUILD = build

$(BUILD)/render: host/render_main.cpp ../cz.cpp ../cz.h ../cz_tables.inc ../cz_presets.inc host/build_r6e_card.h
	mkdir -p $(BUILD)
	$(CXX) $(FLAGS) -o $@ host/render_main.cpp ../cz.cpp

check: $(BUILD)/render
	$(BUILD)/render > $(BUILD)/now.txt
	diff -u goldens.txt $(BUILD)/now.txt && echo "render: all scenarios bit-exact"

goldens: $(BUILD)/render
	$(BUILD)/render > goldens.txt

raw: $(BUILD)/render
	rm -rf $(BUILD)/raw && mkdir -p $(BUILD)/raw
	$(BUILD)/render --raw $(BUILD)/raw > /dev/null

# Render a factory voice to a WAV file: build/render_wav OUT.wav VOICE VELOCITY KNOBS NOTE:START:LENGTH ...
$(BUILD)/render_wav: host/render_wav.cpp ../cz.cpp ../cz.h ../cz_tables.inc ../cz_presets.inc host/build_r6e_card.h
	mkdir -p $(BUILD)
	$(CXX) $(FLAGS) -o $@ host/render_wav.cpp ../cz.cpp

.PHONY: check goldens raw
