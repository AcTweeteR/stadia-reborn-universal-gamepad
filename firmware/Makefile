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

RUNTIME_SRCS := \
	bluetooth/hci_dispatch.c \
	bluetooth/sdp_classic.c \
	bluetooth/hid_classic.c \
	bluetooth/ble_crypto.c \
	bluetooth/ble_hogp.c \
	bluetooth/bt_runtime.c \
	audio/audio_runtime.c \
	hardware/sai_edma.c \
	core/runtime.c

FULL_SRCS := $(CORE_SRCS) $(RUNTIME_SRCS)

MCU_BASE_SRCS := \
	hardware/rt_clock.c \
	hardware/rt_pwm.c \
	hardware/uart_h4_io.c \
	hardware/hal_rt1061.c \
	usb/tud_xinput.c \
	usb/usb_descriptors.c \
	usb/usb_audio.c \
	usb/usb_device.c \
	core/startup.c \
	core/main.c

MCU_SRCS         := $(FULL_SRCS) $(MCU_BASE_SRCS) hardware/rt_audio_dma.c hardware/rt_sai_clock.c
MINIMAL_MCU_SRCS := $(CORE_SRCS) core/runtime.c $(MCU_BASE_SRCS)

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

XIP_OBJS         := $(patsubst %.c,$(BUILD)/xip/%.o,$(MCU_SRCS)) $(patsubst $(TUSB_DIR)/%.c,$(BUILD)/xip/tusb/%.o,$(TUSB_SRCS))
RAM_OBJS         := $(patsubst %.c,$(BUILD)/ram/%.o,$(MCU_SRCS)) $(patsubst $(TUSB_DIR)/%.c,$(BUILD)/ram/tusb/%.o,$(TUSB_SRCS))
XIP_INTEG_OBJS   := $(patsubst %.c,$(BUILD)/xip-integ/%.o,$(MCU_SRCS)) $(patsubst $(TUSB_DIR)/%.c,$(BUILD)/xip-integ/tusb/%.o,$(TUSB_SRCS))
RAM_INTEG_OBJS   := $(patsubst %.c,$(BUILD)/ram-integ/%.o,$(MCU_SRCS)) $(patsubst $(TUSB_DIR)/%.c,$(BUILD)/ram-integ/tusb/%.o,$(TUSB_SRCS))
XIP_MINIMAL_OBJS := $(patsubst %.c,$(BUILD)/xip-minimal/%.o,$(MINIMAL_MCU_SRCS)) $(patsubst $(TUSB_DIR)/%.c,$(BUILD)/xip-minimal/tusb/%.o,$(TUSB_SRCS))
RAM_MINIMAL_OBJS := $(patsubst %.c,$(BUILD)/ram-minimal/%.o,$(MINIMAL_MCU_SRCS)) $(patsubst $(TUSB_DIR)/%.c,$(BUILD)/ram-minimal/tusb/%.o,$(TUSB_SRCS))

.PHONY: all xip ram integ minimal host-test audit-test verify-layout size clean

all: xip ram
integ: $(BUILD)/suf-xip-integ.bin $(BUILD)/suf-ram-integ.bin
minimal: $(BUILD)/suf-xip-minimal.bin $(BUILD)/suf-ram-minimal.bin

-include $(XIP_OBJS:.o=.d) $(RAM_OBJS:.o=.d) \
	$(XIP_INTEG_OBJS:.o=.d) $(RAM_INTEG_OBJS:.o=.d) \
	$(XIP_MINIMAL_OBJS:.o=.d) $(RAM_MINIMAL_OBJS:.o=.d)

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

$(BUILD)/xip-integ/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(SUF_CFLAGS) -DSUF_BUILD_XIP=1 -DSUF_BUILD_INTEGRATION=1 -c $< -o $@
$(BUILD)/xip-integ/tusb/%.o: $(TUSB_DIR)/%.c
	@mkdir -p $(dir $@)
	$(CC) $(TUSB_CFLAGS) -DSUF_BUILD_XIP=1 -DSUF_BUILD_INTEGRATION=1 -c $< -o $@

$(BUILD)/ram-integ/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(SUF_CFLAGS) -DSUF_BUILD_RAM=1 -DSUF_BUILD_INTEGRATION=1 -c $< -o $@
$(BUILD)/ram-integ/tusb/%.o: $(TUSB_DIR)/%.c
	@mkdir -p $(dir $@)
	$(CC) $(TUSB_CFLAGS) -DSUF_BUILD_RAM=1 -DSUF_BUILD_INTEGRATION=1 -c $< -o $@

$(BUILD)/xip-minimal/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(SUF_CFLAGS) -DSUF_BUILD_XIP=1 -DSUF_BUILD_MINIMAL_USB=1 -c $< -o $@
$(BUILD)/xip-minimal/tusb/%.o: $(TUSB_DIR)/%.c
	@mkdir -p $(dir $@)
	$(CC) $(TUSB_CFLAGS) -DSUF_BUILD_XIP=1 -DSUF_BUILD_MINIMAL_USB=1 -c $< -o $@

$(BUILD)/ram-minimal/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(SUF_CFLAGS) -DSUF_BUILD_RAM=1 -DSUF_BUILD_MINIMAL_USB=1 -c $< -o $@
$(BUILD)/ram-minimal/tusb/%.o: $(TUSB_DIR)/%.c
	@mkdir -p $(dir $@)
	$(CC) $(TUSB_CFLAGS) -DSUF_BUILD_RAM=1 -DSUF_BUILD_MINIMAL_USB=1 -c $< -o $@

$(BUILD)/suf-xip.elf: $(XIP_OBJS) linker/suf_xip.ld
	$(CC) $(LDFLAGS) -T linker/suf_xip.ld $(XIP_OBJS) -lgcc -o $@
$(BUILD)/suf-ram.elf: $(RAM_OBJS) linker/suf_ram.ld
	$(CC) $(LDFLAGS) -T linker/suf_ram.ld $(RAM_OBJS) -lgcc -o $@

$(BUILD)/suf-xip-integ.elf: $(XIP_INTEG_OBJS) linker/suf_xip.ld
	$(CC) $(LDFLAGS) -T linker/suf_xip.ld $(XIP_INTEG_OBJS) -lgcc -o $@
$(BUILD)/suf-ram-integ.elf: $(RAM_INTEG_OBJS) linker/suf_ram.ld
	$(CC) $(LDFLAGS) -T linker/suf_ram.ld $(RAM_INTEG_OBJS) -lgcc -o $@

$(BUILD)/suf-xip-minimal.elf: $(XIP_MINIMAL_OBJS) linker/suf_xip.ld
	$(CC) $(LDFLAGS) -T linker/suf_xip.ld $(XIP_MINIMAL_OBJS) -lgcc -o $@
$(BUILD)/suf-ram-minimal.elf: $(RAM_MINIMAL_OBJS) linker/suf_ram.ld
	$(CC) $(LDFLAGS) -T linker/suf_ram.ld $(RAM_MINIMAL_OBJS) -lgcc -o $@

$(BUILD)/%.bin: $(BUILD)/%.elf
	$(OBJCOPY) -O binary $< $@

host-test:
	@mkdir -p $(BUILD)
	$(HOST_CC) -std=c11 -Wall -Wextra -DSUF_HOST_TEST=1 $(CORE_SRCS) ../tests/firmware/test_suf_firmware.c -o $(BUILD)/test_suf_firmware
	$(BUILD)/test_suf_firmware

size: $(BUILD)/suf-xip.elf $(BUILD)/suf-ram.elf $(BUILD)/suf-xip-integ.elf $(BUILD)/suf-ram-integ.elf $(BUILD)/suf-xip-minimal.elf $(BUILD)/suf-ram-minimal.elf
	$(SIZE) -A $(BUILD)/suf-xip.elf $(BUILD)/suf-ram.elf $(BUILD)/suf-xip-integ.elf $(BUILD)/suf-ram-integ.elf $(BUILD)/suf-xip-minimal.elf $(BUILD)/suf-ram-minimal.elf
	$(SIZE) $(BUILD)/suf-xip.elf $(BUILD)/suf-ram.elf $(BUILD)/suf-xip-integ.elf $(BUILD)/suf-ram-integ.elf $(BUILD)/suf-xip-minimal.elf $(BUILD)/suf-ram-minimal.elf

clean:
	rm -rf $(BUILD)

verify-layout: all integ minimal
	python3 linker/verify_layout.py $(BUILD)

comma := ,
HOST_GC := $(if $(filter Darwin,$(shell uname -s)),-Wl$(comma)-dead_strip,-Wl$(comma)--gc-sections)
.PHONY: uac-test
uac-test:
	@mkdir -p $(BUILD)
	$(HOST_CC) -std=c11 -O2 -ffunction-sections -fdata-sections -DSUF_BUILD_INTEGRATION -Iusb -isystem $(TUSB_DIR) $(HOST_GC) ../tests/firmware/test_tinyusb_interfaces.c usb/usb_audio.c -o $(BUILD)/test_uac_lookup
	$(BUILD)/test_uac_lookup

	$(HOST_CC) -std=c11 -O2 -ffunction-sections -fdata-sections -DSUF_HOST_TEST -DSUF_BUILD_INTEGRATION -Iusb -isystem $(TUSB_DIR) $(HOST_GC) $(CORE_SRCS) audio/audio_runtime.c hardware/sai_edma.c usb/usb_audio.c ../tests/firmware/test_usb_callbacks.c -o $(BUILD)/test_usb_callbacks
	$(BUILD)/test_usb_callbacks

audit-test: uac-test trng-test dma-test motor-test

.PHONY: dma-test
dma-test:
	@mkdir -p $(BUILD)
	$(HOST_CC) -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all hardware/rt_audio_dma.c ../tests/firmware/test_rt_audio_dma.c -o $(BUILD)/test_rt_dma
	$(BUILD)/test_rt_dma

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
	$(HOST_CC) -std=c11 -Wall -Wextra -Werror -DSUF_HOST_TEST=1 -fsanitize=address,undefined -fno-sanitize-recover=all $(CORE_SRCS) bluetooth/hci_dispatch.c ../tests/firmware/test_hci_dispatch.c -o $(BUILD)/test_hci_dispatch
	$(BUILD)/test_hci_dispatch
	$(HOST_CC) -std=c11 -Wall -Wextra -Werror -DSUF_HOST_TEST=1 -fsanitize=address,undefined -fno-sanitize-recover=all $(CORE_SRCS) bluetooth/sdp_classic.c bluetooth/hid_classic.c ../tests/firmware/test_bt_classic_services.c -o $(BUILD)/test_bt_classic_services
	$(BUILD)/test_bt_classic_services
	$(HOST_CC) -std=c11 -Wall -Wextra -Werror -DSUF_HOST_TEST=1 -fsanitize=address,undefined -fno-sanitize-recover=all $(CORE_SRCS) bluetooth/ble_crypto.c bluetooth/ble_hogp.c ../tests/firmware/test_ble_hogp.c -o $(BUILD)/test_ble_hogp
	$(BUILD)/test_ble_hogp
	$(HOST_CC) -std=c11 -Wall -Wextra -Werror -DSUF_HOST_TEST=1 -fsanitize=address,undefined -fno-sanitize-recover=all $(CORE_SRCS) audio/audio_runtime.c hardware/sai_edma.c ../tests/firmware/test_audio_integration.c -o $(BUILD)/test_audio_integration
	$(BUILD)/test_audio_integration
	$(HOST_CC) -std=c11 -Wall -Wextra -Werror -DSUF_HOST_TEST=1 -fsanitize=address,undefined -fno-sanitize-recover=all $(FULL_SRCS) ../tests/firmware/test_bt_session.c -o $(BUILD)/test_bt_session
	$(BUILD)/test_bt_session
	$(HOST_CC) -std=c11 -Wall -Wextra -Werror -DSUF_HOST_TEST=1 -fsanitize=address,undefined -fno-sanitize-recover=all $(FULL_SRCS) ../tests/firmware/test_runtime_integration.c -o $(BUILD)/test_runtime_integration
	$(BUILD)/test_runtime_integration

# Private RAM-only link check. Never overwrite or package release objects.
.PHONY: private-hcd-check
private-hcd-check: $(RAM_INTEG_OBJS)
	@set -eu; umask 077; tmp=$$(mktemp -d); trap 'rm -rf "$$tmp"' EXIT; \
	python3 ../tools/firmware-builder/private_hcd.py "$(LOCAL_HCD)" "$(LOCAL_HCD_SHA256)" > "$$tmp/provider.c"; \
	$(CC) $(SUF_CFLAGS) -c "$$tmp/provider.c" -o "$$tmp/provider.o"; \
	$(CC) -mcpu=cortex-m7 -mthumb -nostdlib -Wl,--gc-sections -T linker/suf_ram.ld $(RAM_INTEG_OBJS) "$$tmp/provider.o" -lgcc -o "$$tmp/private.elf"; \
	arm-none-eabi-nm "$$tmp/private.elf" | grep ' T hal_bt_get_hcd_weak$$'; \
	$(SIZE) "$$tmp/private.elf"

.PHONY: trng-test
trng-test:
	@mkdir -p $(BUILD)
	$(HOST_CC) -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined ../tests/firmware/test_trng_read.c -o $(BUILD)/test_trng
	$(BUILD)/test_trng
	$(CC) $(SUF_CFLAGS) -DSUF_BUILD_RAM=1 -DSUF_BOARD_TRNG_VERIFIED=1 -c hardware/hal_rt1061.c -o $(BUILD)/trng-compile-only.o

.PHONY: motor-test
motor-test:
	@mkdir -p $(BUILD)
	$(HOST_CC) -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all hardware/rt_clock.c hardware/rt_pwm.c hardware/rt_sai_clock.c ../tests/firmware/test_clock_pwm.c -o $(BUILD)/test_clock_pwm
	$(BUILD)/test_clock_pwm
