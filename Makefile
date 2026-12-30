PROJECT := imgui_prx
TARGET := build/$(PROJECT).prx
ELF := build/$(PROJECT).elf
OBJDIR := build/obj
CRT_OBJECT := build/crtprx.o

IMGUI_DIR ?= third_party/imgui
GNM_DIR ?= third_party/opengnm
GNM_LIB := $(GNM_DIR)/libopengnm.a
GOLDHEN_SDK_DIR ?= third_party/GoldHEN_Plugins_SDK
DIAGNOSTIC_ONLY ?= 1
IMGUI_CONTEXT_ONLY ?= 0

CC := clang
CXX := clang++
LD := ld.lld
CREATE_FSELF := $(OO_PS4_TOOLCHAIN)/bin/linux/create-fself

COMMON_CPPFLAGS := -D_POSIX_C_SOURCE=200112L -DNDEBUG \
                   -I$(OO_PS4_TOOLCHAIN)/include \
                   -I$(OO_PS4_TOOLCHAIN)/include/c++/v1 \
                   -Isrc
CXXFLAGS := --target=x86_64-pc-freebsd12-elf -std=c++17 -O2 \
            -fPIC -funwind-tables -fno-rtti -pthread -c \
            -isysroot $(OO_PS4_TOOLCHAIN)

ifeq ($(IMGUI_CONTEXT_ONLY),1)
CPPFLAGS := $(COMMON_CPPFLAGS) -DIMGUI_DISABLE_DEFAULT_SHELL_FUNCTIONS -I$(IMGUI_DIR)
LDFLAGS := -m elf_x86_64 -pie --script $(OO_PS4_TOOLCHAIN)/link.x \
           -e _init --eh-frame-hdr -L$(OO_PS4_TOOLCHAIN)/lib \
           -lSceLibcInternal -lkernel
IMGUI_SOURCES := $(IMGUI_DIR)/imgui.cpp $(IMGUI_DIR)/imgui_draw.cpp \
                 $(IMGUI_DIR)/imgui_tables.cpp $(IMGUI_DIR)/imgui_widgets.cpp
SOURCES := src/imgui_context_main.cpp $(IMGUI_SOURCES)
C_SOURCES :=
else ifeq ($(DIAGNOSTIC_ONLY),1)
CPPFLAGS := $(COMMON_CPPFLAGS)
SOURCES := src/diagnostic_main.cpp
C_SOURCES :=
LDFLAGS := -m elf_x86_64 -pie --script $(OO_PS4_TOOLCHAIN)/link.x \
           -e _init --eh-frame-hdr -L$(OO_PS4_TOOLCHAIN)/lib \
           -lSceLibcInternal -lkernel
else
CPPFLAGS := $(COMMON_CPPFLAGS) -DIMGUI_DISABLE_DEFAULT_SHELL_FUNCTIONS \
            -I$(IMGUI_DIR) -I$(GNM_DIR)/include -I$(GOLDHEN_SDK_DIR)/include
CFLAGS := --target=x86_64-pc-freebsd12-elf -std=c11 -O2 -fPIC -funwind-tables -c \
          -isysroot $(OO_PS4_TOOLCHAIN) -I$(GOLDHEN_SDK_DIR)/include
LDFLAGS := -m elf_x86_64 -pie --script $(OO_PS4_TOOLCHAIN)/link.x \
           -e _init --eh-frame-hdr -L$(OO_PS4_TOOLCHAIN)/lib \
           $(GNM_LIB) -lSceGnmDriver -lSceVideoOut \
           -lSceLibcInternal -lScePad -lkernel -lpthread
IMGUI_SOURCES := $(IMGUI_DIR)/imgui.cpp $(IMGUI_DIR)/imgui_draw.cpp \
                 $(IMGUI_DIR)/imgui_tables.cpp $(IMGUI_DIR)/imgui_widgets.cpp
SOURCES := src/main.cpp src/imgui_impl_orbis_pad.cpp \
           src/placeholder_menu.cpp src/frame_hook.cpp $(IMGUI_SOURCES)
C_SOURCES := $(GOLDHEN_SDK_DIR)/source/Detour.c \
             $(GOLDHEN_SDK_DIR)/source/HDE64.c
endif

OBJECTS := $(patsubst %.cpp,$(OBJDIR)/%.o,$(SOURCES)) \
           $(patsubst %.c,$(OBJDIR)/%.o,$(C_SOURCES))

.PHONY: all clean check
.DEFAULT_GOAL := all
all: $(TARGET)

check:
	@test -n "$(OO_PS4_TOOLCHAIN)" || (echo "OO_PS4_TOOLCHAIN is not set"; exit 1)
	@test -f "$(OO_PS4_TOOLCHAIN)/link.x" || (echo "OpenOrbis link.x not found"; exit 1)
	@test -x "$(CREATE_FSELF)" || (echo "create-fself not found at $(CREATE_FSELF)"; exit 1)
ifeq ($(IMGUI_CONTEXT_ONLY),1)
	@test -f "$(IMGUI_DIR)/imgui.cpp" || (echo "Dear ImGui sources missing"; exit 1)
else ifeq ($(DIAGNOSTIC_ONLY),0)
	@test -f "$(IMGUI_DIR)/imgui.cpp" || (echo "Dear ImGui sources missing"; exit 1)
	@test -f "$(GNM_DIR)/include/gnm.h" || (echo "OpenGNM headers missing"; exit 1)
	@test -s "$(GNM_LIB)" || (echo "OpenGNM library missing"; exit 1)
	@test -f "$(GOLDHEN_SDK_DIR)/include/Detour.h" || (echo "GoldHEN SDK headers missing"; exit 1)
	@test -f "$(GOLDHEN_SDK_DIR)/source/Detour.c" || (echo "GoldHEN Detour source missing"; exit 1)
	@test -f "$(GOLDHEN_SDK_DIR)/source/HDE64.c" || (echo "GoldHEN HDE64 source missing"; exit 1)
endif

$(TARGET): check $(OBJECTS) $(CRT_OBJECT)
	@mkdir -p $(dir $@)
	$(LD) $(OBJECTS) $(CRT_OBJECT) -o $(ELF) $(LDFLAGS)
	$(CREATE_FSELF) -in=$(ELF) -out=$(ELF:.elf=.oelf) --lib=$@ --paid 0x3800000000000011
	@test -s "$@"
	@echo "Created $@ (DIAGNOSTIC_ONLY=$(DIAGNOSTIC_ONLY), IMGUI_CONTEXT_ONLY=$(IMGUI_CONTEXT_ONLY))"

$(CRT_OBJECT): src/crtprx.c
	@mkdir -p $(dir $@)
	$(CC) --target=x86_64-pc-linux-gnu -ffreestanding -nostdlib \
	    -fno-builtin -fPIC -isysroot $(OO_PS4_TOOLCHAIN) \
	    -isystem $(OO_PS4_TOOLCHAIN)/include -c -o $@ $<

$(OBJDIR)/%.o: %.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -o $@ $<

$(OBJDIR)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) -o $@ $<

clean:
	rm -rf build
