# Host tests of peace's sound and page. `make check` runs them all; they need Python 3 and a C++ compiler with
# -fsanitize=undefined (CXX=g++ is used unless you name another).
#   presets  every preset word in the firmware's bounds and at its voice's anchors
#   drift    gen_peace.py still writes the generated files that are kept
#   rules    what the manual and the comments promise, measured (host/rules.cpp)
#   page     the page run beside the sound: at rest when it should be (host/page.cpp)
#   render   the factory sounds bit for bit (goldens.txt; `make goldens` rewrites it, only for a meant change)
CXX = g++
FLAGS = -std=gnu++11 -O2 -Wall -Werror -Ihost -I../source
BUILD = build
SRC = ../source/peace.cpp ../source/peace.h ../source/peace_tables.inc ../source/peace_presets.inc \
      host/build_r6e_card.h host/play.h
GENERATED = peace_tables.inc peace_presets.inc bell.json bowl.json glass.json hum.json chime.json vessel.json halo.json deep.json

check: presets drift rules page render

presets:
	python3 -I ../source/check_presets.py

drift:
	rm -rf $(BUILD)/gen && mkdir -p $(BUILD)/gen && cp ../source/gen_peace.py $(BUILD)/gen/
	python3 -I $(BUILD)/gen/gen_peace.py > /dev/null
	for f in $(GENERATED); do cmp $(BUILD)/gen/$$f ../source/$$f || exit 1; done
	@echo "drift: the generated files are what gen_peace.py writes"

# Any int overflow or index outside its array stops the program.
$(BUILD)/rules: host/rules.cpp $(SRC)
	mkdir -p $(BUILD)
	$(CXX) $(FLAGS) -fsanitize=signed-integer-overflow,bounds -fno-sanitize-recover=all -o $@ host/rules.cpp

$(BUILD)/page: host/page.cpp ../source/peace_page.cpp $(SRC)
	mkdir -p $(BUILD)
	$(CXX) $(FLAGS) -Wno-misleading-indentation -fsanitize=signed-integer-overflow,bounds -fno-sanitize-recover=all -o $@ host/page.cpp ../source/peace_page.cpp

$(BUILD)/render: host/render.cpp $(SRC)
	mkdir -p $(BUILD)
	$(CXX) $(FLAGS) -o $@ host/render.cpp

rules: $(BUILD)/rules
	$(BUILD)/rules

page: $(BUILD)/page
	$(BUILD)/page

render: $(BUILD)/render
	$(BUILD)/render > $(BUILD)/now.txt
	diff -u goldens.txt $(BUILD)/now.txt && echo "render: all sounds bit-exact"

goldens: $(BUILD)/render
	$(BUILD)/render > goldens.txt

.PHONY: check presets drift rules page render goldens
