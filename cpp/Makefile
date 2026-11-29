CXX := g++
WINDRES := windres
CXXFLAGS := -std=c++20 -O2 -Wall -Wextra -Wpedantic -DUNICODE -D_UNICODE -DNOMINMAX
LDFLAGS := -mwindows -municode -static -static-libgcc -static-libstdc++ -s
LIBS := -luser32 -lgdi32 -lgdiplus -lshell32 -lcomctl32 -lole32 -luuid -ladvapi32 -lpsapi

BUILD_DIR := build
TARGET := $(BUILD_DIR)/volume-3.exe
TEST_BIN := $(BUILD_DIR)/test_core.exe

SRCS := \
	src/core/config.cpp \
	src/audio/wasapi_audio.cpp \
	src/ui/highlight_window.cpp \
	src/ui/osd_window.cpp \
	src/ui/settings_window.cpp \
	src/input/mouse_hook.cpp \
	src/main.cpp

OBJS := $(patsubst src/%.cpp,$(BUILD_DIR)/%.o,$(SRCS))
RES_OBJ := $(BUILD_DIR)/volume3.res.o

.PHONY: all test clean

all: $(TARGET)

$(BUILD_DIR):
	@if not exist $(BUILD_DIR)\core mkdir $(BUILD_DIR)\core
	@if not exist $(BUILD_DIR)\audio mkdir $(BUILD_DIR)\audio
	@if not exist $(BUILD_DIR)\ui mkdir $(BUILD_DIR)\ui
	@if not exist $(BUILD_DIR)\input mkdir $(BUILD_DIR)\input

$(BUILD_DIR)/%.o: src/%.cpp | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(RES_OBJ): resources/volume3.rc resources/volume3.manifest | $(BUILD_DIR)
	$(WINDRES) -i resources/volume3.rc -O coff -o $(RES_OBJ)

$(TARGET): $(OBJS) $(RES_OBJ)
	$(CXX) $(OBJS) $(RES_OBJ) -o $(TARGET) $(LDFLAGS) $(LIBS)

test: $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) tests/test_core.cpp src/core/config.cpp -static-libgcc -static-libstdc++ -lshell32 -lole32 -luuid -o $(TEST_BIN)
	$(TEST_BIN)

clean:
	@if exist $(BUILD_DIR) rmdir /s /q $(BUILD_DIR)
