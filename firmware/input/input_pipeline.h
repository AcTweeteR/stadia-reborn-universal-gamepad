/* SPDX-License-Identifier: MIT */
#ifndef SUF_INPUT_PIPELINE_H
#define SUF_INPUT_PIPELINE_H

#include "../core/suf_types.h"
#include "../settings/settings.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SUF_SHORT_PRESS_MAX_MS      350u
#define SUF_LONG_PRESS_MIN_MS       600u
#define SUF_STICK_MOVE_SUPPRESS     2000

typedef struct {
    bool held;
    bool long_fired;
    bool rs_moved;
    uint32_t press_start_ms;
} suf_special_btn_state_t;

typedef struct {
    suf_special_btn_state_t assistant;
    suf_special_btn_state_t capture;
} suf_input_ctx_t;

void suf_input_init(suf_input_ctx_t *ctx);

void suf_input_process(
    suf_input_ctx_t *ctx,
    const suf_raw_input_t *raw,
    const suf_settings_t *cfg,
    uint32_t now_ms,
    suf_input_state_t *out);

/* Tandem Mode passthrough: merges secondary host controller state into out. */
void suf_input_merge_tandem(
    suf_input_state_t *primary,
    const suf_input_state_t *secondary,
    bool enabled);

/* Helper exposed for unit verification of integer curves and deadzones. */
int32_t suf_input_apply_curve(int32_t val, suf_curve_t curve);
void suf_input_apply_deadzone(
    int32_t in_x, int32_t in_y,
    uint16_t dz, uint16_t outer,
    suf_dz_mode_t mode,
    int32_t *out_x, int32_t *out_y);

#ifdef __cplusplus
}
#endif

#endif /* SUF_INPUT_PIPELINE_H */
