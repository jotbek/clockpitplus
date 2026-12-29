CXX ?= g++
CPPFLAGS += -Isrc $(shell pkg-config --cflags cpp-httplib)
CXXFLAGS ?= -O3 -march=native
CXXFLAGS += -ffp-contract=off -std=c++17 -Wall -Wextra -Wpedantic -pthread -MMD -MP
LDLIBS += $(shell pkg-config --libs cpp-httplib) -lcrypto -lz -pthread
scenes = effects.o motion.o showcase.o atlas.o reef.o eclipse.o skyline.o christmas.o \
         koi.o planet.o aquarium.o butterfly.o lighthouse.o reactions.o faces.o solar.o \
         rush.o dragon.o express.o reactor.o pinball.o
objects = $(addprefix build/,$(scenes) metrics.o weather.o badges.o clock_face.o game.o renderer.o panel.o http.o main.o tests.o)

.PHONY: all test simulate pwm monitor game
all: build/clockpitplus
game: build/clockpitplus-game
LIBRETRO_INCLUDE ?= build/game-core
build/clockpitplus-game: game/runner.cpp src/game_wire.hpp $(LIBRETRO_INCLUDE)/libretro.h
	@mkdir -p build
	$(CXX) $(CXXFLAGS) -Isrc -I$(LIBRETRO_INCLUDE) $< -ldl -pthread -o $@.new
	mv -f $@.new $@
pwm: build/clockpitplus-pwm
monitor: build/oe-monitor
build/oe-monitor: tools/oe-monitor.cpp src/hub75_gpio.hpp
	@mkdir -p build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $< -o $@
build/clockpitplus-pwm: build/pwm_main.o
	$(CXX) $^ -pthread -o $@.new
	mv -f $@.new $@
build/clockpitplus: $(objects)
	$(CXX) $^ $(LDLIBS) -o $@.new
	mv -f $@.new $@
build/http.o: CXXFLAGS += -O1 -g0
ifeq ($(shell uname -m),armv7l)
build/http.o: CXXFLAGS += --param ggc-min-expand=12 --param ggc-min-heapsize=16384 -Wno-psabi
endif
build/%.o: src/%.cpp
	@mkdir -p build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@
build/tests.o: tests/tests.cpp
	@mkdir -p build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@
test: all
	./build/clockpitplus --test
	python3 tests/api.py
simulate: all
	./build/clockpitplus --simulate
-include $(objects:.o=.d) build/pwm_main.d
