/* SPDX-License-Identifier: MIT */
#ifndef FLOW_SCHEMA_RT_H
#define FLOW_SCHEMA_RT_H

#include <limits.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * FLOW_SCHEMA_RT — Layer 0 Freestanding Schema Runtime Preamble
 * ============================================================================
 * Shared alignment, static-assert, and two's-complement scalar sign-decode
 * helpers for generated 64-byte arena ABI headers. Zero libc, zero stdio.
 * ============================================================================ */

#ifndef FLOW_SCHEMA_ALIGN64
#if defined(_MSC_VER)
#define FLOW_SCHEMA_ALIGN64 __declspec(align(64))
#else
#define FLOW_SCHEMA_ALIGN64 __attribute__((aligned(64)))
#endif
#if defined(__cplusplus)
#define FLOW_SCHEMA_STATIC_ASSERT(cond, msg) static_assert((cond), msg)
#define FLOW_SCHEMA_STATIC_ASSERT64(T)                  \
    static_assert(sizeof(T) == 64U, #T " must be 64B"); \
    static_assert(alignof(T) == 64U, #T " must be 64B aligned")
#else
#define FLOW_SCHEMA_STATIC_ASSERT(cond, msg) _Static_assert((cond), msg)
#define FLOW_SCHEMA_STATIC_ASSERT64(T)                   \
    _Static_assert(sizeof(T) == 64U, #T " must be 64B"); \
    _Static_assert(_Alignof(T) == 64U, #T " must be 64B aligned")
#endif

static inline char flow_schema__u8_to_cchar(uint8_t u) {
#if CHAR_MIN < 0
    return (u <= (uint8_t)CHAR_MAX) ? (char)u : (char)(-(int32_t)((uint8_t)(~u)) - INT32_C(1));
#else
    return (char)u;
#endif
}

static inline int16_t flow_schema__u16_to_i16(uint16_t u) {
    return (u <= (uint16_t)INT16_MAX) ? (int16_t)u
                                      : (int16_t)(-(int32_t)((uint16_t)(~u)) - INT32_C(1));
}

static inline int32_t flow_schema__u32_to_i32(uint32_t u) {
    return (u <= (uint32_t)INT32_MAX) ? (int32_t)u : -(int32_t)(~u) - INT32_C(1);
}

static inline int64_t flow_schema__u64_to_i64(uint64_t u) {
    return (u <= (uint64_t)INT64_MAX) ? (int64_t)u : -(int64_t)(~u) - INT64_C(1);
}
#endif /* FLOW_SCHEMA_ALIGN64 */

#ifdef __cplusplus
}
#endif

#endif /* FLOW_SCHEMA_RT_H */
