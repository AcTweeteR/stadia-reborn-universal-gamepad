/* SPDX-License-Identifier: MIT */
#pragma once
#include <stdint.h>
#include <stdbool.h>

typedef struct {
    volatile uint16_t *regs;
    void (*gate)(unsigned side, bool enabled);
    uint16_t period;
    bool configured;
    volatile bool failed;
    volatile uint32_t last_update;
    volatile bool driving;
} suf_pwm_t;

bool suf_pwm_init(suf_pwm_t *p, volatile uint16_t *regs, void (*gate)(unsigned, bool), uint32_t ipg);
bool suf_pwm_apply(suf_pwm_t *p, uint16_t left, uint16_t right, uint32_t now);
void suf_pwm_watchdog(suf_pwm_t *p, uint32_t now);
