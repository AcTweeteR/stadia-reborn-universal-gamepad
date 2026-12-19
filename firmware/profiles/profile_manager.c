/* SPDX-License-Identifier: MIT */
#include "profile.h"

static const suf_profile_ops_t *const k_profiles[SUF_PROFILE_COUNT] = {
    &suf_profile_xinput_ops,
    &suf_profile_universal_hid_ops,
    &suf_profile_stadia_ops,
    &suf_profile_switch_pro_ops,
    &suf_profile_ds4_ops
};

const suf_profile_ops_t *suf_profile_get(suf_profile_id_t id) {
    if ((uint32_t)id >= (uint32_t)SUF_PROFILE_COUNT) {
        return NULL;
    }
    return k_profiles[id];
}

size_t suf_profile_encode_input(
    suf_profile_id_t id,
    const suf_input_state_t *state,
    suf_profile_runtime_t *rt,
    uint8_t *buf,
    size_t max_len) {
    const suf_profile_ops_t *ops = suf_profile_get(id);
    if (ops == NULL || ops->encode_input == NULL || state == NULL || buf == NULL) {
        return 0u;
    }
    return ops->encode_input(state, rt, buf, max_len);
}

bool suf_profile_decode_output(
    suf_profile_id_t id,
    const uint8_t *buf,
    size_t len,
    suf_profile_runtime_t *rt,
    suf_haptics_cmd_t *haptics_out,
    suf_led_cue_t *led_out) {
    const suf_profile_ops_t *ops = suf_profile_get(id);
    if (ops == NULL || ops->decode_output == NULL || buf == NULL) {
        return false;
    }
    return ops->decode_output(buf, len, rt, haptics_out, led_out);
}
