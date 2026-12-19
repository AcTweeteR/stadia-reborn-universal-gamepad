/* SPDX-License-Identifier: MIT */
#ifndef SUF_HAL_RT1061_H
#define SUF_HAL_RT1061_H

#include "../core/suf_types.h"
#include "../core/runtime.h"
#include "../wifi/wifi_manager.h"

#ifdef __cplusplus
extern "C" {
#endif

void hal_ocram_dma_init(void);
bool hal_init_clocks_and_usb_phy(void);
void hal_systick_init(uint32_t hz);
uint32_t hal_millis(void);
bool hal_delay_ms(uint32_t ms);

void hal_gpio_init_buttons(void);
uint32_t hal_gpio_read_buttons_active_low(void);

void hal_adc_init(void);
bool hal_adc_read_raw(suf_raw_input_t *raw);

const suf_i2c_bus_t *hal_i2c1_bus(void);
const suf_i2c_bus_t *hal_i2c2_bus(void);

void hal_haptics_init(void);

/* UART3 is reserved for the radio. Initialization selects the shared UART
 * root clock. Call only when no other LPUART depends on that root. */
bool hal_uart3_init(uint32_t baud);
/* Report UART errors to the HCI owner, which must restart the radio session. */
int hal_uart3_rx(uint8_t *data, size_t capacity, size_t *received);
int hal_uart3_tx(void *ctx, const uint8_t *data, size_t len);
bool hal_bt_reset_with_cts_strap(void);

void hal_sai1_init_48k_16bit(void);

void hal_bq2742x_wake_pulse(void);
void hal_enter_stop_sleep(void);
void hal_pmic_kill(void);

uint32_t hal_flash_read_u32(uint32_t addr);
const suf_wifi_hal_t *hal_wifi_hal(void);
const suf_board_ops_t *hal_rt1061_board_ops(void);
void hal_reboot_normal(void);

#ifdef __cplusplus
}
#endif

#endif /* SUF_HAL_RT1061_H */
