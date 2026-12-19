/* SPDX-License-Identifier: MIT */
/* Minimal freestanding <inttypes.h> shim for TinyUSB without newlib. */
#ifndef SUF_FREESTANDING_INTTYPES_H
#define SUF_FREESTANDING_INTTYPES_H

#include <stdint.h>

#define PRIu8  "u"
#define PRIu16 "u"
#define PRIu32 "lu"
#define PRId32 "ld"
#define PRIx8  "x"
#define PRIx16 "x"
#define PRIx32 "lx"
#define PRIX8  "X"
#define PRIX16 "X"
#define PRIX32 "lX"

#endif
