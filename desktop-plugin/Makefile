#!/usr/bin/make -f
# GPP Link Desktop: VST3 and AU (macOS), VST3 (Windows). By BeatsbyLonza.
# Needs DPF (DISTRHO Plugin Framework) in ../dpf, or DPF_PATH=<path>:
#   git clone --recursive https://github.com/DISTRHO/DPF ../dpf
#   make                         # this computer's processor
#   make macos-universal-10.15   # Apple Silicon and Intel in one
#   make vst3 CC=x86_64-w64-mingw32-gcc-posix CXX=x86_64-w64-mingw32-g++-posix   # Windows VST3, from Linux

NAME = GPP-Link
DPF_PATH ?= ../dpf
DPF_TARGET_DIR = $(CURDIR)/bin
DPF_BUILD_DIR = $(CURDIR)/build

FILES_DSP = GPPLinkPlugin.cpp
FILES_UI  = GPPLinkUI.cpp

include $(DPF_PATH)/Makefile.plugins.mk

# Windows: talks to the hub over Winsock
ifeq ($(WINDOWS),true)
LINK_FLAGS += -lws2_32
endif
ifneq ($(WINDOWS),true)
LINK_FLAGS += -pthread
endif

TARGETS = vst3
ifeq ($(MACOS),true)
TARGETS += au
endif

all: $(TARGETS)
