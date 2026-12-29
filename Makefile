CC ?= cc
FLAGS = -Isrc -std=c11 -Wall -Wextra -Werror -pedantic
CORE = src/engine.c src/screen.c src/weather.c

.PHONY: test sanitize demo preview
.PHONY: test-ir
IR_DIR = $(RM_ROOT)/lib/infrared/encoder_decoder
test-ir:
	@test -f "$(IR_DIR)/infrared.c" || { echo "Set RM_ROOT to the firmware checkout"; exit 1; }
	mkdir -p build
	$(CC) -std=gnu11 -O2 -Isrc -Itests -Itests/ir_host -I"$(IR_DIR)" $(CORE) tests/infrared.c \
		"$(IR_DIR)"/*.c "$(IR_DIR)"/*/*.c -o build/ir-test
	./build/ir-test

test: build/tests build/device
	./build/tests
	./build/device

build/tests: tests/test.c $(CORE) src/phantom.h
	mkdir -p build
	$(CC) $(FLAGS) -O2 $(CORE) tests/test.c -o $@

sanitize:
	mkdir -p build
	$(CC) $(FLAGS) -g -O1 -fsanitize=address,undefined -fno-omit-frame-pointer $(CORE) tests/test.c -o build/sanitize
	./build/sanitize
	$(CC) $(FLAGS) -Itests -g -O1 -fsanitize=address,undefined -fno-omit-frame-pointer $(CORE) tests/device.c -o build/device-sanitize
	./build/device-sanitize

build/sim.so: tools/sim.c $(CORE) src/phantom.h
	mkdir -p build
	$(CC) $(FLAGS) -O2 -fPIC -shared $(CORE) tools/sim.c -o $@

demo: build/sim.so
	python3 tools/demo.py

preview: build/sim.so
	python3 tools/demo.py --preview

build/device: tests/device.c tests/fake_furi.h $(CORE) src/flipper.c src/phantom.h
	mkdir -p build
	$(CC) $(FLAGS) -Itests -O2 $(CORE) tests/device.c -o $@
