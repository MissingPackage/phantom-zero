CC ?= cc
FLAGS = -Isrc -std=c11 -Wall -Wextra -Werror -pedantic
CORE = src/engine.c src/screen.c

.PHONY: test sanitize demo preview
test: build/tests
	./build/tests

build/tests: tests/test.c $(CORE) src/phantom.h
	mkdir -p build
	$(CC) $(FLAGS) -O2 $(CORE) tests/test.c -o $@

sanitize:
	mkdir -p build
	$(CC) $(FLAGS) -g -O1 -fsanitize=address,undefined -fno-omit-frame-pointer $(CORE) tests/test.c -o build/sanitize
	./build/sanitize

build/sim.so: tools/sim.c $(CORE) src/phantom.h
	mkdir -p build
	$(CC) $(FLAGS) -O2 -fPIC -shared $(CORE) tools/sim.c -o $@

demo: build/sim.so
	python3 tools/demo.py

preview: build/sim.so
	python3 tools/demo.py --preview
