#include "core_inline.h"

/* ============================================================================
 * Pillar 3: FLWA 40B/16B Envelope, Pure-GPR Crypto Hash & Quotient DAG
 * ============================================================================
 * Freestanding Ring-0 C17: zero libc, zero heap, zero FPU/SIMD, zero udiv/sdiv,
 * zero indirect branches, zero jump tables.
 * ============================================================================ */

typedef struct {
    uint16_t src;
    uint16_t dst;
    uint8_t kind;
    uint8_t active;
} core_work_edge_t;

typedef struct {
    uint64_t chash;
    uint32_t kind;
} core_child_sig_t;

static void env_zero_bytes(void *dst, size_t n) {
    volatile uint8_t *p = (volatile uint8_t *)dst;
    for (size_t i = 0U; i < n; ++i) {
        p[i] = UINT8_C(0);
    }
}

static uint64_t env_rotl64(uint64_t x, uint32_t n) {
    return (x << n) | (x >> (UINT32_C(64) - n));
}

#define env_wr16_le     core_inline_wr16_le
#define env_rd16_le     core_inline_rd16_le
#define env_wr32_le     core_inline_wr32_le
#define env_rd32_le     core_inline_rd32_le
#define env_wr64_le     core_inline_wr64_le
#define env_rd64_le     core_inline_rd64_le
#define env_fnv_mix     core_inline_fnv_mix
#define env_popcount_u32 core_inline_popcount_u32

/* ----------------------------------------------------------------------------
 * FLWA 40B Header / 16B Record Wire Codec
 * ---------------------------------------------------------------------------- */

uint32_t core_crc32_ieee(const uint8_t *buf, size_t len) {
    return core_inline_crc32_ieee(buf, len);
}

bool core_flwa_encode(uint64_t schema_hash, uint64_t as_of_utc, uint16_t flags,
                      const core_flwa_rec16_t *recs, uint32_t rec_count,
                      uint8_t *out_buf, size_t out_cap, size_t *out_len) {
    if (out_buf == NULL) {
        return false;
    }
    if (rec_count > UINT32_C(0) && recs == NULL) {
        return false;
    }

    uint64_t payload64 = (uint64_t)rec_count * (uint64_t)CORE_FLWA_REC_BYTES;
    if (payload64 > (uint64_t)UINT32_MAX) {
        return false;
    }
    uint64_t total64 = (uint64_t)CORE_FLWA_HDR_BYTES + payload64;
    if (total64 > (uint64_t)out_cap) {
        return false;
    }

    uint8_t *payload = out_buf + (size_t)CORE_FLWA_HDR_BYTES;
    for (uint32_t i = UINT32_C(0); i < rec_count; ++i) {
        size_t off = (size_t)i * (size_t)CORE_FLWA_REC_BYTES;
        env_wr32_le(payload + off + 0U, recs[i].word0);
        env_wr32_le(payload + off + 4U, recs[i].word1);
        env_wr32_le(payload + off + 8U, recs[i].word2);
        env_wr32_le(payload + off + 12U, recs[i].word3);
    }

    uint32_t payload_bytes = (uint32_t)payload64;
    uint32_t crc = core_crc32_ieee(payload, (size_t)payload_bytes);

    env_wr32_le(out_buf + 0U, CORE_FLWA_MAGIC);
    env_wr16_le(out_buf + 4U, CORE_FLWA_VERSION);
    env_wr16_le(out_buf + 6U, flags);
    env_wr64_le(out_buf + 8U, schema_hash);
    env_wr64_le(out_buf + 16U, as_of_utc);
    env_wr32_le(out_buf + 24U, CORE_FLWA_REC_BYTES);
    env_wr32_le(out_buf + 28U, rec_count);
    env_wr32_le(out_buf + 32U, payload_bytes);
    env_wr32_le(out_buf + 36U, crc);

    if (out_len != NULL) {
        *out_len = (size_t)total64;
    }
    return true;
}

bool core_flwa_decode_hdr(const uint8_t *buf, size_t len, uint64_t expected_schema_hash,
                          core_flwa_hdr_t *out_hdr, const uint8_t **out_payload) {
    if (buf == NULL || len < (size_t)CORE_FLWA_HDR_BYTES) {
        return false;
    }

    core_flwa_hdr_t hdr;
    hdr.magic = env_rd32_le(buf + 0U);
    hdr.version = env_rd16_le(buf + 4U);
    hdr.flags = env_rd16_le(buf + 6U);
    hdr.schema_hash = env_rd64_le(buf + 8U);
    hdr.as_of_utc = env_rd64_le(buf + 16U);
    hdr.record_size = env_rd32_le(buf + 24U);
    hdr.record_count = env_rd32_le(buf + 28U);
    hdr.payload_bytes = env_rd32_le(buf + 32U);
    hdr.crc32 = env_rd32_le(buf + 36U);

    if (hdr.magic != CORE_FLWA_MAGIC || hdr.version != CORE_FLWA_VERSION) {
        return false;
    }
    if (expected_schema_hash != UINT64_C(0) && hdr.schema_hash != expected_schema_hash) {
        return false;
    }
    if (hdr.record_size == UINT32_C(0)) {
        return false;
    }
    uint64_t expected_bytes = (uint64_t)hdr.record_count * (uint64_t)hdr.record_size;
    if (expected_bytes != (uint64_t)hdr.payload_bytes) {
        return false;
    }
    if ((len - (size_t)CORE_FLWA_HDR_BYTES) != (size_t)hdr.payload_bytes) {
        return false;
    }

    const uint8_t *payload = buf + (size_t)CORE_FLWA_HDR_BYTES;
    if (core_crc32_ieee(payload, (size_t)hdr.payload_bytes) != hdr.crc32) {
        return false;
    }

    if (out_hdr != NULL) {
        *out_hdr = hdr;
    }
    if (out_payload != NULL) {
        *out_payload = payload;
    }
    return true;
}

bool core_flwa_decode_rec16(const uint8_t *payload, uint32_t rec_count, uint32_t idx,
                            core_flwa_rec16_t *out_rec) {
    if (payload == NULL || out_rec == NULL || idx >= rec_count) {
        return false;
    }
    size_t off = (size_t)idx * (size_t)CORE_FLWA_REC_BYTES;
    out_rec->word0 = env_rd32_le(payload + off + 0U);
    out_rec->word1 = env_rd32_le(payload + off + 4U);
    out_rec->word2 = env_rd32_le(payload + off + 8U);
    out_rec->word3 = env_rd32_le(payload + off + 12U);
    return true;
}

/* ----------------------------------------------------------------------------
 * Pure-GPR SHA-256 (FIPS 180-4)
 * ---------------------------------------------------------------------------- */

bool core_sha256(const uint8_t *data, size_t len, core_sha256_digest_t *out_digest) {
    return core_inline_sha256(data, len, out_digest);
}

/* ----------------------------------------------------------------------------
 * Pure-GPR SipHash-2-4
 * ---------------------------------------------------------------------------- */

static void sipround(uint64_t *v0, uint64_t *v1, uint64_t *v2, uint64_t *v3) {
    *v0 += *v1;
    *v1 = env_rotl64(*v1, UINT32_C(13));
    *v1 ^= *v0;
    *v0 = env_rotl64(*v0, UINT32_C(32));
    *v2 += *v3;
    *v3 = env_rotl64(*v3, UINT32_C(16));
    *v3 ^= *v2;
    *v0 += *v3;
    *v3 = env_rotl64(*v3, UINT32_C(21));
    *v3 ^= *v0;
    *v2 += *v1;
    *v1 = env_rotl64(*v1, UINT32_C(17));
    *v1 ^= *v2;
    *v2 = env_rotl64(*v2, UINT32_C(32));
}

bool core_siphash24(const uint8_t *key, const uint8_t *data, size_t len, uint64_t *out_hash) {
    if (key == NULL || data == NULL || out_hash == NULL) {
        return false;
    }

    uint64_t k0 = env_rd64_le(key + 0U);
    uint64_t k1 = env_rd64_le(key + 8U);

    uint64_t v0 = k0 ^ UINT64_C(0x736F6D6570736575);
    uint64_t v1 = k1 ^ UINT64_C(0x646F72616E646F6D);
    uint64_t v2 = k0 ^ UINT64_C(0x6C7967656E657261);
    uint64_t v3 = k1 ^ UINT64_C(0x7465646279746573);

    size_t full_blocks = len & (~(size_t)7U);
    for (size_t off = 0U; off < full_blocks; off += 8U) {
        uint64_t m = env_rd64_le(data + off);
        v3 ^= m;
        sipround(&v0, &v1, &v2, &v3);
        sipround(&v0, &v1, &v2, &v3);
        v0 ^= m;
    }

    uint64_t b = ((uint64_t)len & UINT64_C(0xFF)) << UINT32_C(56);
    size_t rem = len - full_blocks;
    for (size_t i = 0U; i < rem; ++i) {
        b |= ((uint64_t)data[full_blocks + i]) << ((uint32_t)i * UINT32_C(8));
    }

    v3 ^= b;
    sipround(&v0, &v1, &v2, &v3);
    sipround(&v0, &v1, &v2, &v3);
    v0 ^= b;

    v2 ^= UINT64_C(0xFF);
    sipround(&v0, &v1, &v2, &v3);
    sipround(&v0, &v1, &v2, &v3);
    sipround(&v0, &v1, &v2, &v3);
    sipround(&v0, &v1, &v2, &v3);

    *out_hash = v0 ^ v1 ^ v2 ^ v3;
    return true;
}

/* ----------------------------------------------------------------------------
 * Bounded Quotient DAG Compression (Passthrough Collapse + Lifecycle Mask)
 * ---------------------------------------------------------------------------- */

void core_dag_init(core_dag_t *dag) {
    if (dag == NULL) {
        return;
    }
    env_zero_bytes(dag, sizeof(*dag));
}

bool core_dag_add_node(core_dag_t *dag, uint8_t kind, uint8_t lifecycle_bits,
                       uint8_t is_user_facing, uint8_t is_passthrough_candidate,
                       uint32_t info_bits_q12, uint32_t sig_hash, uint32_t *out_id) {
    if (dag == NULL || dag->node_count >= CORE_DAG_MAX_NODES ||
        kind > (uint8_t)CORE_NODE_DELIVERY) {
        return false;
    }
    uint32_t id = dag->node_count;
    dag->nodes[id].id = id;
    dag->nodes[id].kind = kind;
    dag->nodes[id].lifecycle_bits = (uint8_t)(lifecycle_bits & (uint8_t)CORE_LC_ALL_MASK);
    dag->nodes[id].is_user_facing = (is_user_facing != UINT8_C(0)) ? UINT8_C(1) : UINT8_C(0);
    dag->nodes[id].is_passthrough_candidate =
        (is_passthrough_candidate != UINT8_C(0)) ? UINT8_C(1) : UINT8_C(0);
    dag->nodes[id].info_bits_q12 = info_bits_q12;
    dag->nodes[id].sig_hash = sig_hash;
    dag->node_count++;
    if (out_id != NULL) {
        *out_id = id;
    }
    return true;
}

bool core_dag_add_edge(core_dag_t *dag, uint32_t src, uint32_t dst, uint32_t kind,
                       uint32_t weight_q12) {
    if (dag == NULL || dag->edge_count >= CORE_DAG_MAX_EDGES ||
        src >= dag->node_count || dst >= dag->node_count || src == dst ||
        kind > (uint32_t)CORE_EDGE_COMPENSATE) {
        return false;
    }
    uint32_t idx = dag->edge_count;
    dag->edges[idx].src = src;
    dag->edges[idx].dst = dst;
    dag->edges[idx].kind = kind;
    dag->edges[idx].weight_q12 = weight_q12;
    dag->edge_count++;
    return true;
}

static bool dag_topo_sort(uint32_t n_nodes, const uint8_t *active_node, uint32_t n_edges,
                          const core_work_edge_t *edges, uint16_t *topo_out,
                          uint32_t *out_active_cnt) {
    uint16_t indeg[CORE_DAG_MAX_NODES];
    uint8_t visited[CORE_DAG_MAX_NODES];
    uint32_t active_total = UINT32_C(0);

    for (uint32_t i = UINT32_C(0); i < n_nodes; ++i) {
        indeg[i] = UINT16_C(0);
        visited[i] = UINT8_C(0);
        if (active_node[i] != UINT8_C(0)) {
            active_total++;
        }
    }

    for (uint32_t e = UINT32_C(0); e < n_edges; ++e) {
        if (edges[e].active == UINT8_C(0)) {
            continue;
        }
        uint32_t s = (uint32_t)edges[e].src;
        uint32_t d = (uint32_t)edges[e].dst;
        if (s >= n_nodes || d >= n_nodes || s == d) {
            return false;
        }
        if (active_node[s] == UINT8_C(0) || active_node[d] == UINT8_C(0)) {
            return false;
        }
        indeg[d]++;
    }

    uint32_t count = UINT32_C(0);
    while (count < active_total) {
        bool progressed = false;
        for (uint32_t i = UINT32_C(0); i < n_nodes; ++i) {
            if (active_node[i] != UINT8_C(0) && visited[i] == UINT8_C(0) &&
                indeg[i] == UINT16_C(0)) {
                visited[i] = UINT8_C(1);
                topo_out[count++] = (uint16_t)i;
                for (uint32_t e = UINT32_C(0); e < n_edges; ++e) {
                    if (edges[e].active != UINT8_C(0) && (uint32_t)edges[e].src == i) {
                        uint32_t d = (uint32_t)edges[e].dst;
                        if (indeg[d] > UINT16_C(0)) {
                            indeg[d]--;
                        }
                    }
                }
                progressed = true;
                break;
            }
        }
        if (!progressed) {
            return false;
        }
    }
    *out_active_cnt = count;
    return true;
}

static bool dag_has_edge(uint32_t n_edges, const core_work_edge_t *edges, uint16_t src,
                         uint16_t dst, uint8_t kind) {
    for (uint32_t e = UINT32_C(0); e < n_edges; ++e) {
        if (edges[e].active != UINT8_C(0) && edges[e].src == src && edges[e].dst == dst &&
            edges[e].kind == kind) {
            return true;
        }
    }
    return false;
}

static uint32_t dag_collapse_passthrough(const core_dag_t *dag, uint8_t *active_node,
                                         uint8_t *node_lc, core_work_edge_t *edges) {
    uint32_t collapsed = UINT32_C(0);
    bool changed = true;

    while (changed) {
        changed = false;
        for (uint32_t v = UINT32_C(0); v < dag->node_count; ++v) {
            if (active_node[v] == UINT8_C(0)) {
                continue;
            }
            const core_dag_node_t *nd = &dag->nodes[v];
            bool cand = (nd->is_passthrough_candidate != UINT8_C(0)) ||
                        (nd->kind == (uint8_t)CORE_NODE_COMPUTE &&
                         (node_lc[v] & (uint8_t)CORE_LC_ALL_MASK) == UINT8_C(0) &&
                         nd->info_bits_q12 <= (UINT32_C(64) << UINT32_C(12)));
            if (!cand || nd->is_user_facing != UINT8_C(0)) {
                continue;
            }

            uint32_t in_cnt = UINT32_C(0);
            uint32_t out_cnt = UINT32_C(0);
            uint32_t in_idx = UINT32_C(0);
            uint32_t out_idx = UINT32_C(0);
            for (uint32_t e = UINT32_C(0); e < dag->edge_count; ++e) {
                if (edges[e].active == UINT8_C(0)) {
                    continue;
                }
                if ((uint32_t)edges[e].dst == v) {
                    in_cnt++;
                    in_idx = e;
                }
                if ((uint32_t)edges[e].src == v) {
                    out_cnt++;
                    out_idx = e;
                }
            }
            if (in_cnt != UINT32_C(1) || out_cnt != UINT32_C(1)) {
                continue;
            }
            if (edges[in_idx].kind != (uint8_t)CORE_EDGE_HAPPY ||
                edges[out_idx].kind != (uint8_t)CORE_EDGE_HAPPY) {
                continue;
            }
            uint16_t u = edges[in_idx].src;
            uint16_t w = edges[out_idx].dst;
            if (u == w) {
                continue;
            }

            /* Preserve 6-bit lifecycle mask by folding v's bits into surviving successor w */
            node_lc[w] = (uint8_t)(((uint32_t)node_lc[w] | (uint32_t)node_lc[v]) &
                                   (uint32_t)CORE_LC_ALL_MASK);
            active_node[v] = UINT8_C(0);
            edges[out_idx].active = UINT8_C(0);
            if (dag_has_edge(dag->edge_count, edges, u, w, (uint8_t)CORE_EDGE_HAPPY)) {
                edges[in_idx].active = UINT8_C(0);
            } else {
                edges[in_idx].dst = w;
            }
            collapsed++;
            changed = true;
            break;
        }
    }
    return collapsed;
}

static uint64_t dag_compute_merkle(const core_dag_t *qdag, uint32_t lc_mask) {
    uint8_t active[CORE_DAG_MAX_NODES];
    core_work_edge_t edges[CORE_DAG_MAX_EDGES];
    uint16_t topo[CORE_DAG_MAX_NODES];
    uint64_t canon[CORE_DAG_MAX_NODES];

    env_zero_bytes(canon, sizeof(canon));
    for (uint32_t i = UINT32_C(0); i < qdag->node_count; ++i) {
        active[i] = UINT8_C(1);
    }
    for (uint32_t e = UINT32_C(0); e < qdag->edge_count; ++e) {
        edges[e].src = (uint16_t)qdag->edges[e].src;
        edges[e].dst = (uint16_t)qdag->edges[e].dst;
        edges[e].kind = (uint8_t)qdag->edges[e].kind;
        edges[e].active = UINT8_C(1);
    }

    uint32_t n_active = UINT32_C(0);
    if (!dag_topo_sort(qdag->node_count, active, qdag->edge_count, edges, topo, &n_active)) {
        return UINT64_C(0);
    }

    for (uint32_t ti = n_active; ti > UINT32_C(0); --ti) {
        uint32_t v = (uint32_t)topo[ti - UINT32_C(1)];
        core_child_sig_t csigs[CORE_DAG_MAX_NODES];
        uint32_t c_cnt = UINT32_C(0);

        for (uint32_t e = UINT32_C(0); e < qdag->edge_count; ++e) {
            if (qdag->edges[e].src == v && c_cnt < CORE_DAG_MAX_NODES) {
                csigs[c_cnt].chash = canon[qdag->edges[e].dst];
                csigs[c_cnt].kind = qdag->edges[e].kind;
                c_cnt++;
            }
        }

        for (uint32_t i = UINT32_C(1); i < c_cnt; ++i) {
            core_child_sig_t key = csigs[i];
            uint32_t j = i;
            while (j > UINT32_C(0) &&
                   (csigs[j - UINT32_C(1)].chash > key.chash ||
                    (csigs[j - UINT32_C(1)].chash == key.chash &&
                     csigs[j - UINT32_C(1)].kind > key.kind))) {
                csigs[j] = csigs[j - UINT32_C(1)];
                j--;
            }
            csigs[j] = key;
        }

        uint64_t h = UINT64_C(0xCBF29CE484222325);
        const core_dag_node_t *nd = &qdag->nodes[v];
        h = env_fnv_mix(h, ((uint64_t)nd->kind << UINT32_C(40)) |
                               ((uint64_t)nd->lifecycle_bits << UINT32_C(32)) |
                               (uint64_t)nd->sig_hash);
        h = env_fnv_mix(h, (uint64_t)c_cnt);
        for (uint32_t i = UINT32_C(0); i < c_cnt; ++i) {
            h = env_fnv_mix(h, csigs[i].chash ^ ((uint64_t)csigs[i].kind << UINT32_C(56)));
        }
        canon[v] = h;
    }

    uint64_t acc = UINT64_C(0xCBF29CE484222325);
    for (uint32_t ti = UINT32_C(0); ti < n_active; ++ti) {
        acc = env_fnv_mix(acc, canon[topo[ti]]);
    }
    acc = env_fnv_mix(acc, ((uint64_t)qdag->node_count << UINT32_C(32)) |
                               ((uint64_t)qdag->edge_count << UINT32_C(16)) |
                               (uint64_t)lc_mask);
    return acc;
}

bool core_dag_quotient(const core_dag_t *in_dag, core_dag_t *out_quotient,
                       core_dag_quotient_report_t *out_report) {
    if (out_report != NULL) {
        env_zero_bytes(out_report, sizeof(*out_report));
    }
    if (in_dag == NULL || out_quotient == NULL || out_report == NULL) {
        return false;
    }
    if (in_dag->node_count == UINT32_C(0) || in_dag->node_count > CORE_DAG_MAX_NODES ||
        in_dag->edge_count > CORE_DAG_MAX_EDGES) {
        return false;
    }

    uint8_t active_node[CORE_DAG_MAX_NODES];
    uint8_t node_lc[CORE_DAG_MAX_NODES];
    core_work_edge_t edges[CORE_DAG_MAX_EDGES];
    uint16_t topo[CORE_DAG_MAX_NODES];

    for (uint32_t i = UINT32_C(0); i < in_dag->node_count; ++i) {
        if (in_dag->nodes[i].kind > (uint8_t)CORE_NODE_DELIVERY) {
            return false;
        }
        active_node[i] = UINT8_C(1);
        node_lc[i] = (uint8_t)(in_dag->nodes[i].lifecycle_bits & (uint8_t)CORE_LC_ALL_MASK);
    }
    for (uint32_t e = UINT32_C(0); e < in_dag->edge_count; ++e) {
        if (in_dag->edges[e].src >= in_dag->node_count ||
            in_dag->edges[e].dst >= in_dag->node_count ||
            in_dag->edges[e].src == in_dag->edges[e].dst ||
            in_dag->edges[e].kind > (uint32_t)CORE_EDGE_COMPENSATE) {
            return false;
        }
        edges[e].src = (uint16_t)in_dag->edges[e].src;
        edges[e].dst = (uint16_t)in_dag->edges[e].dst;
        edges[e].kind = (uint8_t)in_dag->edges[e].kind;
        edges[e].active = UINT8_C(1);
    }

    uint32_t n_raw_active = UINT32_C(0);
    if (!dag_topo_sort(in_dag->node_count, active_node, in_dag->edge_count, edges, topo,
                       &n_raw_active)) {
        return false;
    }

    uint32_t raw_nodes = in_dag->node_count;
    uint32_t raw_edges = in_dag->edge_count;
    uint32_t collapsed = dag_collapse_passthrough(in_dag, active_node, node_lc, edges);

    /* Compact surviving nodes into out_quotient (preserve original relative ID order) */
    uint32_t remap[CORE_DAG_MAX_NODES];
    core_dag_t qtmp;
    core_dag_init(&qtmp);

    for (uint32_t i = UINT32_C(0); i < raw_nodes; ++i) {
        remap[i] = UINT32_MAX;
        if (active_node[i] != UINT8_C(0)) {
            uint32_t new_id = UINT32_C(0);
            const core_dag_node_t *nd = &in_dag->nodes[i];
            if (!core_dag_add_node(&qtmp, nd->kind, node_lc[i], nd->is_user_facing,
                                   nd->is_passthrough_candidate, nd->info_bits_q12,
                                   nd->sig_hash, &new_id)) {
                return false;
            }
            remap[i] = new_id;
        }
    }

    for (uint32_t e = UINT32_C(0); e < raw_edges; ++e) {
        if (edges[e].active == UINT8_C(0)) {
            continue;
        }
        uint32_t ns = remap[edges[e].src];
        uint32_t nd = remap[edges[e].dst];
        if (ns >= qtmp.node_count || nd >= qtmp.node_count || ns == nd) {
            return false;
        }
        if (!core_dag_add_edge(&qtmp, ns, nd, (uint32_t)edges[e].kind,
                               in_dag->edges[e].weight_q12)) {
            return false;
        }
    }

    uint32_t lc_mask = UINT32_C(0);
    for (uint32_t i = UINT32_C(0); i < qtmp.node_count; ++i) {
        lc_mask |= ((uint32_t)qtmp.nodes[i].lifecycle_bits & (uint32_t)CORE_LC_ALL_MASK);
    }
    uint32_t lc_cnt = env_popcount_u32(lc_mask);
    uint64_t mhash = dag_compute_merkle(&qtmp, lc_mask);

    /* Copy qtmp field-by-field to avoid implicit libc memcpy emission */
    core_dag_init(out_quotient);
    out_quotient->node_count = qtmp.node_count;
    out_quotient->edge_count = qtmp.edge_count;
    for (uint32_t i = UINT32_C(0); i < qtmp.node_count; ++i) {
        out_quotient->nodes[i] = qtmp.nodes[i];
    }
    for (uint32_t e = UINT32_C(0); e < qtmp.edge_count; ++e) {
        out_quotient->edges[e] = qtmp.edges[e];
    }

    out_report->valid = UINT32_C(1);
    out_report->raw_nodes = raw_nodes;
    out_report->raw_edges = raw_edges;
    out_report->quotient_nodes = qtmp.node_count;
    out_report->quotient_edges = qtmp.edge_count;
    out_report->passthrough_collapsed = collapsed;
    out_report->lifecycle_mask = lc_mask;
    out_report->lifecycle_count = lc_cnt;
    out_report->merkle_hash = mhash;
    return true;
}

size_t core_dag_encode_flwa(const core_dag_t *dag, uint64_t as_of_utc,
                            uint8_t *out_buf, size_t cap) {
    if (dag == NULL || out_buf == NULL ||
        dag->node_count > CORE_DAG_MAX_NODES || dag->edge_count > CORE_DAG_MAX_EDGES) {
        return 0U;
    }

    core_flwa_rec16_t recs[UINT32_C(1) + CORE_DAG_MAX_NODES + CORE_DAG_MAX_EDGES];
    uint32_t idx = UINT32_C(0);

    recs[idx].word0 = CORE_DAG_WIRE_TAG;
    recs[idx].word1 = dag->node_count;
    recs[idx].word2 = dag->edge_count;
    recs[idx].word3 = UINT32_C(0);
    idx++;

    for (uint32_t i = UINT32_C(0); i < dag->node_count; ++i) {
        const core_dag_node_t *nd = &dag->nodes[i];
        if (nd->kind > (uint8_t)CORE_NODE_DELIVERY) {
            return 0U;
        }
        recs[idx].word0 = nd->id;
        recs[idx].word1 = ((uint32_t)nd->kind) |
                          (((uint32_t)nd->lifecycle_bits & UINT32_C(0x3F)) << UINT32_C(8)) |
                          (((uint32_t)nd->is_user_facing) << UINT32_C(16)) |
                          (((uint32_t)nd->is_passthrough_candidate) << UINT32_C(24));
        recs[idx].word2 = nd->info_bits_q12;
        recs[idx].word3 = nd->sig_hash;
        idx++;
    }

    for (uint32_t e = UINT32_C(0); e < dag->edge_count; ++e) {
        const core_dag_edge_t *ed = &dag->edges[e];
        if (ed->src >= dag->node_count || ed->dst >= dag->node_count ||
            ed->src == ed->dst || ed->kind > (uint32_t)CORE_EDGE_COMPENSATE) {
            return 0U;
        }
        recs[idx].word0 = ed->src;
        recs[idx].word1 = ed->dst;
        recs[idx].word2 = ed->kind;
        recs[idx].word3 = ed->weight_q12;
        idx++;
    }

    size_t out_len = 0U;
    if (!core_flwa_encode(CORE_DAG_WIRE_SCHEMA_HASH, as_of_utc, UINT16_C(0),
                          recs, idx, out_buf, cap, &out_len)) {
        return 0U;
    }
    return out_len;
}

bool core_dag_decode_flwa(const uint8_t *buf, size_t len,
                          core_dag_t *out_dag, uint64_t *out_as_of_utc) {
    if (buf == NULL || out_dag == NULL) {
        return false;
    }

    core_flwa_hdr_t hdr;
    const uint8_t *payload = NULL;
    if (!core_flwa_decode_hdr(buf, len, CORE_DAG_WIRE_SCHEMA_HASH, &hdr, &payload)) {
        return false;
    }
    if (payload == NULL || hdr.record_size != CORE_FLWA_REC_BYTES ||
        hdr.record_count < UINT32_C(1)) {
        return false;
    }

    core_flwa_rec16_t rec0;
    if (!core_flwa_decode_rec16(payload, hdr.record_count, UINT32_C(0), &rec0)) {
        return false;
    }
    uint32_t tag = rec0.word0;
    uint32_t n_cnt = rec0.word1;
    uint32_t e_cnt = rec0.word2;
    if (tag != CORE_DAG_WIRE_TAG || n_cnt > CORE_DAG_MAX_NODES ||
        e_cnt > CORE_DAG_MAX_EDGES ||
        (UINT32_C(1) + n_cnt + e_cnt) != hdr.record_count) {
        return false;
    }

    core_dag_init(out_dag);
    uint32_t rec_idx = UINT32_C(1);

    for (uint32_t i = UINT32_C(0); i < n_cnt; ++i) {
        core_flwa_rec16_t r;
        if (!core_flwa_decode_rec16(payload, hdr.record_count, rec_idx++, &r)) {
            return false;
        }
        uint32_t nid = r.word0;
        uint8_t kind = (uint8_t)(r.word1 & UINT32_C(0xFF));
        uint8_t lc = (uint8_t)((r.word1 >> UINT32_C(8)) & UINT32_C(0xFF));
        uint8_t uf = (uint8_t)((r.word1 >> UINT32_C(16)) & UINT32_C(0xFF));
        uint8_t pt = (uint8_t)((r.word1 >> UINT32_C(24)) & UINT32_C(0xFF));
        uint32_t got_id = UINT32_C(0);
        if (nid != i ||
            !core_dag_add_node(out_dag, kind, lc, uf, pt, r.word2, r.word3, &got_id)) {
            return false;
        }
    }

    for (uint32_t e = UINT32_C(0); e < e_cnt; ++e) {
        core_flwa_rec16_t r;
        if (!core_flwa_decode_rec16(payload, hdr.record_count, rec_idx++, &r)) {
            return false;
        }
        if (!core_dag_add_edge(out_dag, r.word0, r.word1, r.word2, r.word3)) {
            return false;
        }
    }

    if (out_as_of_utc != NULL) {
        *out_as_of_utc = hdr.as_of_utc;
    }
    return true;
}
