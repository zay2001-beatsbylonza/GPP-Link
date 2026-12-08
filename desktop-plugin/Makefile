#!/usr/bin/make -f
# GPP Link for MPC 3 (controller mode) and other DAWs: VST3 and AU (macOS), VST3 (Windows).
# By BeatsbyLonza. Needs DPF (DISTRHO Plugin Framework) in ../dpf, or DPF_PATH=<path>:
#   git clone --recursive https://github.com/DISTRHO/DPF ../dpf
#   make                         # this computer's processor
#   make macos-universal-10.15   # Apple Silicon and Intel in one
#   make vst3 CC=x86_64-w64-mingw32-gcc-posix CXX=x86_64-w64-mingw32-g++-posix   # Windows VST3, from Linux

NAME = GPP-Link
DPF_PATH ?= ../dpf
DPF_TARGET_DIR = $(CURDIR)/bin
DPF_BUILD_DIR = $(CURDIR)/build

FILES_DSP = GPPLinkPlugin.cpp mpclink_core.cpp
FILES_UI  = GPPLinkUI.cpp

include $(DPF_PATH)/Makefile.plugins.mk

# The MPC plugin's own screen pictures (plugin/skins) and the fonts, built into the plugin
SKINS = ../plugin/skins
RESOURCES = $(SKINS)/deck.png $(SKINS)/deck_b.png $(SKINS)/reel.png $(SKINS)/wavebar.png \
	$(SKINS)/btn_play_off.png $(SKINS)/btn_play_on.png \
	$(SKINS)/btn_send_to_mpc_off.png $(SKINS)/btn_send_to_mpc_on.png \
	$(SKINS)/btn_send_to_folder_off.png $(SKINS)/btn_send_to_folder_on.png \
	$(SKINS)/btn_send_to_gpp_off.png $(SKINS)/btn_send_to_gpp_on.png \
	$(SKINS)/btn_send_stems_off.png $(SKINS)/btn_send_stems_on.png \
	$(SKINS)/btn_received_to_folder_off.png $(SKINS)/btn_received_to_folder_on.png \
	$(SKINS)/btn_received_to_gpp_off.png $(SKINS)/btn_received_to_gpp_on.png \
	fonts/DejaVuSansCondensed.ttf fonts/DejaVuSansCondensed-Bold.ttf

Resources.hpp: embed.py $(RESOURCES)
	python3 embed.py $@ $(RESOURCES)

$(BUILD_DIR)/GPPLinkUI.cpp.o: Resources.hpp

# Windows: Winsock for the hub
ifeq ($(WINDOWS),true)
LINK_FLAGS += -lws2_32
endif

TARGETS = vst3
ifeq ($(MACOS),true)
TARGETS += au
endif

all: $(TARGETS)
