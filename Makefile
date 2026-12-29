CC ?= cc
FLAGS = -Isrc -std=c11 -Wall -Wextra -Werror -pedantic
CORE = src/engine.c src/screen.c

.PHONY: test sanitize demo preview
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
