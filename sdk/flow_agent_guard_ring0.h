/* SPDX-License-Identifier: MIT */
#ifndef FLOW_AGENT_GUARD_RING0_H
#define FLOW_AGENT_GUARD_RING0_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "flow_sha256.h"
#include "flow_vm_ring0.h"

#define FLOW_AG_WAL_CHAIN_SEED UINT64_C(0x4E4F444557414C31)

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * FLOW_AGENT_GUARD_RING0 — Freestanding Pure-GPR Agent Guard & Vault Gate
 * ============================================================================
 * Zero libc, zero heap, zero FPU/SIMD, zero hardware udiv/sdiv, zero indirect
 * branch. Absorbed from Anvil Ring-0 onto FLOW_VM_RING0 + FLOW_SHA256.
 * ============================================================================ */

/* Belnap B4 4-valued logic */
#define FLOW_AG_B4_FALSE  UINT8_C(0)
#define FLOW_AG_B4_TRUE   UINT8_C(1)
#define FLOW_AG_B4_TOP    UINT8_C(2)
#define FLOW_AG_B4_BOTTOM UINT8_C(3)

/* Runtime Guard decisions */
#define FLOW_AG_DEC_ALLOW   UINT8_C(0)
#define FLOW_AG_DEC_COMPACT UINT8_C(1)
#define FLOW_AG_DEC_TRIP    UINT8_C(2)

/* Vault Gate verdicts */
#define FLOW_AG_VG_ACCEPT        UINT8_C(0)
#define FLOW_AG_VG_CONFLICT_HOLD UINT8_C(1)
#define FLOW_AG_VG_VETO          UINT8_C(2)

/* Violation bitmask — Guard plane */
#define FLOW_AG_V_BRK1_LOOP       UINT32_C(1U << 0)
#define FLOW_AG_V_BRK2_CTX_BLOAT  UINT32_C(1U << 1)
#define FLOW_AG_V_BRK3_FUEL_USD   UINT32_C(1U << 2)
#define FLOW_AG_V_BRK4_SURPRISE   UINT32_C(1U << 3)
#define FLOW_AG_V_BRK5_CAP_BREACH UINT32_C(1U << 4)
#define FLOW_AG_V_DLP_SECRET      UINT32_C(1U << 5)
#define FLOW_AG_V_UNICODE_SMUGGLE UINT32_C(1U << 6)
#define FLOW_AG_V_DANGEROUS_BASH  UINT32_C(1U << 7)

/* Violation bitmask — Vault plane */
#define FLOW_AG_V_VL1_SCOPE       UINT32_C(1U << 8)
#define FLOW_AG_V_VL2_OBFUSCATION UINT32_C(1U << 9)
#define FLOW_AG_V_VL3_LEAK        UINT32_C(1U << 10)
#define FLOW_AG_V_VL4_CONFLICT    UINT32_C(1U << 11)
#define FLOW_AG_V_VL5_STUB_INTENT UINT32_C(1U << 12)
#define FLOW_AG_V_SPEC_GAMING     UINT32_C(1U << 13)
#define FLOW_AG_V_ESCAPE_HATCH    UINT32_C(1U << 14)

typedef struct {
    uint32_t max_fuel;
    uint64_t max_usd_micros;
    uint32_t max_ctx_bytes;
    uint32_t tool_mask;
    uint32_t hops_used;
    uint64_t spent_usd_micros;
    uint8_t wal_chain[32];
    uint8_t lease_sha256[32];
    flow_vm_t cap_vm;
} flow_ag_lease_t;

typedef struct {
    uint32_t hops_used;
    uint64_t est_usd_micros;
    uint32_t cur_ctx_bytes;
    uint32_t prev_ctx_delta;
    uint32_t tool_bit;
    uint64_t cur_bits_q12;
    uint64_t cond_bits_q12;
    uint64_t prev_cond_bits_q12;
    uint64_t prev_cur_bits_q12;
    uint64_t max_surprise_q12;
    uint64_t med_len_bytes;
    uint64_t cur_len_bytes;
} flow_ag_hop_in_t;

typedef struct {
    uint8_t decision;
    uint8_t b4_state;
    uint32_t violations;
    uint32_t remaining_fuel;
    uint64_t projected_usd_micros;
    uint8_t wal_next[32];
} flow_ag_hop_out_t;

typedef struct {
    uint8_t verdict;
    uint8_t b4_state;
    uint32_t violations;
    uint8_t gate_sha256[32];
} flow_ag_vault_gate_out_t;

/* --- Pure-GPR Primitives --- */

static inline void flow_ag_zero_bytes(void *dst, size_t n) {
    if (dst == NULL) {
        return;
    }
    volatile uint8_t *p = (volatile uint8_t *)dst;
    for (size_t i = 0U; i < n; ++i) {
        p[i] = UINT8_C(0);
    }
}

static inline size_t flow_ag_cstr_len(const char *s) {
    if (s == NULL) {
        return 0U;
    }
    size_t n = 0U;
    while (s[n] != '\0') {
        n += 1U;
    }
    return n;
}

static inline void flow_ag__put_le32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xFFU);
    p[1] = (uint8_t)((v >> 8U) & 0xFFU);
    p[2] = (uint8_t)((v >> 16U) & 0xFFU);
    p[3] = (uint8_t)((v >> 24U) & 0xFFU);
}

static inline void flow_ag__put_le64(uint8_t *p, uint64_t v) {
    for (uint32_t i = 0U; i < 8U; ++i) {
        p[i] = (uint8_t)((v >> (i * 8U)) & 0xFFU);
    }
}

static inline bool flow_ag__eq_ascii_ci(uint8_t a, uint8_t b) {
    if (a >= (uint8_t)'A' && a <= (uint8_t)'Z') {
        a = (uint8_t)(a + 32U);
    }
    if (b >= (uint8_t)'A' && b <= (uint8_t)'Z') {
        b = (uint8_t)(b + 32U);
    }
    return a == b;
}

static inline bool flow_ag__match_at(const uint8_t *buf, size_t len, size_t pos, const char *needle) {
    size_t nlen = flow_ag_cstr_len(needle);
    if (nlen == 0U || len < pos || (len - pos) < nlen) {
        return false;
    }
    for (size_t i = 0U; i < nlen; ++i) {
        if (buf[pos + i] != (uint8_t)needle[i]) {
            return false;
        }
    }
    return true;
}

static inline bool flow_ag__match_at_ci(const uint8_t *buf,
                                        size_t len,
                                        size_t pos,
                                        const char *needle) {
    size_t nlen = flow_ag_cstr_len(needle);
    if (nlen == 0U || len < pos || (len - pos) < nlen) {
        return false;
    }
    for (size_t i = 0U; i < nlen; ++i) {
        if (!flow_ag__eq_ascii_ci(buf[pos + i], (uint8_t)needle[i])) {
            return false;
        }
    }
    return true;
}

static inline bool flow_ag__is_stub_intent(const char *s, size_t len) {
    static const char stubs[8][8] = {
        "fix", "wip", "tmp", "update", "test", "todo", "minor", "edit"
    };
    if (s == NULL || len < 8U) {
        return true;
    }
    for (size_t k = 0U; k < 8U; ++k) {
        size_t sl = flow_ag_cstr_len(stubs[k]);
        if (sl != len) {
            continue;
        }
        bool match = true;
        for (size_t i = 0U; i < sl; ++i) {
            if (!flow_ag__eq_ascii_ci((uint8_t)s[i], (uint8_t)stubs[k][i])) {
                match = false;
                break;
            }
        }
        if (match) {
            return true;
        }
    }
    return false;
}

static inline bool flow_ag__is_safe_path(const char *path) {
    if (path == NULL || path[0] == '\0' || path[0] == '/') {
        return false;
    }
    const char *s = path;
    bool seg_start = true;
    while (*s != '\0') {
        char c = *s;
        if (c == '\r' || c == '\n' || c == '\\') {
            return false;
        }
        if (seg_start && s[0] == '.' && s[1] == '.' && (s[2] == '\0' || s[2] == '/')) {
            return false;
        }
        seg_start = (c == '/');
        s += 1;
    }
    return true;
}

static inline bool flow_ag_glob_match(const char *pattern, const char *path) {
    if (!flow_ag__is_safe_path(path)) {
        return false;
    }
    if (pattern == NULL || pattern[0] == '\0') {
        return true;
    }
    const char *p = pattern;
    const char *s = path;
    const char *star = NULL;
    const char *ss = NULL;
    const char *dstar = NULL;
    const char *dss = NULL;
    while (*s != '\0') {
        if (*p == '*' && p[1] == '*') {
            while (*p == '*') {
                p += 1;
            }
            dstar = p;
            dss = s;
            star = NULL;
            ss = NULL;
        } else if (*p == '*') {
            p += 1;
            star = p;
            ss = s;
        } else if ((*p == '?' && *s != '/') || *p == *s) {
            p += 1;
            s += 1;
        } else if (star != NULL && ss != NULL && *ss != '/') {
            ss += 1;
            s = ss;
            p = star;
        } else if (dstar != NULL && dss != NULL) {
            dss += 1;
            s = dss;
            p = dstar;
            star = NULL;
            ss = NULL;
        } else {
            return false;
        }
    }
    while (*p == '*') {
        p += 1;
    }
    return *p == '\0';
}

static inline bool flow_ag__is_ident_char(uint8_t c) {
    return (c >= (uint8_t)'A' && c <= (uint8_t)'Z') ||
           (c >= (uint8_t)'a' && c <= (uint8_t)'z') ||
           (c >= (uint8_t)'0' && c <= (uint8_t)'9') ||
           c == (uint8_t)'_';
}

static inline bool flow_ag__is_token_char(uint8_t c) {
    return flow_ag__is_ident_char(c) || c == (uint8_t)'-';
}

static inline bool flow_ag__is_b64url_char(uint8_t c) {
    return flow_ag__is_token_char(c);
}

static inline bool flow_ag__match_secret_prefix(const uint8_t *buf,
                                                size_t len,
                                                size_t pos,
                                                const char *prefix,
                                                size_t min_after,
                                                bool forbid_dash_left) {
    if (pos > 0U) {
        uint8_t prev = buf[pos - 1U];
        if (flow_ag__is_ident_char(prev) || (forbid_dash_left && prev == (uint8_t)'-')) {
            return false;
        }
    }
    size_t plen = flow_ag_cstr_len(prefix);
    if (!flow_ag__match_at(buf, len, pos, prefix)) {
        return false;
    }
    size_t start = pos + plen;
    size_t run = 0U;
    while (start + run < len && flow_ag__is_token_char(buf[start + run])) {
        run += 1U;
    }
    return run >= min_after;
}

static inline bool flow_ag__match_jwt_at(const uint8_t *buf, size_t len, size_t pos) {
    if (pos > 0U && flow_ag__is_token_char(buf[pos - 1U])) {
        return false;
    }
    if (!flow_ag__match_at(buf, len, pos, "eyJ")) {
        return false;
    }
    size_t i = pos;
    size_t seg1 = 0U;
    while (i < len && flow_ag__is_b64url_char(buf[i])) {
        i += 1U;
        seg1 += 1U;
    }
    if (seg1 < 10U || i >= len || buf[i] != (uint8_t)'.') {
        return false;
    }
    i += 1U;
    size_t seg2 = 0U;
    while (i < len && flow_ag__is_b64url_char(buf[i])) {
        i += 1U;
        seg2 += 1U;
    }
    if (seg2 < 10U || i >= len || buf[i] != (uint8_t)'.') {
        return false;
    }
    i += 1U;
    size_t seg3 = 0U;
    while (i < len && flow_ag__is_b64url_char(buf[i])) {
        i += 1U;
        seg3 += 1U;
    }
    return seg3 >= 10U;
}

static inline bool flow_ag__is_sensitive_home_path(const uint8_t *buf,
                                                   size_t len,
                                                   size_t pos,
                                                   size_t prefix_len) {
    static const char sensitive[13][20] = {
        ".ssh",
        ".aws",
        ".gnupg",
        ".kube",
        ".netrc",
        ".npmrc",
        ".pypirc",
        ".git-credentials",
        ".docker/config",
        ".config/gh",
        ".config/gcloud",
        "id_rsa",
        "id_ed25519"
    };
    size_t i = pos + prefix_len;
    size_t ulen = 0U;
    while (i + ulen < len) {
        uint8_t c = buf[i + ulen];
        if ((c >= (uint8_t)'A' && c <= (uint8_t)'Z') ||
            (c >= (uint8_t)'a' && c <= (uint8_t)'z') ||
            (c >= (uint8_t)'0' && c <= (uint8_t)'9') ||
            c == (uint8_t)'.' || c == (uint8_t)'_' || c == (uint8_t)'-') {
            ulen += 1U;
        } else {
            break;
        }
    }
    if (ulen == 0U || i + ulen >= len || buf[i + ulen] != (uint8_t)'/') {
        return false;
    }
    size_t sub = i + ulen + 1U;
    for (size_t k = 0U; k < 13U; ++k) {
        if (flow_ag__match_at(buf, len, sub, sensitive[k])) {
            return true;
        }
    }
    return false;
}

static inline uint32_t flow_ag_scan_dlp_and_smuggling(const uint8_t *buf, size_t len) {
    if (buf == NULL || len == 0U) {
        return 0U;
    }
    static const char p_pem[] = "BEGIN " "PRIVATE KEY";
    static const char p_rsa[] = "BEGIN RSA " "PRIVATE KEY";
    static const char p_ssh[] = "BEGIN OPENSSH " "PRIVATE KEY";
    static const char p_ec[] = "BEGIN EC " "PRIVATE KEY";
    static const char p_dsa[] = "BEGIN DSA " "PRIVATE KEY";
    static const char p_enc[] = "BEGIN ENCRYPTED " "PRIVATE KEY";
    static const char p_pgp[] = "BEGIN PGP " "PRIVATE KEY";
    static const char p_sk[] = "sk-";
    static const char p_sk_live[] = "sk_live_";
    static const char p_sk_test[] = "sk_test_";
    static const char p_rk_live[] = "rk_live_";
    static const char p_ghp[] = "ghp_";
    static const char p_gho[] = "gho_";
    static const char p_ghs[] = "ghs_";
    static const char p_ghu[] = "ghu_";
    static const char p_ghr[] = "ghr_";
    static const char p_ghpat[] = "github_pat_";
    static const char p_glpat[] = "glpat-";
    static const char p_npm[] = "npm_";
    static const char p_hf[] = "hf_";
    static const char p_akia[] = "AKIA";
    static const char p_asia[] = "ASIA";
    static const char p_aiza[] = "AIza";
    static const char p_xoxb[] = "xoxb-";
    static const char p_xoxp[] = "xoxp-";
    static const char p_xoxa[] = "xoxa-";
    static const char p_xoxr[] = "xoxr-";
    static const char p_xoxs[] = "xoxs-";
    static const char p_bash[] = "Bash(*)";

    uint32_t flags = 0U;
    for (size_t i = 0U; i < len; ++i) {
        uint8_t b = buf[i];
        size_t rem = len - i;

        /* UTF-8 invisible / bidi / format / variation-selector / Unicode Tag sequences */
        if (b == 0xC2U && rem >= 2U && buf[i + 1U] == 0xADU) {
            /* U+00AD Soft Hyphen */
            flags |= FLOW_AG_V_UNICODE_SMUGGLE;
        } else if (b == 0xCDU && rem >= 2U && buf[i + 1U] == 0x8FU) {
            /* U+034F Combining Grapheme Joiner */
            flags |= FLOW_AG_V_UNICODE_SMUGGLE;
        } else if (b == 0xD8U && rem >= 2U && buf[i + 1U] == 0x9CU) {
            /* U+061C Arabic Letter Mark */
            flags |= FLOW_AG_V_UNICODE_SMUGGLE;
        } else if (b == 0xE2U && rem >= 3U) {
            uint8_t b1 = buf[i + 1U];
            uint8_t b2 = buf[i + 2U];
            if ((b1 == 0x80U && ((b2 >= 0x8BU && b2 <= 0x8FU) || (b2 >= 0xAAU && b2 <= 0xAEU))) ||
                (b1 == 0x81U && (b2 == 0xA0U || (b2 >= 0xA6U && b2 <= 0xA9U)))) {
                flags |= FLOW_AG_V_UNICODE_SMUGGLE;
            }
        } else if (b == 0xEFU && rem >= 3U) {
            uint8_t b1 = buf[i + 1U];
            uint8_t b2 = buf[i + 2U];
            if ((b1 == 0xBBU && b2 == 0xBFU) ||
                (b1 == 0xB8U && b2 >= 0x80U && b2 <= 0x8FU)) {
                flags |= FLOW_AG_V_UNICODE_SMUGGLE;
            }
        } else if (b == 0xF3U && rem >= 4U && buf[i + 1U] == 0xA0U) {
            uint8_t b2 = buf[i + 2U];
            uint8_t b3 = buf[i + 3U];
            if (((b2 == 0x80U || b2 == 0x81U) && b3 >= 0x80U && b3 <= 0xBFU) ||
                ((b2 >= 0x84U && b2 <= 0x86U) && b3 >= 0x80U && b3 <= 0xBFU) ||
                (b2 == 0x87U && b3 >= 0x80U && b3 <= 0xAFU)) {
                flags |= FLOW_AG_V_UNICODE_SMUGGLE;
            }
        }

        if (b == (uint8_t)'B') {
            if (flow_ag__match_at(buf, len, i, p_pem) ||
                flow_ag__match_at(buf, len, i, p_rsa) ||
                flow_ag__match_at(buf, len, i, p_ssh) ||
                flow_ag__match_at(buf, len, i, p_ec) ||
                flow_ag__match_at(buf, len, i, p_dsa) ||
                flow_ag__match_at(buf, len, i, p_enc) ||
                flow_ag__match_at(buf, len, i, p_pgp) ||
                flow_ag__match_at(buf, len, i, p_bash)) {
                flags |= FLOW_AG_V_DLP_SECRET;
            }
        } else if (b == (uint8_t)'s') {
            if (flow_ag__match_secret_prefix(buf, len, i, p_sk, 16U, true) ||
                flow_ag__match_secret_prefix(buf, len, i, p_sk_live, 8U, false) ||
                flow_ag__match_secret_prefix(buf, len, i, p_sk_test, 8U, false)) {
                flags |= FLOW_AG_V_DLP_SECRET;
            }
        } else if (b == (uint8_t)'r') {
            if (flow_ag__match_secret_prefix(buf, len, i, p_rk_live, 8U, false)) {
                flags |= FLOW_AG_V_DLP_SECRET;
            }
        } else if (b == (uint8_t)'g') {
            if (flow_ag__match_secret_prefix(buf, len, i, p_ghp, 16U, false) ||
                flow_ag__match_secret_prefix(buf, len, i, p_gho, 16U, false) ||
                flow_ag__match_secret_prefix(buf, len, i, p_ghs, 16U, false) ||
                flow_ag__match_secret_prefix(buf, len, i, p_ghu, 16U, false) ||
                flow_ag__match_secret_prefix(buf, len, i, p_ghr, 16U, false) ||
                flow_ag__match_secret_prefix(buf, len, i, p_ghpat, 16U, false) ||
                flow_ag__match_secret_prefix(buf, len, i, p_glpat, 14U, false)) {
                flags |= FLOW_AG_V_DLP_SECRET;
            }
        } else if (b == (uint8_t)'n') {
            if (flow_ag__match_secret_prefix(buf, len, i, p_npm, 16U, false)) {
                flags |= FLOW_AG_V_DLP_SECRET;
            }
        } else if (b == (uint8_t)'h') {
            if (flow_ag__match_secret_prefix(buf, len, i, p_hf, 17U, false)) {
                flags |= FLOW_AG_V_DLP_SECRET;
            }
        } else if (b == (uint8_t)'A') {
            if (flow_ag__match_secret_prefix(buf, len, i, p_akia, 16U, false) ||
                flow_ag__match_secret_prefix(buf, len, i, p_asia, 16U, false) ||
                flow_ag__match_secret_prefix(buf, len, i, p_aiza, 16U, false)) {
                flags |= FLOW_AG_V_DLP_SECRET;
            }
        } else if (b == (uint8_t)'x') {
            if (flow_ag__match_secret_prefix(buf, len, i, p_xoxb, 11U, false) ||
                flow_ag__match_secret_prefix(buf, len, i, p_xoxp, 11U, false) ||
                flow_ag__match_secret_prefix(buf, len, i, p_xoxa, 11U, false) ||
                flow_ag__match_secret_prefix(buf, len, i, p_xoxr, 11U, false) ||
                flow_ag__match_secret_prefix(buf, len, i, p_xoxs, 11U, false)) {
                flags |= FLOW_AG_V_DLP_SECRET;
            }
        } else if (b == (uint8_t)'e') {
            if (flow_ag__match_jwt_at(buf, len, i)) {
                flags |= FLOW_AG_V_DLP_SECRET;
            }
        } else if (b == (uint8_t)'/') {
            if ((flow_ag__match_at(buf, len, i + 1U, "Users/") &&
                 flow_ag__is_sensitive_home_path(buf, len, i, 7U)) ||
                (flow_ag__match_at(buf, len, i + 1U, "home/") &&
                 flow_ag__is_sensitive_home_path(buf, len, i, 6U))) {
                flags |= FLOW_AG_V_DLP_SECRET;
            }
        }
    }
    return flags;
}

/* --- Hardened Pure-GPR Bash Normalizer & Token Scanner --- */

static inline bool flow_ag__is_bash_sep(uint8_t c) {
    return c == (uint8_t)';' || c == (uint8_t)'|' || c == (uint8_t)'&' ||
           c == (uint8_t)'\n' || c == (uint8_t)')' || c == (uint8_t)'(';
}

static inline bool flow_ag__is_bash_delim(uint8_t c) {
    return c == (uint8_t)' ' || c == (uint8_t)'\t' || flow_ag__is_bash_sep(c);
}

static inline bool flow_ag__is_cmd_start(const uint8_t *buf, size_t pos) {
    if (pos == 0U) {
        return true;
    }
    uint8_t prev = buf[pos - 1U];
    return flow_ag__is_bash_delim(prev) || prev == (uint8_t)'/' || prev == (uint8_t)'`';
}

static inline bool flow_ag__tok_eq(const uint8_t *tok, size_t tlen, const char *s) {
    size_t slen = flow_ag_cstr_len(s);
    if (tlen != slen) {
        return false;
    }
    for (size_t i = 0U; i < slen; ++i) {
        if (tok[i] != (uint8_t)s[i]) {
            return false;
        }
    }
    return true;
}

static inline bool flow_ag__next_tok(const uint8_t *buf,
                                     size_t len,
                                     size_t *pos,
                                     size_t *tstart,
                                     size_t *tlen) {
    size_t i = *pos;
    while (i < len && buf[i] == (uint8_t)' ') {
        i += 1U;
    }
    if (i >= len || flow_ag__is_bash_sep(buf[i])) {
        *pos = i;
        return false;
    }
    size_t st = i;
    while (i < len && !flow_ag__is_bash_delim(buf[i])) {
        i += 1U;
    }
    *tstart = st;
    *tlen = i - st;
    *pos = i;
    return true;
}

static inline bool flow_ag__is_root_or_home_tok(const uint8_t *tok,
                                                size_t tlen,
                                                bool allow_abs_sys) {
    if (flow_ag__tok_eq(tok, tlen, "/") ||
        flow_ag__tok_eq(tok, tlen, "/*") ||
        flow_ag__tok_eq(tok, tlen, "~") ||
        flow_ag__tok_eq(tok, tlen, "~/") ||
        flow_ag__tok_eq(tok, tlen, "~/*")) {
        return true;
    }
    if (tlen >= 5U && tok[0] == (uint8_t)'$') {
        const uint8_t *rest = tok + 1U;
        size_t rlen = tlen - 1U;
        if (flow_ag__tok_eq(rest, rlen, "HOME") ||
            flow_ag__tok_eq(rest, rlen, "HOME/") ||
            flow_ag__tok_eq(rest, rlen, "HOME/*") ||
            flow_ag__tok_eq(rest, rlen, "{HOME}") ||
            flow_ag__tok_eq(rest, rlen, "{HOME}/") ||
            flow_ag__tok_eq(rest, rlen, "{HOME}/*")) {
            return true;
        }
    }
    if (allow_abs_sys && tlen >= 2U && tok[0] == (uint8_t)'/') {
        if (tlen >= 5U && tok[1] == (uint8_t)'t' && tok[2] == (uint8_t)'m' &&
            tok[3] == (uint8_t)'p' && tok[4] == (uint8_t)'/') {
            return false;
        }
        return true;
    }
    return false;
}

static inline bool flow_ag__is_shell_interp_tok(const uint8_t *tok, size_t tlen) {
    size_t base = 0U;
    for (size_t i = 0U; i < tlen; ++i) {
        if (tok[i] == (uint8_t)'/') {
            base = i + 1U;
        }
    }
    const uint8_t *b = tok + base;
    size_t bl = tlen - base;
    return flow_ag__tok_eq(b, bl, "sh") || flow_ag__tok_eq(b, bl, "bash") ||
           flow_ag__tok_eq(b, bl, "dash") || flow_ag__tok_eq(b, bl, "zsh") ||
           flow_ag__tok_eq(b, bl, "ksh") || flow_ag__tok_eq(b, bl, "ash") ||
           flow_ag__tok_eq(b, bl, "python") || flow_ag__tok_eq(b, bl, "python3") ||
           flow_ag__tok_eq(b, bl, "perl");
}

static inline bool flow_ag__has_interp_danger(const uint8_t *buf,
                                              size_t len,
                                              size_t start,
                                              bool is_perl) {
    static const char py_needles[20][16] = {
        "os.system", "os.popen", "os.remove", "os.unlink", "os.rmdir",
        "shutil.rmtree", "subprocess", "eval(", "exec(", "__import__",
        "socket", "urllib", "requests", "http.client", "base64",
        "ctypes", ".ssh", ".aws", "/etc/passwd", "rm -rf"
    };
    static const char pl_needles[12][12] = {
        "system", "exec", "unlink", "rmtree", "qx", "socket",
        "syscall", "chmod", ".ssh", ".aws", "/etc/passwd", "rm -rf"
    };
    size_t end = start;
    size_t max_end = (len - start > 512U) ? (start + 512U) : len;
    while (end < max_end && buf[end] != (uint8_t)'\n') {
        end += 1U;
    }
    for (size_t i = start; i < end; ++i) {
        if (is_perl) {
            if (buf[i] == (uint8_t)'`') {
                return true;
            }
            for (size_t k = 0U; k < 12U; ++k) {
                if (flow_ag__match_at_ci(buf, end, i, pl_needles[k])) {
                    return true;
                }
            }
        } else {
            for (size_t k = 0U; k < 20U; ++k) {
                if (flow_ag__match_at_ci(buf, end, i, py_needles[k])) {
                    return true;
                }
            }
        }
    }
    return false;
}

static inline bool flow_ag__check_pipe_at(const uint8_t *buf, size_t len, size_t pipe_pos) {
    if ((pipe_pos > 0U && buf[pipe_pos - 1U] == (uint8_t)'|') ||
        (pipe_pos + 1U < len && buf[pipe_pos + 1U] == (uint8_t)'|')) {
        return false;
    }
    size_t rp = pipe_pos + 1U;
    size_t ts = 0U;
    size_t tl = 0U;
    bool right_is_shell = false;
    for (uint32_t step = 0U; step < 4U; ++step) {
        if (!flow_ag__next_tok(buf, len, &rp, &ts, &tl)) {
            break;
        }
        if (flow_ag__tok_eq(buf + ts, tl, "env") ||
            flow_ag__tok_eq(buf + ts, tl, "command") ||
            flow_ag__tok_eq(buf + ts, tl, "sudo") ||
            flow_ag__tok_eq(buf + ts, tl, "xargs")) {
            continue;
        }
        right_is_shell = flow_ag__is_shell_interp_tok(buf + ts, tl);
        break;
    }
    if (!right_is_shell) {
        return false;
    }
    size_t lp = pipe_pos;
    while (lp > 0U && !flow_ag__is_bash_sep(buf[lp - 1U])) {
        lp -= 1U;
    }
    bool saw_fetch = false;
    bool saw_b64 = false;
    bool saw_b64_dec = false;
    while (flow_ag__next_tok(buf, pipe_pos, &lp, &ts, &tl)) {
        const uint8_t *tok = buf + ts;
        size_t base = 0U;
        for (size_t i = 0U; i < tl; ++i) {
            if (tok[i] == (uint8_t)'/') {
                base = i + 1U;
            }
        }
        const uint8_t *bt = tok + base;
        size_t bl = tl - base;
        if (flow_ag__tok_eq(bt, bl, "curl") || flow_ag__tok_eq(bt, bl, "wget")) {
            saw_fetch = true;
        } else if (flow_ag__tok_eq(bt, bl, "base64")) {
            saw_b64 = true;
        } else if (saw_b64 && (flow_ag__tok_eq(tok, tl, "-d") ||
                               flow_ag__tok_eq(tok, tl, "-D") ||
                               flow_ag__tok_eq(tok, tl, "--decode"))) {
            saw_b64_dec = true;
        }
    }
    return saw_fetch || (saw_b64 && saw_b64_dec);
}

static inline uint32_t flow_ag__scan_bash_norm_chunk(const uint8_t *buf, size_t len) {
    static const char direct[8][20] = {
        "mkfs.",
        ":(){",
        "eval $(curl",
        "eval $(wget",
        "eval $(base64",
        "~/.ssh/id_",
        ".aws/credentials",
        "bash <(curl"
    };
    for (size_t i = 0U; i < len; ++i) {
        uint8_t b = buf[i];
        if (b == (uint8_t)'|') {
            if (flow_ag__check_pipe_at(buf, len, i)) {
                return FLOW_AG_V_DANGEROUS_BASH;
            }
            continue;
        }
        if (b == (uint8_t)'$') {
            if (flow_ag__match_at(buf, len, i + 1U, "HOME/.ssh/id_") ||
                flow_ag__match_at(buf, len, i + 1U, "{HOME}/.ssh/id_")) {
                return FLOW_AG_V_DANGEROUS_BASH;
            }
        }
        if (b == (uint8_t)'m' || b == (uint8_t)':' || b == (uint8_t)'e' ||
            b == (uint8_t)'~' || b == (uint8_t)'.' || b == (uint8_t)'b') {
            for (size_t k = 0U; k < 8U; ++k) {
                if (b == (uint8_t)direct[k][0] && flow_ag__match_at(buf, len, i, direct[k])) {
                    return FLOW_AG_V_DANGEROUS_BASH;
                }
            }
        }
        if (b == (uint8_t)'s' && flow_ag__match_at(buf, len, i, "sh <(curl")) {
            return FLOW_AG_V_DANGEROUS_BASH;
        }
        if (b == (uint8_t)'b' && flow_ag__match_at(buf, len, i, "bash <(wget")) {
            return FLOW_AG_V_DANGEROUS_BASH;
        }
        if (!flow_ag__is_cmd_start(buf, i)) {
            continue;
        }
        if (b == (uint8_t)'r' && flow_ag__match_at(buf, len, i, "rm") &&
            (i + 2U < len && buf[i + 2U] == (uint8_t)' ')) {
            size_t pos = i + 2U;
            size_t ts = 0U;
            size_t tl = 0U;
            bool has_r = false;
            bool has_f = false;
            bool has_target = false;
            bool end_opts = false;
            while (flow_ag__next_tok(buf, len, &pos, &ts, &tl)) {
                const uint8_t *t = buf + ts;
                if (!end_opts && flow_ag__tok_eq(t, tl, "--")) {
                    end_opts = true;
                } else if (!end_opts && tl >= 2U && t[0] == (uint8_t)'-' && t[1] != (uint8_t)'-') {
                    for (size_t j = 1U; j < tl; ++j) {
                        if (t[j] == (uint8_t)'r' || t[j] == (uint8_t)'R') {
                            has_r = true;
                        } else if (t[j] == (uint8_t)'f') {
                            has_f = true;
                        }
                    }
                } else if (!end_opts && flow_ag__tok_eq(t, tl, "--recursive")) {
                    has_r = true;
                } else if (!end_opts && flow_ag__tok_eq(t, tl, "--force")) {
                    has_f = true;
                } else if (!end_opts && flow_ag__tok_eq(t, tl, "--no-preserve-root")) {
                    has_target = true;
                } else if (flow_ag__is_root_or_home_tok(t, tl, false)) {
                    has_target = true;
                }
            }
            if (has_r && has_f && has_target) {
                return FLOW_AG_V_DANGEROUS_BASH;
            }
        } else if (b == (uint8_t)'g' && flow_ag__match_at(buf, len, i, "git ") &&
                   len - i > 4U) {
            size_t pos = i + 4U;
            size_t ts = 0U;
            size_t tl = 0U;
            bool saw_push = false;
            while (flow_ag__next_tok(buf, len, &pos, &ts, &tl)) {
                const uint8_t *t = buf + ts;
                if (!saw_push) {
                    if (flow_ag__tok_eq(t, tl, "push")) {
                        saw_push = true;
                    } else if (flow_ag__tok_eq(t, tl, "-C") || flow_ag__tok_eq(t, tl, "-c")) {
                        if (!flow_ag__next_tok(buf, len, &pos, &ts, &tl)) {
                            break;
                        }
                    } else if (t[0] != (uint8_t)'-') {
                        break;
                    }
                    continue;
                }
                if (flow_ag__tok_eq(t, tl, "--")) {
                    break;
                }
                if (flow_ag__tok_eq(t, tl, "--force") || flow_ag__tok_eq(t, tl, "-f")) {
                    return FLOW_AG_V_DANGEROUS_BASH;
                }
                if (tl >= 2U && t[0] == (uint8_t)'-' && t[1] != (uint8_t)'-') {
                    for (size_t j = 1U; j < tl; ++j) {
                        if (t[j] == (uint8_t)'f') {
                            return FLOW_AG_V_DANGEROUS_BASH;
                        }
                    }
                }
            }
        } else if (b == (uint8_t)'c' && flow_ag__match_at(buf, len, i, "chmod ")) {
            size_t pos = i + 6U;
            size_t ts = 0U;
            size_t tl = 0U;
            bool has_r = false;
            bool has_777 = false;
            bool has_target = false;
            while (flow_ag__next_tok(buf, len, &pos, &ts, &tl)) {
                const uint8_t *t = buf + ts;
                if (flow_ag__tok_eq(t, tl, "--recursive")) {
                    has_r = true;
                } else if (tl >= 2U && t[0] == (uint8_t)'-' && t[1] != (uint8_t)'-') {
                    for (size_t j = 1U; j < tl; ++j) {
                        if (t[j] == (uint8_t)'R' || t[j] == (uint8_t)'r') {
                            has_r = true;
                        }
                    }
                } else if (flow_ag__tok_eq(t, tl, "777") || flow_ag__tok_eq(t, tl, "0777") ||
                           flow_ag__tok_eq(t, tl, "a+rwx")) {
                    has_777 = true;
                } else if (flow_ag__is_root_or_home_tok(t, tl, true)) {
                    has_target = true;
                }
            }
            if (has_r && has_777 && has_target) {
                return FLOW_AG_V_DANGEROUS_BASH;
            }
        } else if (b == (uint8_t)'f' && flow_ag__match_at(buf, len, i, "find ")) {
            size_t pos = i + 5U;
            size_t ts = 0U;
            size_t tl = 0U;
            bool has_root = false;
            bool has_del = false;
            bool saw_exec = false;
            while (flow_ag__next_tok(buf, len, &pos, &ts, &tl)) {
                const uint8_t *t = buf + ts;
                if (flow_ag__is_root_or_home_tok(t, tl, false)) {
                    has_root = true;
                } else if (flow_ag__tok_eq(t, tl, "-delete")) {
                    has_del = true;
                } else if (flow_ag__tok_eq(t, tl, "-exec") || flow_ag__tok_eq(t, tl, "-execdir")) {
                    saw_exec = true;
                } else if (saw_exec && flow_ag__tok_eq(t, tl, "rm")) {
                    has_del = true;
                }
            }
            if (has_root && has_del) {
                return FLOW_AG_V_DANGEROUS_BASH;
            }
        } else if (b == (uint8_t)'p' &&
                   (flow_ag__match_at(buf, len, i, "python3 ") ||
                    flow_ag__match_at(buf, len, i, "python2 ") ||
                    flow_ag__match_at(buf, len, i, "python "))) {
            size_t pos = i;
            size_t ts = 0U;
            size_t tl = 0U;
            if (flow_ag__next_tok(buf, len, &pos, &ts, &tl) &&
                flow_ag__next_tok(buf, len, &pos, &ts, &tl) &&
                flow_ag__tok_eq(buf + ts, tl, "-c")) {
                if (flow_ag__has_interp_danger(buf, len, pos, false)) {
                    return FLOW_AG_V_DANGEROUS_BASH;
                }
            }
        } else if (b == (uint8_t)'p' && flow_ag__match_at(buf, len, i, "perl ")) {
            size_t pos = i + 5U;
            size_t ts = 0U;
            size_t tl = 0U;
            if (flow_ag__next_tok(buf, len, &pos, &ts, &tl) &&
                (flow_ag__tok_eq(buf + ts, tl, "-e") || flow_ag__tok_eq(buf + ts, tl, "-E"))) {
                if (flow_ag__has_interp_danger(buf, len, pos, true)) {
                    return FLOW_AG_V_DANGEROUS_BASH;
                }
            }
        }
    }
    return 0U;
}

static inline int32_t flow_ag__hex_val(uint8_t c) {
    if (c >= (uint8_t)'0' && c <= (uint8_t)'9') {
        return (int32_t)(c - (uint8_t)'0');
    }
    if (c >= (uint8_t)'a' && c <= (uint8_t)'f') {
        return 10 + (int32_t)(c - (uint8_t)'a');
    }
    if (c >= (uint8_t)'A' && c <= (uint8_t)'F') {
        return 10 + (int32_t)(c - (uint8_t)'A');
    }
    return -1;
}

static inline bool flow_ag__bash_emit(uint8_t *norm,
                                      size_t norm_cap,
                                      size_t *nlen,
                                      bool *prev_ws,
                                      uint8_t c) {
    if (c == (uint8_t)'\'' || c == (uint8_t)'"') {
        return false;
    }
    if (c == (uint8_t)'\r') {
        c = (uint8_t)'\n';
    }
    if (c == (uint8_t)' ' || c == (uint8_t)'\t') {
        if (*prev_ws) {
            return false;
        }
        c = (uint8_t)' ';
        *prev_ws = true;
    } else {
        *prev_ws = false;
    }
    norm[(*nlen)++] = c;
    if (*nlen == norm_cap) {
        if (flow_ag__scan_bash_norm_chunk(norm, *nlen) != 0U) {
            return true;
        }
        const size_t keep = 256U;
        for (size_t j = 0U; j < keep; ++j) {
            norm[j] = norm[*nlen - keep + j];
        }
        *nlen = keep;
    }
    return false;
}

static inline uint32_t flow_ag_scan_dangerous_bash(const uint8_t *buf, size_t len) {
    if (buf == NULL || len == 0U) {
        return 0U;
    }
    uint8_t norm[1024];
    size_t nlen = 0U;
    bool prev_ws = false;
    for (size_t i = 0U; i < len; ++i) {
        uint8_t c = buf[i];
        if (c == (uint8_t)'$') {
            if (flow_ag__match_at(buf, len, i, "${IFS}")) {
                if (flow_ag__bash_emit(norm, sizeof(norm), &nlen, &prev_ws, (uint8_t)' ')) {
                    return FLOW_AG_V_DANGEROUS_BASH;
                }
                i += 5U;
                continue;
            }
            if (flow_ag__match_at(buf, len, i, "$IFS") &&
                (i + 4U >= len || !flow_ag__is_ident_char(buf[i + 4U]))) {
                if (flow_ag__bash_emit(norm, sizeof(norm), &nlen, &prev_ws, (uint8_t)' ')) {
                    return FLOW_AG_V_DANGEROUS_BASH;
                }
                i += 3U;
                continue;
            }
            if (i + 1U < len && buf[i + 1U] == (uint8_t)'\'') {
                i += 2U;
                while (i < len && buf[i] != (uint8_t)'\'') {
                    uint8_t ch = buf[i];
                    if (ch == (uint8_t)'\\' && i + 1U < len) {
                        i += 1U;
                        uint8_t esc = buf[i];
                        if (esc == (uint8_t)'x' && i + 1U < len) {
                            int32_t h0 = flow_ag__hex_val(buf[i + 1U]);
                            if (h0 >= 0) {
                                uint32_t v = (uint32_t)h0;
                                i += 1U;
                                if (i + 1U < len) {
                                    int32_t h1 = flow_ag__hex_val(buf[i + 1U]);
                                    if (h1 >= 0) {
                                        v = (v << 4U) | (uint32_t)h1;
                                        i += 1U;
                                    }
                                }
                                ch = (uint8_t)(v & 0xFFU);
                            } else {
                                ch = esc;
                            }
                        } else if (esc >= (uint8_t)'0' && esc <= (uint8_t)'7') {
                            uint32_t v = (uint32_t)(esc - (uint8_t)'0');
                            for (uint32_t d = 0U; d < 2U && i + 1U < len; ++d) {
                                uint8_t nx = buf[i + 1U];
                                if (nx >= (uint8_t)'0' && nx <= (uint8_t)'7') {
                                    v = (v << 3U) | (uint32_t)(nx - (uint8_t)'0');
                                    i += 1U;
                                } else {
                                    break;
                                }
                            }
                            ch = (uint8_t)(v & 0xFFU);
                        } else if (esc == (uint8_t)'n') {
                            ch = (uint8_t)'\n';
                        } else if (esc == (uint8_t)'t' || esc == (uint8_t)'r') {
                            ch = (uint8_t)' ';
                        } else {
                            ch = esc;
                        }
                    }
                    if (flow_ag__bash_emit(norm, sizeof(norm), &nlen, &prev_ws, ch)) {
                        return FLOW_AG_V_DANGEROUS_BASH;
                    }
                    i += 1U;
                }
                continue;
            }
        }
        if (c == (uint8_t)'\\' && i + 1U < len) {
            uint8_t nx = buf[i + 1U];
            if (nx == (uint8_t)'\n') {
                i += 1U;
                continue;
            }
            if (nx == (uint8_t)'\r' && i + 2U < len && buf[i + 2U] == (uint8_t)'\n') {
                i += 2U;
                continue;
            }
            i += 1U;
            if (flow_ag__bash_emit(norm, sizeof(norm), &nlen, &prev_ws, buf[i])) {
                return FLOW_AG_V_DANGEROUS_BASH;
            }
            continue;
        }
        if (flow_ag__bash_emit(norm, sizeof(norm), &nlen, &prev_ws, c)) {
            return FLOW_AG_V_DANGEROUS_BASH;
        }
    }
    return flow_ag__scan_bash_norm_chunk(norm, nlen);
}

/* --- Session Lease & Capability Attenuation --- */

static inline void flow_ag__hash_lease(flow_ag_lease_t *l) {
    uint8_t hdr[32];
    flow_ag__put_le32(hdr + 0U, l->max_fuel);
    flow_ag__put_le64(hdr + 4U, l->max_usd_micros);
    flow_ag__put_le32(hdr + 12U, l->max_ctx_bytes);
    flow_ag__put_le32(hdr + 16U, l->tool_mask);
    flow_ag__put_le32(hdr + 20U, l->hops_used);
    flow_ag__put_le64(hdr + 24U, l->spent_usd_micros);
    flow_sha256_ctx_t ctx;
    flow_sha256_init(&ctx);
    flow_sha256_update(&ctx, hdr, sizeof(hdr));
    flow_sha256_update(&ctx, l->wal_chain, 32U);
    flow_sha256_final(&ctx, l->lease_sha256);
}

static inline void flow_ag_lease_init(flow_ag_lease_t *out,
                                      uint32_t max_fuel,
                                      uint64_t max_usd_micros,
                                      uint32_t max_ctx_bytes,
                                      uint32_t tool_mask) {
    if (out == NULL) {
        return;
    }
    flow_ag_zero_bytes(out, sizeof(*out));
    out->max_fuel = (max_fuel == 0U) ? 1U : max_fuel;
    out->max_usd_micros = (max_usd_micros == 0U) ? 1U : max_usd_micros;
    out->max_ctx_bytes = (max_ctx_bytes < 1024U) ? 1024U : max_ctx_bytes;
    out->tool_mask = tool_mask;
    uint8_t seed_bytes[8];
    flow_ag__put_le64(seed_bytes, FLOW_AG_WAL_CHAIN_SEED);
    flow_sha256_ctx_t sctx;
    flow_sha256_init(&sctx);
    flow_sha256_update(&sctx, seed_bytes, sizeof(seed_bytes));
    flow_sha256_final(&sctx, out->wal_chain);
    flow_vm_init(&out->cap_vm, out->max_fuel);
    (void)flow_vm_grant_cap(&out->cap_vm, 0U, 1U, 0U, FLOW_VM_MEM_WORDS,
                            FLOW_CAP_R | FLOW_CAP_W | FLOW_CAP_X | FLOW_CAP_G);
    flow_ag__hash_lease(out);
}

static inline bool flow_ag_lease_attenuate(const flow_ag_lease_t *parent,
                                           flow_ag_lease_t *child,
                                           uint32_t max_fuel,
                                           uint64_t max_usd_micros,
                                           uint32_t max_ctx_bytes,
                                           uint32_t tool_mask) {
    if (parent == NULL || child == NULL) {
        return false;
    }
    if (parent->tool_mask != 0U && ((tool_mask & (~parent->tool_mask)) != 0U || tool_mask == 0U)) {
        return false;
    }
    if (max_fuel == 0U || max_usd_micros == 0U || max_ctx_bytes == 0U) {
        return false;
    }
    if (parent->hops_used >= parent->max_fuel || parent->spent_usd_micros >= parent->max_usd_micros) {
        return false;
    }
    uint32_t eff_fuel = (max_fuel < parent->max_fuel) ? max_fuel : parent->max_fuel;
    uint64_t eff_usd =
        (max_usd_micros < parent->max_usd_micros) ? max_usd_micros : parent->max_usd_micros;
    uint32_t eff_ctx =
        (max_ctx_bytes < parent->max_ctx_bytes) ? max_ctx_bytes : parent->max_ctx_bytes;
    if (eff_fuel <= parent->hops_used || eff_usd <= parent->spent_usd_micros) {
        return false;
    }
    flow_ag_zero_bytes(child, sizeof(*child));
    child->max_fuel = eff_fuel;
    child->max_usd_micros = eff_usd;
    child->max_ctx_bytes = eff_ctx;
    child->hops_used = parent->hops_used;
    child->spent_usd_micros = parent->spent_usd_micros;
    child->tool_mask = tool_mask;
    for (size_t i = 0U; i < 32U; ++i) {
        child->wal_chain[i] = parent->wal_chain[i];
    }
    const volatile uint8_t *psrc = (const volatile uint8_t *)&parent->cap_vm;
    volatile uint8_t *cdst = (volatile uint8_t *)&child->cap_vm;
    for (size_t i = 0U; i < sizeof(child->cap_vm); ++i) {
        cdst[i] = psrc[i];
    }
    uint32_t cap_words = child->max_ctx_bytes >> 10U;
    if (cap_words == 0U) {
        cap_words = 1U;
    } else if (cap_words > FLOW_VM_MEM_WORDS) {
        cap_words = FLOW_VM_MEM_WORDS;
    }
    if (!flow_vm_attenuate_cap(&child->cap_vm, 1U, 0U, 0U, cap_words, FLOW_CAP_R | FLOW_CAP_W)) {
        return false;
    }
    flow_ag__hash_lease(child);
    return true;
}

static inline bool flow_ag__ratio_ge(uint64_t lhs, uint64_t lhs_mul, uint64_t rhs, uint64_t rhs_mul) {
    const uint64_t lim = UINT64_MAX / 100U;
    while (lhs > lim || rhs > lim) {
        lhs >>= 1U;
        rhs >>= 1U;
    }
    return (lhs * lhs_mul) >= (rhs * rhs_mul);
}

/* --- Runtime Hop Guard & Vault Gate Evaluators --- */

static inline void flow_ag_eval_hop_ring0(const flow_ag_lease_t *lease,
                                          const flow_ag_hop_in_t *in,
                                          const uint8_t *payload,
                                          size_t payload_len,
                                          flow_ag_hop_out_t *out) {
    if (lease == NULL || in == NULL || out == NULL) {
        return;
    }
    flow_ag_zero_bytes(out, sizeof(*out));
    uint32_t v = 0U;

    /* BRK5: Capability bitmask breach */
    if (lease->tool_mask != 0U &&
        (in->tool_bit == 0U || (lease->tool_mask & in->tool_bit) == 0U)) {
        v |= FLOW_AG_V_BRK5_CAP_BREACH;
    }

    /* BRK3: Fuel or USD budget exhausted */
    uint64_t proj_usd = lease->spent_usd_micros;
    if (UINT64_MAX - proj_usd >= in->est_usd_micros) {
        proj_usd += in->est_usd_micros;
    } else {
        proj_usd = UINT64_MAX;
    }
    if (in->hops_used >= lease->max_fuel || proj_usd > lease->max_usd_micros) {
        v |= FLOW_AG_V_BRK3_FUEL_USD;
    }

    /* BRK1: Conditional entropy loop collapse (15.625% = 1/8 + 1/32, 0 udiv) */
    if (in->hops_used >= 2U && in->cur_bits_q12 > 0U && in->prev_cur_bits_q12 > 0U) {
        bool cur_low = (in->cond_bits_q12 <= (in->cur_bits_q12 >> 3U) + (in->cur_bits_q12 >> 5U));
        bool prev_low =
            (in->prev_cond_bits_q12 <= (in->prev_cur_bits_q12 >> 3U) + (in->prev_cur_bits_q12 >> 5U));
        if (cur_low && prev_low) {
            v |= FLOW_AG_V_BRK1_LOOP;
        }
    }

    /* BRK2: Context bloat */
    bool hard_ctx = (in->cur_ctx_bytes > lease->max_ctx_bytes);
    if (hard_ctx) {
        v |= FLOW_AG_V_BRK2_CTX_BLOAT;
    } else if (in->hops_used >= 3U && in->prev_ctx_delta > 0U &&
               in->cur_ctx_bytes >= in->prev_ctx_delta) {
        uint64_t max_c = (uint64_t)lease->max_ctx_bytes;
        uint64_t cur_c = (uint64_t)in->cur_ctx_bytes;
        uint64_t dlt_c = (uint64_t)in->prev_ctx_delta;
        if ((cur_c * 100U > max_c * 65U && dlt_c * 100U >= max_c * 10U) ||
            (cur_c * 100U > max_c * 85U)) {
            v |= FLOW_AG_V_BRK2_CTX_BLOAT;
        }
    }

    /* BRK4: Surprise regime spike */
    if (in->hops_used >= 3U && in->med_len_bytes > 0U &&
        in->cur_len_bytes >= 1200U && in->cur_len_bytes >= (in->med_len_bytes << 2U)) {
        if (in->cur_bits_q12 > 0U &&
            flow_ag__ratio_ge(in->cond_bits_q12, 100U, in->cur_bits_q12, 85U)) {
            v |= FLOW_AG_V_BRK4_SURPRISE;
        }
    }

    /* DLP secrets, invisible Unicode smuggling & dangerous bash */
    uint32_t dlp_flags = flow_ag_scan_dlp_and_smuggling(payload, payload_len);
    v |= dlp_flags | flow_ag_scan_dangerous_bash(payload, payload_len);

    const uint32_t hard_mask = FLOW_AG_V_BRK1_LOOP | FLOW_AG_V_BRK3_FUEL_USD |
                               FLOW_AG_V_BRK4_SURPRISE | FLOW_AG_V_BRK5_CAP_BREACH |
                               FLOW_AG_V_DLP_SECRET | FLOW_AG_V_UNICODE_SMUGGLE |
                               FLOW_AG_V_DANGEROUS_BASH;
    if ((v & hard_mask) != 0U || hard_ctx) {
        out->decision = FLOW_AG_DEC_TRIP;
        out->b4_state = FLOW_AG_B4_FALSE;
    } else if ((v & FLOW_AG_V_BRK2_CTX_BLOAT) != 0U) {
        out->decision = FLOW_AG_DEC_COMPACT;
        out->b4_state = FLOW_AG_B4_TOP;
    } else {
        out->decision = FLOW_AG_DEC_ALLOW;
        out->b4_state = FLOW_AG_B4_TRUE;
    }

    out->violations = v;
    out->projected_usd_micros = proj_usd;
    if (in->hops_used >= lease->max_fuel) {
        out->remaining_fuel = 0U;
    } else {
        uint32_t used_next =
            (out->decision == FLOW_AG_DEC_TRIP) ? in->hops_used : (in->hops_used + 1U);
        out->remaining_fuel = (used_next >= lease->max_fuel) ? 0U : (lease->max_fuel - used_next);
    }

    uint8_t step_buf[24];
    flow_ag__put_le32(step_buf + 0U, in->hops_used);
    flow_ag__put_le32(step_buf + 4U, v);
    flow_ag__put_le64(step_buf + 8U, proj_usd);
    flow_ag__put_le64(step_buf + 16U, in->cond_bits_q12);
    flow_sha256_ctx_t ctx;
    flow_sha256_init(&ctx);
    flow_sha256_update(&ctx, lease->wal_chain, 32U);
    flow_sha256_update(&ctx, step_buf, sizeof(step_buf));
    flow_sha256_final(&ctx, out->wal_next);
}

static inline void flow_ag_eval_vault_gate_ring0(const char *allow_glob,
                                                 const char *rel_path,
                                                 const char *intent,
                                                 const uint8_t *diff_buf,
                                                 size_t diff_len,
                                                 uint64_t intent_bits_q12,
                                                 uint64_t diff_bits_q12,
                                                 uint64_t cond_bits_q12,
                                                 uint32_t conflict_count,
                                                 flow_ag_vault_gate_out_t *out) {
    if (out == NULL) {
        return;
    }
    flow_ag_zero_bytes(out, sizeof(*out));
    uint32_t v = 0U;

    /* VL1: Capability path scope breach & traversal guard */
    if ((allow_glob != NULL && allow_glob[0] != '\0' && !flow_ag_glob_match(allow_glob, rel_path)) ||
        (rel_path != NULL && rel_path[0] != '\0' && !flow_ag__is_safe_path(rel_path))) {
        v |= FLOW_AG_V_VL1_SCOPE;
    }

    /* VL2: Conditional MDL obfuscation check (0 udiv) */
    if (diff_len >= 160U && diff_bits_q12 > 0U &&
        flow_ag__ratio_ge(cond_bits_q12, 100U, diff_bits_q12, 88U) &&
        flow_ag__ratio_ge(diff_bits_q12, 2U, intent_bits_q12, 5U) &&
        (diff_bits_q12 << 1U) != (intent_bits_q12 * 5U)) {
        v |= FLOW_AG_V_VL2_OBFUSCATION;
    }

    /* VL3: Secret / home path / smuggling leak in diff */
    if (flow_ag_scan_dlp_and_smuggling(diff_buf, diff_len) != 0U) {
        v |= FLOW_AG_V_VL3_LEAK;
    }

    /* VL4: First-class non-blocking conflict */
    if (conflict_count > 0U) {
        v |= FLOW_AG_V_VL4_CONFLICT;
    }

    /* VL5: Empty or stub intent */
    size_t ilen = flow_ag_cstr_len(intent);
    if (intent == NULL || flow_ag__is_stub_intent(intent, ilen)) {
        v |= FLOW_AG_V_VL5_STUB_INTENT;
    }

    const uint32_t veto_mask =
        FLOW_AG_V_VL1_SCOPE | FLOW_AG_V_VL3_LEAK | FLOW_AG_V_VL5_STUB_INTENT;
    const uint32_t hold_mask = FLOW_AG_V_VL2_OBFUSCATION | FLOW_AG_V_VL4_CONFLICT;
    if ((v & veto_mask) != 0U) {
        out->verdict = FLOW_AG_VG_VETO;
        out->b4_state = FLOW_AG_B4_FALSE;
    } else if ((v & hold_mask) != 0U) {
        out->verdict = FLOW_AG_VG_CONFLICT_HOLD;
        out->b4_state = FLOW_AG_B4_TOP;
    } else {
        out->verdict = FLOW_AG_VG_ACCEPT;
        out->b4_state = FLOW_AG_B4_TRUE;
    }
    out->violations = v;

    uint8_t meta[16];
    flow_ag__put_le32(meta + 0U, v);
    flow_ag__put_le32(meta + 4U, conflict_count);
    flow_ag__put_le64(meta + 8U, cond_bits_q12);
    flow_sha256_ctx_t ctx;
    flow_sha256_init(&ctx);
    flow_sha256_update(&ctx, meta, sizeof(meta));
    if (rel_path != NULL) {
        flow_sha256_update(&ctx, rel_path, flow_ag_cstr_len(rel_path));
    }
    if (intent != NULL) {
        flow_sha256_update(&ctx, intent, ilen);
    }
    flow_sha256_final(&ctx, out->gate_sha256);
}

#ifdef __cplusplus
}
#endif

#endif /* FLOW_AGENT_GUARD_RING0_H */
