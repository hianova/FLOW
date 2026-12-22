/* SPDX-License-Identifier: MIT */
#include "flow_agent_guard_ring0.h"
#include "flow_inflate.h"
#include "flow_norm_ring0.h"
#include "flow_obs_guard_ring0.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int check(bool cond, const char *msg) {
    if (!cond) {
        fprintf(stderr, "FLOW_SDK_ABSORBED_FAIL: %s\n", msg);
        return 1;
    }
    return 0;
}

static uint32_t ref_adler32(const uint8_t *buf, size_t len) {
    uint32_t s1 = 1U;
    uint32_t s2 = 0U;
    for (size_t i = 0U; i < len; i++) {
        s1 = (s1 + (uint32_t)buf[i]) % 65521U;
        s2 = (s2 + s1) % 65521U;
    }
    return (s2 << 16U) | s1;
}

static int test_flow_norm(void) {
    const uint8_t plain[] = "plain line 1\nplain line 2\n";
    const uint8_t html[] = "<!DOCTYPE html><html><script>bad()</script><p>Hi &amp; bye</p></html>";
    const uint8_t md[] = "# Heading\nBody line\n";
    const uint8_t csv[] = "col_a,col_b,col_c\n1,2,3\n";
    const uint8_t xml[] = "<?xml version=\"1.0\"?><w:p>Hello</w:p>";
    const uint8_t pdf[] = "%PDF-1.7\n1 0 obj\n";
    const uint8_t zip_hdr[] = {'P', 'K', 0x03U, 0x04U, 0x14U, 0x00U};

    if (check(flow_sniff_format_ring0(NULL, 0U) == FLOW_FMT_UNKNOWN, "sniff NULL/empty") ||
        check(flow_sniff_format_ring0(plain, sizeof(plain) - 1U) == FLOW_FMT_PLAIN_TEXT,
              "sniff plain") ||
        check(flow_sniff_format_ring0(html, sizeof(html) - 1U) == FLOW_FMT_HTML, "sniff html") ||
        check(flow_sniff_format_ring0(md, sizeof(md) - 1U) == FLOW_FMT_MARKDOWN, "sniff md") ||
        check(flow_sniff_format_ring0(csv, sizeof(csv) - 1U) == FLOW_FMT_CSV, "sniff csv") ||
        check(flow_sniff_format_ring0(xml, sizeof(xml) - 1U) == FLOW_FMT_XML, "sniff xml") ||
        check(flow_sniff_format_ring0(pdf, sizeof(pdf) - 1U) == FLOW_FMT_PDF_RAW, "sniff pdf") ||
        check(flow_sniff_format_ring0(zip_hdr, sizeof(zip_hdr)) == FLOW_FMT_ZIP_DOCX,
              "sniff zip")) {
        return 1;
    }

    /* UTF-8 BOM + BiDi RLO (0xE2 0x80 0xAE) + HTML hidden script/comment + CRLF */
    const uint8_t dirty_html[] =
        "\xEF\xBB\xBF"
        "<html><!-- hidden -->"
        "<script>alert(1)</script>"
        "<p>safe\xE2\x80\xAEtext &lt;1&gt;</p>\r\n"
        "</html>";
    uint8_t out1[128];
    uint8_t out2[128];
    flow_norm_stats_t st1;
    flow_norm_stats_t st2;
    memset(&st1, 0, sizeof(st1));
    memset(&st2, 0, sizeof(st2));

    if (check(flow_scrub_text_ring0(dirty_html, sizeof(dirty_html) - 1U, FLOW_FMT_UNKNOWN, out1,
                                      sizeof(out1), &st1),
              "scrub dirty_html run 1") ||
        check(flow_scrub_text_ring0(dirty_html, sizeof(dirty_html) - 1U, FLOW_FMT_UNKNOWN, out2,
                                      sizeof(out2), &st2),
              "scrub dirty_html run 2")) {
        return 1;
    }
    uint32_t want_flags = FLOW_INGEST_BIDI_TROJAN | FLOW_INGEST_HTML_HIDDEN |
                          FLOW_INGEST_ENCODING_BOM;
    if (check(st1.format == FLOW_FMT_HTML, "scrub detected HTML") ||
        check((st1.flags & want_flags) == want_flags, "scrub set bidi/html/bom flags") ||
        check((st1.flags & FLOW_INGEST_TRUNCATED) == 0U, "scrub not truncated") ||
        check(st1.stripped_bidi_count == 1U, "stripped 1 bidi control") ||
        check(st1.stripped_html_tags >= 3U, "stripped html tags/comment/script") ||
        check(strstr((const char *)out1, "safetext <1>") != NULL, "decoded entity & stripped bidi") ||
        check(strstr((const char *)out1, "alert") == NULL, "script body stripped") ||
        check(st1.norm_wal_hash != 0ULL && st1.norm_wal_hash == st2.norm_wal_hash,
              "deterministic norm_wal_hash")) {
        return 1;
    }

    /* Truncation flag (0x10) when output cap is smaller than input */
    uint8_t small_out[6];
    flow_norm_stats_t st_trunc;
    memset(&st_trunc, 0, sizeof(st_trunc));
    if (check(flow_scrub_text_ring0(plain, sizeof(plain) - 1U, FLOW_FMT_PLAIN_TEXT, small_out,
                                      sizeof(small_out), &st_trunc),
              "scrub truncated buffer") ||
        check((st_trunc.flags & FLOW_INGEST_TRUNCATED) != 0U, "truncation flag 0x10 set") ||
        check(st_trunc.bytes_out == 5U && small_out[5] == 0U, "NUL-terminated at cap-1") ||
        check(st_trunc.norm_wal_hash != st1.norm_wal_hash, "distinct norm_wal_hash")) {
        return 1;
    }

    printf("  [PASS] T1 flow_norm_ring0\n");
    return 0;
}

static int test_flow_inflate(void) {
    /* 1. Adler-32: known vector + large buffer exercising shift-fold 65521 reduction */
    const uint8_t wiki[] = "Wikipedia";
    if (check(flow_adler32(wiki, sizeof(wiki) - 1U) == UINT32_C(0x11E60398),
              "adler32 Wikipedia") ||
        check(flow_crc32((const uint8_t *)"123456789", 9U) == UINT32_C(0xCBF43926),
              "crc32 123456789")) {
        return 1;
    }

    const size_t big_n = 16384U;
    uint8_t *big = (uint8_t *)malloc(big_n);
    if (check(big != NULL, "malloc big buffer")) {
        return 1;
    }
    for (size_t i = 0U; i < big_n; i++) {
        big[i] = (uint8_t)(((i * 37U) + 19U) & 0xFFU);
    }
    uint32_t got_adler = flow_adler32(big, big_n);
    uint32_t want_adler = ref_adler32(big, big_n);
    free(big);
    if (check(got_adler == want_adler, "adler32 16KB shift-fold matches mod 65521 reference")) {
        return 1;
    }

    /* 2. flow_inflate_raw: uncompressed (BTYPE=0), fixed Huffman (BTYPE=1), dynamic (BTYPE=2) */
    const uint8_t raw_stored[] = {0x01U, 0x05U, 0x00U, 0xFAU, 0xFFU, 'h', 'e', 'l', 'l', 'o'};
    const uint8_t raw_fixed[] = {0xCBU, 0x48U, 0xCDU, 0xC9U, 0xC9U, 0x07U, 0x00U};
    const uint8_t raw_dyn[] = {0x05U, 0xC0U, 0x01U, 0x09U, 0x00U, 0x00U, 0x00U, 0x80U,
                               0xA0U, 0x6DU, 0xF6U, 0x7FU, 0x54U, 0x4AU, 0x03U};
    uint8_t out[64];
    size_t out_len = 0U;

    if (check(flow_inflate_raw(raw_stored, sizeof(raw_stored), out, sizeof(out), &out_len) &&
                  out_len == 5U && memcmp(out, "hello", 5U) == 0U,
              "inflate_raw BTYPE=0 stored") ||
        check(flow_inflate_raw(raw_fixed, sizeof(raw_fixed), out, sizeof(out), &out_len) &&
                  out_len == 5U && memcmp(out, "hello", 5U) == 0U,
              "inflate_raw BTYPE=1 fixed Huffman") ||
        check(flow_inflate_raw(raw_dyn, sizeof(raw_dyn), out, sizeof(out), &out_len) &&
                  out_len == 4U && memcmp(out, "ABAB", 4U) == 0U,
              "inflate_raw BTYPE=2 dynamic Huffman")) {
        return 1;
    }

    /* 3. flow_inflate_zlib: valid + FCHECK (% 31) failure + bad Adler-32 rejection */
    uint8_t z_hello[] = {0x78U, 0x9CU, 0xCBU, 0x48U, 0xCDU, 0xC9U, 0xC9U,
                         0x07U, 0x00U, 0x06U, 0x2CU, 0x02U, 0x15U};
    if (check(flow_inflate_zlib(z_hello, sizeof(z_hello), out, sizeof(out), &out_len) &&
                  out_len == 5U && memcmp(out, "hello", 5U) == 0U,
              "inflate_zlib hello")) {
        return 1;
    }
    uint8_t z_bad_fcheck[sizeof(z_hello)];
    memcpy(z_bad_fcheck, z_hello, sizeof(z_hello));
    z_bad_fcheck[1] ^= 0x01U;
    uint8_t z_bad_adler[sizeof(z_hello)];
    memcpy(z_bad_adler, z_hello, sizeof(z_hello));
    z_bad_adler[sizeof(z_bad_adler) - 1U] ^= 0x01U;
    if (check(!flow_inflate_zlib(z_bad_fcheck, sizeof(z_bad_fcheck), out, sizeof(out), &out_len),
              "reject bad zlib FCHECK (% 31)") ||
        check(!flow_inflate_zlib(z_bad_adler, sizeof(z_bad_adler), out, sizeof(out), &out_len),
              "reject bad zlib Adler-32")) {
        return 1;
    }

    /* 4. flow_zip_extract_member: stored + deflated + missing/traversal rejection */
    const uint8_t zip_pkg[238] = {
        0x50U, 0x4BU, 0x03U, 0x04U, 0x14U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U,
        0x00U, 0x00U, 0x86U, 0xA6U, 0x10U, 0x36U, 0x05U, 0x00U, 0x00U, 0x00U, 0x05U, 0x00U,
        0x00U, 0x00U, 0x0AU, 0x00U, 0x00U, 0x00U, 0x73U, 0x74U, 0x6FU, 0x72U, 0x65U, 0x64U,
        0x2EU, 0x74U, 0x78U, 0x74U, 0x68U, 0x65U, 0x6CU, 0x6CU, 0x6FU, 0x50U, 0x4BU, 0x03U,
        0x04U, 0x14U, 0x00U, 0x00U, 0x00U, 0x08U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x12U,
        0xE7U, 0x42U, 0x00U, 0x0FU, 0x00U, 0x00U, 0x00U, 0x04U, 0x00U, 0x00U, 0x00U, 0x0CU,
        0x00U, 0x00U, 0x00U, 0x64U, 0x65U, 0x66U, 0x6CU, 0x61U, 0x74U, 0x65U, 0x64U, 0x2EU,
        0x74U, 0x78U, 0x74U, 0x05U, 0xC0U, 0x01U, 0x09U, 0x00U, 0x00U, 0x00U, 0x80U, 0xA0U,
        0x6DU, 0xF6U, 0x7FU, 0x54U, 0x4AU, 0x03U, 0x50U, 0x4BU, 0x01U, 0x02U, 0x14U, 0x00U,
        0x14U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x86U, 0xA6U,
        0x10U, 0x36U, 0x05U, 0x00U, 0x00U, 0x00U, 0x05U, 0x00U, 0x00U, 0x00U, 0x0AU, 0x00U,
        0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U,
        0x00U, 0x00U, 0x00U, 0x00U, 0x73U, 0x74U, 0x6FU, 0x72U, 0x65U, 0x64U, 0x2EU, 0x74U,
        0x78U, 0x74U, 0x50U, 0x4BU, 0x01U, 0x02U, 0x14U, 0x00U, 0x14U, 0x00U, 0x00U, 0x00U,
        0x08U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x12U, 0xE7U, 0x42U, 0x00U, 0x0FU, 0x00U,
        0x00U, 0x00U, 0x04U, 0x00U, 0x00U, 0x00U, 0x0CU, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U,
        0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x2DU, 0x00U, 0x00U, 0x00U,
        0x64U, 0x65U, 0x66U, 0x6CU, 0x61U, 0x74U, 0x65U, 0x64U, 0x2EU, 0x74U, 0x78U, 0x74U,
        0x50U, 0x4BU, 0x05U, 0x06U, 0x00U, 0x00U, 0x00U, 0x00U, 0x02U, 0x00U, 0x02U, 0x00U,
        0x72U, 0x00U, 0x00U, 0x00U, 0x66U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U};
    if (check(flow_zip_extract_member(zip_pkg, sizeof(zip_pkg), "stored.txt", out, sizeof(out),
                                      &out_len) &&
                  out_len == 5U && memcmp(out, "hello", 5U) == 0U,
              "zip extract stored.txt") ||
        check(flow_zip_extract_member(zip_pkg, sizeof(zip_pkg), "deflated.txt", out, sizeof(out),
                                      &out_len) &&
                  out_len == 4U && memcmp(out, "ABAB", 4U) == 0U,
              "zip extract deflated.txt") ||
        check(!flow_zip_extract_member(zip_pkg, sizeof(zip_pkg), "missing.txt", out, sizeof(out),
                                       &out_len),
              "zip reject missing member") ||
        check(!flow_zip_extract_member(zip_pkg, sizeof(zip_pkg), "../etc/passwd", out, sizeof(out),
                                       &out_len),
              "zip reject traversal member")) {
        return 1;
    }

    printf("  [PASS] T2 flow_inflate\n");
    return 0;
}

static int test_flow_agent_guard(void) {
    /* 1. DLP secret, Unicode smuggling, dangerous bash */
    const uint8_t clean_pay[] = "ls -la src";
    const uint8_t dlp_pay[] = "export TOK=ghp_0123456789abcdef0123456789abcdef";
    const uint8_t uni_pay[] = "safe\xE2\x80\xAEtext";
    const uint8_t bash_pay[] = "git push --force origin main";

    if (check(flow_ag_scan_dlp_and_smuggling(clean_pay, sizeof(clean_pay) - 1U) == 0U,
              "clean dlp/unicode") ||
        check((flow_ag_scan_dlp_and_smuggling(dlp_pay, sizeof(dlp_pay) - 1U) &
               FLOW_AG_V_DLP_SECRET) != 0U,
              "detect DLP secret") ||
        check((flow_ag_scan_dlp_and_smuggling(uni_pay, sizeof(uni_pay) - 1U) &
               FLOW_AG_V_UNICODE_SMUGGLE) != 0U,
              "detect Unicode smuggling") ||
        check(flow_ag_scan_dangerous_bash(clean_pay, sizeof(clean_pay) - 1U) == 0U, "clean bash") ||
        check((flow_ag_scan_dangerous_bash(bash_pay, sizeof(bash_pay) - 1U) &
               FLOW_AG_V_DANGEROUS_BASH) != 0U,
              "detect dangerous bash")) {
        return 1;
    }

    /* 2. Lease init & monotonic attenuation */
    flow_ag_lease_t parent;
    flow_ag_lease_t child;
    flow_ag_lease_t bad_child;
    flow_ag_lease_init(&parent, 10U, UINT64_C(10000), 8192U, 0x0FU);
    if (check(flow_ag_lease_attenuate(&parent, &child, 20U, UINT64_C(5000), 4096U, 0x03U),
              "lease attenuate valid") ||
        check(child.max_fuel == 10U && child.max_usd_micros == UINT64_C(5000) &&
                  child.max_ctx_bytes == 4096U && child.tool_mask == 0x03U,
              "lease attenuation monotonicity") ||
        check(!flow_ag_lease_attenuate(&parent, &bad_child, 5U, UINT64_C(5000), 4096U, 0x10U),
              "reject tool_mask escalation")) {
        return 1;
    }

    /* 3. eval_hop_ring0: ALLOW / COMPACT / TRIP */
    flow_ag_hop_in_t in;
    flow_ag_hop_out_t hout;
    memset(&in, 0, sizeof(in));
    in.hops_used = 1U;
    in.est_usd_micros = UINT64_C(100);
    in.cur_ctx_bytes = 1024U;
    in.tool_bit = 0x01U;
    in.cur_bits_q12 = UINT64_C(4096);
    in.cond_bits_q12 = UINT64_C(2048);

    flow_ag_eval_hop_ring0(&child, &in, clean_pay, sizeof(clean_pay) - 1U, &hout);
    if (check(hout.decision == FLOW_AG_DEC_ALLOW && hout.b4_state == FLOW_AG_B4_TRUE &&
                  hout.violations == 0U && hout.remaining_fuel == 8U,
              "hop ALLOW")) {
        return 1;
    }

    /* Context bloat -> COMPACT (B4_TOP) */
    flow_ag_hop_in_t in_cmp = in;
    in_cmp.hops_used = 3U;
    in_cmp.cur_ctx_bytes = 3000U;
    in_cmp.prev_ctx_delta = 500U;
    flow_ag_eval_hop_ring0(&child, &in_cmp, clean_pay, sizeof(clean_pay) - 1U, &hout);
    if (check(hout.decision == FLOW_AG_DEC_COMPACT && hout.b4_state == FLOW_AG_B4_TOP &&
                  (hout.violations & FLOW_AG_V_BRK2_CTX_BLOAT) != 0U,
              "hop COMPACT")) {
        return 1;
    }

    /* DLP secret / capability breach -> TRIP (B4_FALSE) */
    flow_ag_eval_hop_ring0(&child, &in, dlp_pay, sizeof(dlp_pay) - 1U, &hout);
    if (check(hout.decision == FLOW_AG_DEC_TRIP && hout.b4_state == FLOW_AG_B4_FALSE &&
                  (hout.violations & FLOW_AG_V_DLP_SECRET) != 0U,
              "hop TRIP on DLP")) {
        return 1;
    }

    /* 4. eval_vault_gate_ring0: ACCEPT / CONFLICT_HOLD / VETO */
    const uint8_t ok_diff[] = "int add(int a, int b) { return a + b; }\n";
    flow_ag_vault_gate_out_t vout;
    flow_ag_eval_vault_gate_ring0("src/*.c", "src/math.c", "add integer helper", ok_diff,
                                  sizeof(ok_diff) - 1U, UINT64_C(200), UINT64_C(200),
                                  UINT64_C(100), 0U, &vout);
    if (check(vout.verdict == FLOW_AG_VG_ACCEPT && vout.b4_state == FLOW_AG_B4_TRUE &&
                  vout.violations == 0U,
              "vault gate ACCEPT")) {
        return 1;
    }

    flow_ag_eval_vault_gate_ring0("src/*.c", "src/math.c", "add integer helper", ok_diff,
                                  sizeof(ok_diff) - 1U, UINT64_C(200), UINT64_C(200),
                                  UINT64_C(100), 1U, &vout);
    if (check(vout.verdict == FLOW_AG_VG_CONFLICT_HOLD && vout.b4_state == FLOW_AG_B4_TOP &&
                  (vout.violations & FLOW_AG_V_VL4_CONFLICT) != 0U,
              "vault gate CONFLICT_HOLD")) {
        return 1;
    }

    flow_ag_eval_vault_gate_ring0("src/*.c", "../etc/passwd", "wip", ok_diff, sizeof(ok_diff) - 1U,
                                  UINT64_C(200), UINT64_C(200), UINT64_C(100), 0U, &vout);
    if (check(vout.verdict == FLOW_AG_VG_VETO && vout.b4_state == FLOW_AG_B4_FALSE &&
                  (vout.violations & (FLOW_AG_V_VL1_SCOPE | FLOW_AG_V_VL5_STUB_INTENT)) ==
                      (FLOW_AG_V_VL1_SCOPE | FLOW_AG_V_VL5_STUB_INTENT),
              "vault gate VETO on scope+stub")) {
        return 1;
    }

    printf("  [PASS] T3 flow_agent_guard_ring0\n");
    return 0;
}

static int test_flow_obs_guard(void) {
    flow_guard_spec_t pool[FLOW_POLICY_NUM_GUARDS];
    flow_policy_build_pool(pool);
    /* Guard 0 = !(atom 0); guard 12 = !(atom 0 && atom 3) (since 10 + 0*9 - ...; index 10+2=12) */
    uint32_t sel[2] = {4U, 12U};
    if (check(pool[4].atom_a == 4U && pool[4].atom_b == 4U, "pool single-atom slot") ||
        check(pool[12].atom_a == 0U && pool[12].atom_b == 3U, "pool pairwise slot (0,3)")) {
        return 1;
    }

    flow_tool_event_t ev_ok;
    memset(&ev_ok, 0, sizeof(ev_ok));
    ev_ok.is_shell = 1U;
    ev_ok.has_net_pipe = 0U;
    ev_ok.has_secret_pat = 0U;

    flow_tool_event_t ev_bad = ev_ok;
    ev_bad.has_net_pipe = 1U;

    if (check(flow_policy_eval_chain(&ev_ok, pool, sel, 2U), "policy eval clean event") ||
        check(!flow_policy_eval_chain(&ev_bad, pool, sel, 2U), "policy eval blocks shell+netpipe")) {
        return 1;
    }

    const flow_obs_guard_t guards[2] = {
        {1U, 1U, 0U, 0U}, /* !(bit 1) */
        {2U, 5U, 0U, 0U}  /* !(bit 2 && bit 5) */
    };
    const flow_obs_guard_t guards_alt[2] = {
        {1U, 1U, 0U, 0U},
        {2U, 6U, 0U, 0U}
    };
    uint64_t h1 = flow_obs_chain_hash_ring0(guards, 2U);
    uint64_t h2 = flow_obs_chain_hash_ring0(guards_alt, 2U);

    if (check(flow_obs_eval_chain_ring0(UINT64_C(1) << 2U, guards, 2U), "obs chain pass") ||
        check(!flow_obs_eval_chain_ring0(UINT64_C(1) << 1U, guards, 2U),
              "obs chain reject single atom") ||
        check(!flow_obs_eval_chain_ring0((UINT64_C(1) << 2U) | (UINT64_C(1) << 5U), guards, 2U),
              "obs chain reject pair") ||
        check(h1 == flow_obs_chain_hash_ring0(guards, 2U) && h1 != h2,
              "obs chain hash deterministic & distinct")) {
        return 1;
    }

    printf("  [PASS] T4 flow_obs_guard_ring0\n");
    return 0;
}

int main(void) {
    printf("Running FLOW absorbed SDK tests...\n");
    if (test_flow_norm() != 0 || test_flow_inflate() != 0 || test_flow_agent_guard() != 0 ||
        test_flow_obs_guard() != 0) {
        return 1;
    }
    printf("FLOW_SDK_ABSORBED_PASS (4/4)\n");
    return 0;
}
