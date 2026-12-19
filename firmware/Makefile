# SPDX-License-Identifier: MIT
# Stadia Universal Firmware (SUF) — ARM Cortex-M7 (NXP i.MX RT1061) & Host Test Makefile

CC       := arm-none-eabi-gcc
OBJCOPY  := arm-none-eabi-objcopy
SIZE     := arm-none-eabi-size
HOST_CC  := cc

BUILD    := build
TUSB_DIR := ../third_party/tinyusb/src

CORE_SRCS := \
	settings/settings.c \
	settings/journal.c \
	settings/nor_store.c \
	input/input_pipeline.c \
	haptics/haptics.c \
	profiles/profile_xinput.c \
	profiles/profile_universal_hid.c \
	profiles/profile_stadia.c \
	profiles/profile_switch_pro.c \
	profiles/profile_ds4.c \
	profiles/profile_manager.c \
	profiles/profile_suf_vendor.c \
	audio/wm8904.c \
	audio/ts3a227e.c \
	audio/audio_manager.c \
	audio/uac_bridge.c \
	audio/pcm_stream.c \
	bluetooth/bt_protocol.c \
	bluetooth/hci_h4.c \
	bluetooth/hci_acl_tx.c \
	bluetooth/hci_acl.c \
	bluetooth/l2cap_classic.c \
	bluetooth/hci_boot.c \
	power/power.c \
	recovery/recovery.c \
	wifi/wifi_manager.c

MCU_SRCS := \
	$(CORE_SRCS) \
	hardware/uart_h4_io.c \
	hardware/hal_rt1061.c \
	usb/tud_xinput.c \
	usb/usb_descriptors.c \
	usb/usb_device.c \
	core/startup.c \
	core/main.c

TUSB_SRCS := \
	$(TUSB_DIR)/tusb.c \
	$(TUSB_DIR)/common/tusb_fifo.c \
	$(TUSB_DIR)/device/usbd.c \
	$(TUSB_DIR)/device/usbd_control.c \
	$(TUSB_DIR)/class/hid/hid_device.c \
	$(TUSB_DIR)/class/audio/audio_device.c \
	$(TUSB_DIR)/portable/chipidea/ci_hs/dcd_ci_hs.c

INCLUDES := \
	-Icore \
	-Ihardware \
	-Ihardware/freestanding \
	-Iusb \
	-I$(TUSB_DIR)

COMMON_CFLAGS := -mcpu=cortex-m7 -mthumb -Os -std=c11 -ffreestanding -fno-builtin \
	-MMD -MP -ffunction-sections -fdata-sections -DCFG_TUSB_CONFIG_FILE=\"tusb_config.h\" \
	$(INCLUDES)

SUF_CFLAGS  := $(COMMON_CFLAGS) -Wall -Wextra -Werror
TUSB_CFLAGS := $(COMMON_CFLAGS) -Wall -Wextra
LDFLAGS     = -mcpu=cortex-m7 -mthumb -nostdlib -Wl,--gc-sections,-Map,$@.map

XIP_OBJS  := $(patsubst %.c,$(BUILD)/xip/%.o,$(MCU_SRCS)) $(patsubst $(TUSB_DIR)/%.c,$(BUILD)/xip/tusb/%.o,$(TUSB_SRCS))
RAM_OBJS  := $(patsubst %.c,$(BUILD)/ram/%.o,$(MCU_SRCS)) $(patsubst $(TUSB_DIR)/%.c,$(BUILD)/ram/tusb/%.o,$(TUSB_SRCS))

.PHONY: all xip ram host-test size clean

all: xip ram

-include $(XIP_OBJS:.o=.d) $(RAM_OBJS:.o=.d)

xip: $(BUILD)/suf-xip.bin
ram: $(BUILD)/suf-ram.bin

$(BUILD)/xip/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(SUF_CFLAGS) -DSUF_BUILD_XIP=1 -c $< -o $@

$(BUILD)/xip/tusb/%.o: $(TUSB_DIR)/%.c
	@mkdir -p $(dir $@)
	$(CC) $(TUSB_CFLAGS) -DSUF_BUILD_XIP=1 -c $< -o $@

$(BUILD)/ram/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(SUF_CFLAGS) -DSUF_BUILD_RAM=1 -c $< -o $@

$(BUILD)/ram/tusb/%.o: $(TUSB_DIR)/%.c
	@mkdir -p $(dir $@)
	$(CC) $(TUSB_CFLAGS) -DSUF_BUILD_RAM=1 -c $< -o $@

$(BUILD)/suf-xip.elf: $(XIP_OBJS) linker/suf_xip.ld
	$(CC) $(LDFLAGS) -T linker/suf_xip.ld $(XIP_OBJS) -lgcc -o $@

$(BUILD)/suf-xip.bin: $(BUILD)/suf-xip.elf
	$(OBJCOPY) -O binary $< $@

$(BUILD)/suf-ram.elf: $(RAM_OBJS) linker/suf_ram.ld
	$(CC) $(LDFLAGS) -T linker/suf_ram.ld $(RAM_OBJS) -lgcc -o $@

$(BUILD)/suf-ram.bin: $(BUILD)/suf-ram.elf
	$(OBJCOPY) -O binary $< $@

host-test:
	@mkdir -p $(BUILD)
	$(HOST_CC) -std=c11 -Wall -Wextra -DSUF_HOST_TEST=1 $(CORE_SRCS) ../tests/firmware/test_suf_firmware.c -o $(BUILD)/test_suf_firmware
	$(BUILD)/test_suf_firmware

size: $(BUILD)/suf-xip.elf $(BUILD)/suf-ram.elf
	$(SIZE) -A $(BUILD)/suf-xip.elf
	$(SIZE) $(BUILD)/suf-xip.elf
	$(SIZE) -A $(BUILD)/suf-ram.elf
	$(SIZE) $(BUILD)/suf-ram.elf

clean:
	rm -rf $(BUILD)

.PHONY: verify-layout
verify-layout: all
	python3 linker/verify_layout.py $(BUILD)

.PHONY: audit-test
audit-test:
	@mkdir -p $(BUILD)
	$(HOST_CC) -std=c11 -Wall -Wextra -Werror -DSUF_HOST_TEST=1 -fsanitize=address,undefined -fno-sanitize-recover=all $(CORE_SRCS) ../tests/firmware/test_journal.c -o $(BUILD)/test_journal
	$(BUILD)/test_journal
	$(HOST_CC) -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all -Iusb -isystem $(TUSB_DIR) ../tests/firmware/test_usb_descriptors.c usb/usb_descriptors.c -o $(BUILD)/test_usb
	$(BUILD)/test_usb

	$(HOST_CC) -std=c11 -Wall -Wextra -Werror -DSUF_HOST_TEST=1 -fsanitize=address,undefined -fno-sanitize-recover=all $(CORE_SRCS) ../tests/firmware/test_nor_store.c -o $(BUILD)/test_nor_store
	$(BUILD)/test_nor_store
	$(HOST_CC) -std=c11 -Wall -Wextra -Werror -DSUF_HOST_TEST=1 -fsanitize=address,undefined -fno-sanitize-recover=all $(CORE_SRCS) ../tests/firmware/test_hci.c -o $(BUILD)/test_hci
	$(BUILD)/test_hci
	$(HOST_CC) -std=c11 -Wall -Wextra -Werror -DSUF_HOST_TEST=1 -fsanitize=address,undefined -fno-sanitize-recover=all $(CORE_SRCS) ../tests/firmware/test_pcm_stream.c -o $(BUILD)/test_pcm_stream
	$(BUILD)/test_pcm_stream
	$(HOST_CC) -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all hardware/uart_h4_io.c ../tests/firmware/test_uart_h4_io.c -o $(BUILD)/test_uart_h4_io
	$(BUILD)/test_uart_h4_io
	$(HOST_CC) -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all bluetooth/l2cap_classic.c ../tests/firmware/test_l2cap_classic.c -o $(BUILD)/test_l2cap_classic
	$(BUILD)/test_l2cap_classic
	$(HOST_CC) -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all bluetooth/hci_acl_tx.c bluetooth/l2cap_classic.c ../tests/firmware/test_hci_acl_tx.c -o $(BUILD)/test_hci_acl_tx
	$(BUILD)/test_hci_acl_tx
