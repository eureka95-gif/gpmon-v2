PROJECT_NAME := GPMon_v2
CHIP ?= bl602
BOARD ?= bl602dk
PORT ?= /dev/ttyUSB0
CROSS_COMPILE ?= riscv64-unknown-elf-
# BL_SDK_BASE env se aata hai, yahan hardcode mat karo.
BL_SDK_BASE ?= $(BL_SDK_BASE)
SDK_DEMO_PATH := $(CURDIR)
export BL_SDK_BASE
CONFIG_OVERRIDE_PTFILE = config/partition_cfg_4M.toml
include $(BL_SDK_BASE)/project.build
