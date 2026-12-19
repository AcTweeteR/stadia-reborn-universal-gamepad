/* SPDX-License-Identifier: MIT */
#include "ble_crypto.h"

/* Standard FIPS-197 forward S-box (256 bytes in .rodata). */
static const uint8_t k_aes_sbox[256] = {
    0x63u, 0x7Cu, 0x77u, 0x7Bu, 0xF2u, 0x6Bu, 0x6Fu, 0xC5u,
    0x30u, 0x01u, 0x67u, 0x2Bu, 0xFEu, 0xD7u, 0xABu, 0x76u,
    0xCAu, 0x82u, 0xC9u, 0x7Du, 0xFAu, 0x59u, 0x47u, 0xF0u,
    0xADu, 0xD4u, 0xA2u, 0xAFu, 0x9Cu, 0xA4u, 0x72u, 0xC0u,
    0xB7u, 0xFDu, 0x93u, 0x26u, 0x36u, 0x3Fu, 0xF7u, 0xCCu,
    0x34u, 0xA5u, 0xE5u, 0xF1u, 0x71u, 0xD8u, 0x31u, 0x15u,
    0x04u, 0xC7u, 0x23u, 0xC3u, 0x18u, 0x96u, 0x05u, 0x9Au,
    0x07u, 0x12u, 0x80u, 0xE2u, 0xEBu, 0x27u, 0xB2u, 0x75u,
    0x09u, 0x83u, 0x2Cu, 0x1Au, 0x1Bu, 0x6Eu, 0x5Au, 0xA0u,
    0x52u, 0x3Bu, 0xD6u, 0xB3u, 0x29u, 0xE3u, 0x2Fu, 0x84u,
    0x53u, 0xD1u, 0x00u, 0xEDu, 0x20u, 0xFCu, 0xB1u, 0x5Bu,
    0x6Au, 0xCBu, 0xBEu, 0x39u, 0x4Au, 0x4Cu, 0x58u, 0xCFu,
    0xD0u, 0xEFu, 0xAAu, 0xFBu, 0x43u, 0x4Du, 0x33u, 0x85u,
    0x45u, 0xF9u, 0x02u, 0x7Fu, 0x50u, 0x3Cu, 0x9Fu, 0xA8u,
    0x51u, 0xA3u, 0x40u, 0x8Fu, 0x92u, 0x9Du, 0x38u, 0xF5u,
    0xBCu, 0xB6u, 0xDAu, 0x21u, 0x10u, 0xFFu, 0xF3u, 0xD2u,
    0xCDu, 0x0Cu, 0x13u, 0xECu, 0x5Fu, 0x97u, 0x44u, 0x17u,
    0xC4u, 0xA7u, 0x7Eu, 0x3Du, 0x64u, 0x5Du, 0x19u, 0x73u,
    0x60u, 0x81u, 0x4Fu, 0xDCu, 0x22u, 0x2Au, 0x90u, 0x88u,
    0x46u, 0xEEu, 0xB8u, 0x14u, 0xDEu, 0x5Eu, 0x0Bu, 0xDBu,
    0xE0u, 0x32u, 0x3Au, 0x0Au, 0x49u, 0x06u, 0x24u, 0x5Cu,
    0xC2u, 0xD3u, 0xACu, 0x62u, 0x91u, 0x95u, 0xE4u, 0x79u,
    0xE7u, 0xC8u, 0x37u, 0x6Du, 0x8Du, 0xD5u, 0x4Eu, 0xA9u,
    0x6Cu, 0x56u, 0xF4u, 0xEAu, 0x65u, 0x7Au, 0xAEu, 0x08u,
    0xBAu, 0x78u, 0x25u, 0x2Eu, 0x1Cu, 0xA6u, 0xB4u, 0xC6u,
    0xE8u, 0xDDu, 0x74u, 0x1Fu, 0x4Bu, 0xBDu, 0x8Bu, 0x8Au,
    0x70u, 0x3Eu, 0xB5u, 0x66u, 0x48u, 0x03u, 0xF6u, 0x0Eu,
    0x61u, 0x35u, 0x57u, 0xB9u, 0x86u, 0xC1u, 0x1Du, 0x9Eu,
    0xE1u, 0xF8u, 0x98u, 0x11u, 0x69u, 0xD9u, 0x8Eu, 0x94u,
    0x9Bu, 0x1Eu, 0x87u, 0xE9u, 0xCEu, 0x55u, 0x28u, 0xDFu,
    0x8Cu, 0xA1u, 0x89u, 0x0Du, 0xBFu, 0xE6u, 0x42u, 0x68u,
    0x41u, 0x99u, 0x2Du, 0x0Fu, 0xB0u, 0x54u, 0xBBu, 0x16u
};

static const uint8_t k_aes_rcon[10] = {
    0x01u, 0x02u, 0x04u, 0x08u, 0x10u, 0x20u, 0x40u, 0x80u, 0x1Bu, 0x36u
};

static uint8_t aes_xtime(uint8_t x) {
    uint8_t hi = (uint8_t)(x >> 7);
    return (uint8_t)((uint8_t)(x << 1) ^ (uint8_t)(hi * 0x1Bu));
}

void suf_ble_secure_zero(void *ptr, size_t len) {
    if (ptr == NULL) {
        return;
    }
    volatile uint8_t *p = (volatile uint8_t *)ptr;
    for (size_t i = 0u; i < len; i++) {
        p[i] = 0u;
    }
}

void suf_ble_reverse_bytes(uint8_t *dst, const uint8_t *src, size_t len) {
    if (dst == NULL || src == NULL) {
        return;
    }
    if (dst == src) {
        for (size_t i = 0u; i < len / 2u; i++) {
            uint8_t tmp = dst[i];
            dst[i] = dst[len - 1u - i];
            dst[len - 1u - i] = tmp;
        }
        return;
    }
    for (size_t i = 0u; i < len; i++) {
        dst[i] = src[len - 1u - i];
    }
}

bool suf_ble_ct_equal(const uint8_t *a, const uint8_t *b, size_t len) {
    if (a == NULL || b == NULL) {
        return false;
    }
    uint8_t diff = 0u;
    for (size_t i = 0u; i < len; i++) {
        diff |= (uint8_t)(a[i] ^ b[i]);
    }
    return diff == 0u;
}

void suf_aes128_encrypt(const uint8_t key[16], const uint8_t in[16], uint8_t out[16]) {
    if (key == NULL || in == NULL || out == NULL) {
        return;
    }

    uint8_t state[16];
    uint8_t rk[16];
    for (size_t i = 0u; i < 16u; i++) {
        rk[i] = key[i];
        state[i] = (uint8_t)(in[i] ^ rk[i]);
    }

    for (size_t round = 0u; round < 10u; round++) {
        /* SubBytes */
        for (size_t i = 0u; i < 16u; i++) {
            state[i] = k_aes_sbox[state[i]];
        }

        /* ShiftRows (column-major state[row + 4 * col]) */
        uint8_t t = state[1];
        state[1] = state[5];
        state[5] = state[9];
        state[9] = state[13];
        state[13] = t;

        t = state[2];
        state[2] = state[10];
        state[10] = t;
        t = state[6];
        state[6] = state[14];
        state[14] = t;

        t = state[15];
        state[15] = state[11];
        state[11] = state[7];
        state[7] = state[3];
        state[3] = t;

        /* MixColumns (skipped on final round) */
        if (round < 9u) {
            for (size_t c = 0u; c < 16u; c += 4u) {
                uint8_t s0 = state[c];
                uint8_t s1 = state[c + 1u];
                uint8_t s2 = state[c + 2u];
                uint8_t s3 = state[c + 3u];
                uint8_t xr = (uint8_t)(s0 ^ s1 ^ s2 ^ s3);
                state[c]      ^= (uint8_t)(xr ^ aes_xtime((uint8_t)(s0 ^ s1)));
                state[c + 1u] ^= (uint8_t)(xr ^ aes_xtime((uint8_t)(s1 ^ s2)));
                state[c + 2u] ^= (uint8_t)(xr ^ aes_xtime((uint8_t)(s2 ^ s3)));
                state[c + 3u] ^= (uint8_t)(xr ^ aes_xtime((uint8_t)(s3 ^ s0)));
            }
        }

        /* On-the-fly key schedule expansion (saves 160 B stack over full schedule). */
        rk[0] ^= (uint8_t)(k_aes_sbox[rk[13]] ^ k_aes_rcon[round]);
        rk[1] ^= k_aes_sbox[rk[14]];
        rk[2] ^= k_aes_sbox[rk[15]];
        rk[3] ^= k_aes_sbox[rk[12]];
        for (size_t i = 4u; i < 16u; i++) {
            rk[i] ^= rk[i - 4u];
        }

        /* AddRoundKey */
        for (size_t i = 0u; i < 16u; i++) {
            state[i] ^= rk[i];
        }
    }

    suf_memcpy(out, state, 16u);
    suf_ble_secure_zero(rk, sizeof(rk));
    suf_ble_secure_zero(state, sizeof(state));
}

void suf_smp_e(const uint8_t key[16], const uint8_t plaintext[16], uint8_t out[16]) {
    suf_aes128_encrypt(key, plaintext, out);
}

void suf_smp_c1(
    const uint8_t k[16],
    const uint8_t r[16],
    const uint8_t preq[7],
    const uint8_t pres[7],
    uint8_t iat,
    const uint8_t ia[6],
    uint8_t rat,
    const uint8_t ra[6],
    uint8_t out[16]) {
    if (k == NULL || r == NULL || preq == NULL || pres == NULL ||
        ia == NULL || ra == NULL || out == NULL) {
        return;
    }

    uint8_t p1[16];
    uint8_t p2[16];
    uint8_t tmp[16];

    /* p1 = pres || preq || rat' || iat' (MSB..LSB) */
    suf_memcpy(p1, pres, 7u);
    suf_memcpy(p1 + 7u, preq, 7u);
    p1[14] = (uint8_t)(rat & 0x01u);
    p1[15] = (uint8_t)(iat & 0x01u);

    /* p2 = 0x00000000 || ia || ra (MSB..LSB) */
    suf_memset(p2, 0u, 4u);
    suf_memcpy(p2 + 4u, ia, 6u);
    suf_memcpy(p2 + 10u, ra, 6u);

    for (size_t i = 0u; i < 16u; i++) {
        tmp[i] = (uint8_t)(r[i] ^ p1[i]);
    }
    suf_smp_e(k, tmp, tmp);
    for (size_t i = 0u; i < 16u; i++) {
        tmp[i] ^= p2[i];
    }
    suf_smp_e(k, tmp, out);

    suf_ble_secure_zero(p1, sizeof(p1));
    suf_ble_secure_zero(p2, sizeof(p2));
    suf_ble_secure_zero(tmp, sizeof(tmp));
}

void suf_smp_s1(
    const uint8_t k[16],
    const uint8_t r1[16],
    const uint8_t r2[16],
    uint8_t out[16]) {
    if (k == NULL || r1 == NULL || r2 == NULL || out == NULL) {
        return;
    }

    uint8_t r_prime[16];
    /* Least-significant 64 bits of r1, then least-significant 64 bits of r2. */
    suf_memcpy(r_prime, r1 + 8u, 8u);
    suf_memcpy(r_prime + 8u, r2 + 8u, 8u);
    suf_smp_e(k, r_prime, out);
    suf_ble_secure_zero(r_prime, sizeof(r_prime));
}
