/* SPDX-License-Identifier: MIT */
#ifndef SUF_TS3A227E_H
#define SUF_TS3A227E_H

#include "../core/suf_types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SUF_TS3A227E_I2C_ADDR       0x3Bu
#define SUF_TS3A227E_REG_ACCESSORY  0x0Bu

/* Accessory status (0x0B) bits. */
#define SUF_TS3A227E_BIT_DET        (1u << 0) /* Jack inserted */
#define SUF_TS3A227E_BIT_OMTP       (1u << 1)
#define SUF_TS3A227E_BIT_MIC        (1u << 2) /* 4-pole headset with mic */
#define SUF_TS3A227E_BIT_SW3        (1u << 3)
#define SUF_TS3A227E_BIT_SW2        (1u << 4) /* Vol- */
#define SUF_TS3A227E_BIT_SW1        (1u << 5) /* Vol+ */
#define SUF_TS3A227E_BIT_SW0        (1u << 6) /* Play/Pause / Hook */

#define SUF_INLINE_BTN_PLAY         (1u << 0)
#define SUF_INLINE_BTN_VOL_UP       (1u << 1)
#define SUF_INLINE_BTN_VOL_DOWN     (1u << 2)

#define SUF_JACK_DEBOUNCE_MS        50u

typedef struct {
    suf_jack_state_t jack;
    uint8_t inline_buttons;
} suf_ts3a227e_sample_t;

typedef struct {
    const suf_i2c_bus_t *bus;
    suf_jack_state_t stable_jack;
    suf_jack_state_t pending_jack;
    uint32_t pending_since_ms;
    bool pending_active;
    uint8_t inline_buttons;
} suf_ts3a227e_t;

void suf_ts3a227e_init(suf_ts3a227e_t *dev, const suf_i2c_bus_t *bus);
void suf_ts3a227e_decode_status(uint8_t reg_0b, suf_ts3a227e_sample_t *out);

/* Non-blocking debounced poll; returns true if stable_jack changed. */
bool suf_ts3a227e_poll(suf_ts3a227e_t *dev, uint32_t now_ms);

#ifdef __cplusplus
}
#endif

#endif /* SUF_TS3A227E_H */
