/* SPDX-License-Identifier: MIT */
#ifndef SUF_BLE_CRYPTO_H
#define SUF_BLE_CRYPTO_H

#include "../core/suf_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Caller-supplied CSPRNG / board TRNG callback. Return true on success. */
typedef bool (*suf_ble_entropy_fn)(void *ctx, uint8_t *out, size_t len);

/*
 * Standard FIPS-197 AES-128 single-block encryption (big-endian / MSB-first
 * 16-byte key and block, as defined by FIPS-197). Safe for in-place out == in
 * or out == key.
 */
void suf_aes128_encrypt(const uint8_t key[16], const uint8_t in[16], uint8_t out[16]);

/*
 * Bluetooth Core Spec Vol 3 Part H §2.2.1 security function e(key, plaintext).
 * All arrays are 128-bit MSB-first (big-endian): index 0 is octet 15 (MSB),
 * index 15 is octet 0 (LSB).
 */
void suf_smp_e(const uint8_t key[16], const uint8_t plaintext[16], uint8_t out[16]);

/*
 * Bluetooth Core Spec Vol 3 Part H §2.2.3 confirm value generation function c1:
 *   p1 = pres || preq || rat' || iat'
 *   p2 = 0x00000000 || ia || ra
 *   c1 = e(k, e(k, r ^ p1) ^ p2)
 * All multi-byte arrays are MSB-first (big-endian), matching Core Spec Appendix D.1.
 * SMP wire fields (LSB-first) must be reversed before passing to suf_smp_c1.
 */
void suf_smp_c1(
    const uint8_t k[16],
    const uint8_t r[16],
    const uint8_t preq[7],
    const uint8_t pres[7],
    uint8_t iat,
    const uint8_t ia[6],
    uint8_t rat,
    const uint8_t ra[6],
    uint8_t out[16]);

/*
 * Bluetooth Core Spec Vol 3 Part H §2.2.4 key generation function s1:
 *   r' = r1[63:0] || r2[63:0]
 *   s1 = e(k, r')
 * For Legacy Pairing STK, r1 is Srand (responder) and r2 is Mrand (initiator).
 * All arrays are MSB-first (big-endian), matching Core Spec Appendix D.2.
 */
void suf_smp_s1(
    const uint8_t k[16],
    const uint8_t r1[16],
    const uint8_t r2[16],
    uint8_t out[16]);

/* Reverse byte order between SMP LSB-first wire format and MSB-first crypto format. */
void suf_ble_reverse_bytes(uint8_t *dst, const uint8_t *src, size_t len);

/* Constant-time equality comparison for MAC/confirm verification. */
bool suf_ble_ct_equal(const uint8_t *a, const uint8_t *b, size_t len);

/* Zero sensitive stack/state bytes without dead-store elimination. */
void suf_ble_secure_zero(void *ptr, size_t len);

#ifdef __cplusplus
}
#endif

#endif /* SUF_BLE_CRYPTO_H */
