# The clock on a PC, built from the firmware's own code. From the project folder:
#   make -C test/simulator -j8          build it
#   make -C test/simulator check        test it against a small test server
# The program is .pio/simulator/clock. It needs the libraries: run "pio pkg install -e esp32dev" once.

ROOT := ../..
OUT := $(ROOT)/.pio/simulator
LIBS := $(ROOT)/.pio/libdeps/esp32dev

# Everything except the parts that are the hardware itself: Telegram, WiFi, the knob, updates, health.
FIRMWARE := $(wildcard $(ROOT)/src/arabic/*.cpp $(ROOT)/src/display/*.cpp $(ROOT)/src/nightMode/*.cpp $(ROOT)/src/parsers/*.cpp \
	$(ROOT)/src/formaters/*.cpp $(ROOT)/src/converters/*.cpp $(ROOT)/src/textUtils/*.cpp $(ROOT)/src/utils/*.cpp \
	$(ROOT)/src/settings/*.cpp $(ROOT)/src/flashUtils/*.cpp $(ROOT)/src/shared/*.cpp $(ROOT)/src/time/*.cpp \
	$(ROOT)/src/rtcClock/*.cpp $(ROOT)/src/prayerTime/*.cpp $(ROOT)/src/weather/*.cpp $(ROOT)/src/location/*.cpp $(ROOT)/src/server/*.cpp)
MATRIX := $(wildcard $(LIBS)/MD_MAX72XX/src/*.cpp $(LIBS)/MD_Parola/src/*.cpp)
OWN := $(wildcard *.cpp)

FLAGS := -g -O1 -pthread -MMD -MP -fsanitize=address,undefined -fno-omit-frame-pointer \
	-DARDUINO=10819 -DARDUINOJSON_ENABLE_ARDUINO_STRING=1 -DARDUINOJSON_ENABLE_PROGMEM=0 -DARDUINOJSON_ENABLE_ARDUINO_STREAM=0 \
	-DARDUINOJSON_ENABLE_ARDUINO_PRINT=0 -DFIRMWARE_VERSION='"simulated"' \
	-Istub -I$(ROOT)/src -isystem $(LIBS)/ArduinoJson/src -isystem $(LIBS)/MD_MAX72XX/src -isystem $(LIBS)/MD_Parola/src

name = $(OUT)/o/$(subst /,_,$(patsubst $(ROOT)/%,%,$(1:.cpp=.o)))
OBJECTS := $(foreach f,$(FIRMWARE) $(MATRIX) $(OWN),$(call name,$(f)))

$(OUT)/clock: $(OBJECTS)
	g++ -pthread -fsanitize=address,undefined $^ -o $@

define rule
$(call name,$(1)): $(1) Makefile
	@mkdir -p $$(@D)
	g++ -std=gnu++17 $(FLAGS) $(2) -c $$< -o $$@
endef
$(foreach f,$(FIRMWARE),$(eval $(call rule,$(f),-Wall)))
# MD_Parola reads one flag before it sets it. That is harmless: it only affects the timing of the first step.
$(foreach f,$(MATRIX),$(eval $(call rule,$(f),-w -fpermissive -fno-sanitize=bool)))
$(foreach f,$(OWN),$(eval $(call rule,$(f),-Wall -Wextra)))

check: $(OUT)/clock
	python3 check.py $(OUT)/clock

.PHONY: check
-include $(OBJECTS:.o=.d)
