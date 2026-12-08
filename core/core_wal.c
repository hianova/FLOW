#include "core_inline.h"

/* ============================================================================
 * Pillar 4: Bounded 64-Account Double-Entry WAL State Machine
 * ============================================================================
 * Preview Quote -> Guard -> Append WAL -> Compensating Rollback ->
 * Conservation & WAL Recovery.
 * Pure-GPR integer arithmetic via core_divmod_u64 (zero udiv/sdiv).
 * ============================================================================ */

#define CORE_WAL_GENESIS_HASH UINT64_C(0x434F524557414C31) /* "COREWAL1" */
#define CORE_WAL_BPS_DENOM    UINT64_C(10000)

static void wal_zero_bytes(void *dst, size_t n) {
    volatile uint8_t *p = (volatile uint8_t *)dst;
    for (size_t i = 0U; i < n; ++i) {
        p[i] = UINT8_C(0);
    }
}

static void wal_wr32_le(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v & UINT32_C(0xFF));
    p[1] = (uint8_t)((v >> 8U) & UINT32_C(0xFF));
    p[2] = (uint8_t)((v >> 16U) & UINT32_C(0xFF));
    p[3] = (uint8_t)((v >> 24U) & UINT32_C(0xFF));
}

static void wal_wr64_le(uint8_t *p, uint64_t v) {
    for (uint32_t i = UINT32_C(0); i < UINT32_C(8); ++i) {
        p[i] = (uint8_t)((v >> (i * UINT32_C(8))) & UINT64_C(0xFF));
    }
}

static uint64_t wal_rd64_le(const uint8_t *p) {
    uint64_t v = UINT64_C(0);
    for (uint32_t i = UINT32_C(0); i < UINT32_C(8); ++i) {
        v |= ((uint64_t)p[i]) << (i * UINT32_C(8));
    }
    return v;
}

/* Hash immutable WAL entry fields (excludes mutable rolled_back flag and entry_hash) */
static uint64_t wal_hash_entry(const core_wal_entry_t *e) {
    uint8_t buf[60];
    wal_wr64_le(buf + 0U, e->seq);
    wal_wr64_le(buf + 8U, e->tx_id);
    wal_wr32_le(buf + 16U, e->op);
    wal_wr32_le(buf + 20U, e->target_seq);
    wal_wr32_le(buf + 24U, e->from_acct);
    wal_wr32_le(buf + 28U, e->to_acct);
    wal_wr32_le(buf + 32U, e->fee_acct);
    wal_wr64_le(buf + 36U, e->net_amount);
    wal_wr64_le(buf + 44U, e->fee_amount);
    wal_wr64_le(buf + 52U, e->prev_hash);

    core_sha256_digest_t dig;
    wal_zero_bytes(&dig, sizeof(dig));
    if (!core_inline_sha256(buf, sizeof(buf), &dig)) {
        return UINT64_C(0);
    }
    return wal_rd64_le(dig.bytes);
}

static core_wal_status_t wal_quote_fail(core_tx_quote_t *out_quote, core_wal_status_t st) {
    out_quote->valid = UINT32_C(0);
    out_quote->status = st;
    out_quote->gross_amount = UINT64_C(0);
    out_quote->fee_amount = UINT64_C(0);
    out_quote->net_amount = UINT64_C(0);
    return st;
}

static core_wal_status_t wal_apply_forward(uint64_t *bals, uint32_t from_acct, uint32_t to_acct,
                                           uint32_t fee_acct, uint64_t net_amount,
                                           uint64_t fee_amount) {
    if (net_amount > UINT64_MAX - fee_amount) {
        return CORE_WAL_ERR_OVERFLOW;
    }
    uint64_t gross = net_amount + fee_amount;
    if (gross == UINT64_C(0) || bals[from_acct] < gross) {
        return CORE_WAL_ERR_INSUFFICIENT_FUNDS;
    }
    if (to_acct == fee_acct) {
        if (bals[to_acct] > UINT64_MAX - gross) {
            return CORE_WAL_ERR_OVERFLOW;
        }
    } else {
        if (bals[to_acct] > UINT64_MAX - net_amount) {
            return CORE_WAL_ERR_OVERFLOW;
        }
        if (fee_acct != from_acct && bals[fee_acct] > UINT64_MAX - fee_amount) {
            return CORE_WAL_ERR_OVERFLOW;
        }
    }

    bals[from_acct] -= gross;
    bals[to_acct] += net_amount;
    bals[fee_acct] += fee_amount;
    return CORE_WAL_OK;
}

static core_wal_status_t wal_apply_reverse(uint64_t *bals, uint32_t from_acct, uint32_t to_acct,
                                           uint32_t fee_acct, uint64_t net_amount,
                                           uint64_t fee_amount) {
    if (net_amount > UINT64_MAX - fee_amount) {
        return CORE_WAL_ERR_CORRUPT_WAL;
    }
    uint64_t gross = net_amount + fee_amount;
    if (gross == UINT64_C(0)) {
        return CORE_WAL_ERR_CORRUPT_WAL;
    }

    if (fee_acct == from_acct) {
        if (bals[to_acct] < net_amount) {
            return CORE_WAL_ERR_INSUFFICIENT_FUNDS;
        }
        if (bals[from_acct] > UINT64_MAX - net_amount) {
            return CORE_WAL_ERR_OVERFLOW;
        }
        bals[to_acct] -= net_amount;
        bals[from_acct] += net_amount;
        return CORE_WAL_OK;
    }

    if (to_acct == fee_acct) {
        if (bals[to_acct] < gross) {
            return CORE_WAL_ERR_INSUFFICIENT_FUNDS;
        }
        if (bals[from_acct] > UINT64_MAX - gross) {
            return CORE_WAL_ERR_OVERFLOW;
        }
        bals[to_acct] -= gross;
        bals[from_acct] += gross;
        return CORE_WAL_OK;
    }

    if (bals[to_acct] < net_amount || bals[fee_acct] < fee_amount) {
        return CORE_WAL_ERR_INSUFFICIENT_FUNDS;
    }
    if (bals[from_acct] > UINT64_MAX - gross) {
        return CORE_WAL_ERR_OVERFLOW;
    }
    bals[to_acct] -= net_amount;
    bals[fee_acct] -= fee_amount;
    bals[from_acct] += gross;
    return CORE_WAL_OK;
}

core_wal_status_t core_wal_init(core_wal_ledger_t *ledger, uint32_t account_count,
                                const uint64_t *initial_balances) {
    if (ledger == NULL || initial_balances == NULL) {
        return CORE_WAL_ERR_NULL;
    }
    if (account_count == UINT32_C(0) || account_count > CORE_WAL_MAX_ACCOUNTS) {
        return CORE_WAL_ERR_BAD_ACCOUNT;
    }

    uint64_t supply = UINT64_C(0);
    for (uint32_t i = UINT32_C(0); i < account_count; ++i) {
        if (initial_balances[i] > UINT64_MAX - supply) {
            return CORE_WAL_ERR_OVERFLOW;
        }
        supply += initial_balances[i];
    }

    wal_zero_bytes(ledger, sizeof(*ledger));
    ledger->account_count = account_count;
    ledger->entry_count = UINT32_C(0);
    ledger->total_supply = supply;
    ledger->next_seq = UINT64_C(1);
    ledger->last_hash = CORE_WAL_GENESIS_HASH;

    for (uint32_t i = UINT32_C(0); i < account_count; ++i) {
        ledger->initial_balances[i] = initial_balances[i];
        ledger->balances[i] = initial_balances[i];
    }
    return CORE_WAL_OK;
}

core_wal_status_t core_wal_preview_quote(const core_wal_ledger_t *ledger, const core_tx_t *tx,
                                         core_tx_quote_t *out_quote) {
    if (out_quote != NULL) {
        (void)wal_quote_fail(out_quote, CORE_WAL_ERR_NULL);
    }
    if (ledger == NULL || tx == NULL || out_quote == NULL) {
        return CORE_WAL_ERR_NULL;
    }
    if (ledger->account_count == UINT32_C(0) || ledger->account_count > CORE_WAL_MAX_ACCOUNTS) {
        return wal_quote_fail(out_quote, CORE_WAL_ERR_CORRUPT_WAL);
    }
    if (tx->from_acct >= ledger->account_count ||
        tx->to_acct >= ledger->account_count ||
        tx->fee_acct >= ledger->account_count) {
        return wal_quote_fail(out_quote, CORE_WAL_ERR_BAD_ACCOUNT);
    }
    if (tx->from_acct == tx->to_acct) {
        return wal_quote_fail(out_quote, CORE_WAL_ERR_SAME_ACCOUNT);
    }
    if (tx->amount == UINT64_C(0)) {
        return wal_quote_fail(out_quote, CORE_WAL_ERR_ZERO_AMOUNT);
    }
    if (tx->fee_bps > UINT32_C(10000)) {
        return wal_quote_fail(out_quote, CORE_WAL_ERR_BAD_FEE_BPS);
    }

    /* Overflow-free, division-free fee calculation:
     * amount = q * 10000 + r  =>  floor(amount * fee_bps / 10000) = q * fee_bps + floor(r * fee_bps / 10000) */
    core_divmod_u64_t dm_q;
    core_divmod_u64_t dm_r;
    if (!core_inline_divmod_u64(tx->amount, CORE_WAL_BPS_DENOM, &dm_q)) {
        return wal_quote_fail(out_quote, CORE_WAL_ERR_CORRUPT_WAL);
    }
    if (!core_inline_divmod_u64(dm_q.rem * (uint64_t)tx->fee_bps, CORE_WAL_BPS_DENOM, &dm_r)) {
        return wal_quote_fail(out_quote, CORE_WAL_ERR_CORRUPT_WAL);
    }
    uint64_t fee_amount = dm_q.quot * (uint64_t)tx->fee_bps + dm_r.quot;
    uint64_t net_amount = tx->amount - fee_amount;

    if (ledger->balances[tx->from_acct] < tx->amount) {
        return wal_quote_fail(out_quote, CORE_WAL_ERR_INSUFFICIENT_FUNDS);
    }
    if (tx->to_acct == tx->fee_acct) {
        if (ledger->balances[tx->to_acct] > UINT64_MAX - tx->amount) {
            return wal_quote_fail(out_quote, CORE_WAL_ERR_OVERFLOW);
        }
    } else {
        if (ledger->balances[tx->to_acct] > UINT64_MAX - net_amount) {
            return wal_quote_fail(out_quote, CORE_WAL_ERR_OVERFLOW);
        }
        if (tx->fee_acct != tx->from_acct &&
            ledger->balances[tx->fee_acct] > UINT64_MAX - fee_amount) {
            return wal_quote_fail(out_quote, CORE_WAL_ERR_OVERFLOW);
        }
    }

    out_quote->valid = UINT32_C(1);
    out_quote->status = CORE_WAL_OK;
    out_quote->gross_amount = tx->amount;
    out_quote->fee_amount = fee_amount;
    out_quote->net_amount = net_amount;
    return CORE_WAL_OK;
}

core_wal_status_t core_wal_commit_tx(core_wal_ledger_t *ledger, const core_tx_t *tx,
                                     uint64_t *out_seq) {
    if (ledger == NULL || tx == NULL) {
        return CORE_WAL_ERR_NULL;
    }

    core_tx_quote_t quote;
    core_wal_status_t st = core_wal_preview_quote(ledger, tx, &quote);
    if (st != CORE_WAL_OK) {
        return st;
    }
    if (ledger->entry_count >= CORE_WAL_MAX_ENTRIES) {
        return CORE_WAL_ERR_WAL_FULL;
    }
    if (ledger->next_seq == UINT64_C(0) || ledger->next_seq == UINT64_MAX) {
        return CORE_WAL_ERR_OVERFLOW;
    }

    uint64_t pre_sum = UINT64_C(0);
    if (!core_wal_check_conservation(ledger, &pre_sum)) {
        return CORE_WAL_ERR_CONSERVATION;
    }

    core_wal_status_t app = wal_apply_forward(ledger->balances, tx->from_acct, tx->to_acct,
                                              tx->fee_acct, quote.net_amount, quote.fee_amount);
    if (app != CORE_WAL_OK) {
        return app;
    }

    uint32_t idx = ledger->entry_count;
    core_wal_entry_t *e = &ledger->entries[idx];
    e->seq = ledger->next_seq;
    e->tx_id = tx->nonce;
    e->op = (uint32_t)CORE_WAL_OP_COMMIT;
    e->target_seq = UINT32_C(0);
    e->from_acct = tx->from_acct;
    e->to_acct = tx->to_acct;
    e->fee_acct = tx->fee_acct;
    e->rolled_back = UINT32_C(0);
    e->net_amount = quote.net_amount;
    e->fee_amount = quote.fee_amount;
    e->prev_hash = ledger->last_hash;
    e->entry_hash = wal_hash_entry(e);

    ledger->entry_count++;
    ledger->next_seq++;
    ledger->last_hash = e->entry_hash;

    if (out_seq != NULL) {
        *out_seq = e->seq;
    }
    return CORE_WAL_OK;
}

core_wal_status_t core_wal_rollback_tx(core_wal_ledger_t *ledger, uint64_t target_seq,
                                       uint64_t *out_rollback_seq) {
    if (ledger == NULL) {
        return CORE_WAL_ERR_NULL;
    }
    if (ledger->account_count == UINT32_C(0) ||
        ledger->account_count > CORE_WAL_MAX_ACCOUNTS ||
        ledger->entry_count > CORE_WAL_MAX_ENTRIES) {
        return CORE_WAL_ERR_CORRUPT_WAL;
    }
    if (target_seq == UINT64_C(0) || target_seq > (uint64_t)UINT32_MAX) {
        return CORE_WAL_ERR_BAD_TX_ID;
    }

    uint32_t found = UINT32_MAX;
    for (uint32_t i = UINT32_C(0); i < ledger->entry_count; ++i) {
        if (ledger->entries[i].seq == target_seq) {
            found = i;
            break;
        }
    }
    if (found == UINT32_MAX) {
        return CORE_WAL_ERR_BAD_TX_ID;
    }

    core_wal_entry_t *target = &ledger->entries[found];
    if (target->op != (uint32_t)CORE_WAL_OP_COMMIT) {
        return CORE_WAL_ERR_BAD_TX_ID;
    }
    if (target->rolled_back != UINT32_C(0)) {
        return CORE_WAL_ERR_ALREADY_ROLLED_BACK;
    }
    if (ledger->entry_count >= CORE_WAL_MAX_ENTRIES) {
        return CORE_WAL_ERR_WAL_FULL;
    }
    if (ledger->next_seq == UINT64_C(0) || ledger->next_seq == UINT64_MAX) {
        return CORE_WAL_ERR_OVERFLOW;
    }
    if (target->from_acct >= ledger->account_count ||
        target->to_acct >= ledger->account_count ||
        target->fee_acct >= ledger->account_count ||
        target->from_acct == target->to_acct) {
        return CORE_WAL_ERR_CORRUPT_WAL;
    }

    uint64_t pre_sum = UINT64_C(0);
    if (!core_wal_check_conservation(ledger, &pre_sum)) {
        return CORE_WAL_ERR_CONSERVATION;
    }

    core_wal_status_t rev = wal_apply_reverse(ledger->balances, target->from_acct,
                                              target->to_acct, target->fee_acct,
                                              target->net_amount, target->fee_amount);
    if (rev != CORE_WAL_OK) {
        return rev;
    }

    target->rolled_back = UINT32_C(1);

    uint32_t idx = ledger->entry_count;
    core_wal_entry_t *rb = &ledger->entries[idx];
    rb->seq = ledger->next_seq;
    rb->tx_id = target->tx_id;
    rb->op = (uint32_t)CORE_WAL_OP_ROLLBACK;
    rb->target_seq = (uint32_t)target_seq;
    rb->from_acct = target->from_acct;
    rb->to_acct = target->to_acct;
    rb->fee_acct = target->fee_acct;
    rb->rolled_back = UINT32_C(0);
    rb->net_amount = target->net_amount;
    rb->fee_amount = target->fee_amount;
    rb->prev_hash = ledger->last_hash;
    rb->entry_hash = wal_hash_entry(rb);

    ledger->entry_count++;
    ledger->next_seq++;
    ledger->last_hash = rb->entry_hash;

    if (out_rollback_seq != NULL) {
        *out_rollback_seq = rb->seq;
    }
    return CORE_WAL_OK;
}

bool core_wal_check_conservation(const core_wal_ledger_t *ledger, uint64_t *out_sum) {
    if (out_sum != NULL) {
        *out_sum = UINT64_C(0);
    }
    if (ledger == NULL || ledger->account_count == UINT32_C(0) ||
        ledger->account_count > CORE_WAL_MAX_ACCOUNTS) {
        return false;
    }

    uint64_t sum = UINT64_C(0);
    for (uint32_t i = UINT32_C(0); i < ledger->account_count; ++i) {
        if (ledger->balances[i] > UINT64_MAX - sum) {
            return false;
        }
        sum += ledger->balances[i];
    }
    for (uint32_t i = ledger->account_count; i < CORE_WAL_MAX_ACCOUNTS; ++i) {
        if (ledger->balances[i] != UINT64_C(0)) {
            return false;
        }
    }
    if (out_sum != NULL) {
        *out_sum = sum;
    }
    return (sum == ledger->total_supply);
}

core_wal_status_t core_wal_verify_recovery(const core_wal_ledger_t *ledger) {
    if (ledger == NULL) {
        return CORE_WAL_ERR_NULL;
    }
    if (ledger->account_count == UINT32_C(0) ||
        ledger->account_count > CORE_WAL_MAX_ACCOUNTS ||
        ledger->entry_count > CORE_WAL_MAX_ENTRIES) {
        return CORE_WAL_ERR_CORRUPT_WAL;
    }

    uint64_t sim[CORE_WAL_MAX_ACCOUNTS];
    uint64_t init_sum = UINT64_C(0);
    for (uint32_t i = UINT32_C(0); i < CORE_WAL_MAX_ACCOUNTS; ++i) {
        sim[i] = ledger->initial_balances[i];
        if (i < ledger->account_count) {
            if (sim[i] > UINT64_MAX - init_sum) {
                return CORE_WAL_ERR_OVERFLOW;
            }
            init_sum += sim[i];
        } else if (sim[i] != UINT64_C(0)) {
            return CORE_WAL_ERR_CORRUPT_WAL;
        }
    }
    if (init_sum != ledger->total_supply) {
        return CORE_WAL_ERR_CONSERVATION;
    }

    uint8_t seen_rollback[CORE_WAL_MAX_ENTRIES];
    wal_zero_bytes(seen_rollback, sizeof(seen_rollback));

    uint64_t expected_prev = CORE_WAL_GENESIS_HASH;
    uint64_t expected_seq = UINT64_C(1);

    for (uint32_t i = UINT32_C(0); i < ledger->entry_count; ++i) {
        const core_wal_entry_t *e = &ledger->entries[i];
        if (e->seq != expected_seq || e->prev_hash != expected_prev) {
            return CORE_WAL_ERR_CORRUPT_WAL;
        }
        if (e->entry_hash != wal_hash_entry(e)) {
            return CORE_WAL_ERR_CORRUPT_WAL;
        }
        if (e->from_acct >= ledger->account_count ||
            e->to_acct >= ledger->account_count ||
            e->fee_acct >= ledger->account_count ||
            e->from_acct == e->to_acct) {
            return CORE_WAL_ERR_CORRUPT_WAL;
        }

        if (e->op == (uint32_t)CORE_WAL_OP_COMMIT) {
            if (e->target_seq != UINT32_C(0) || e->rolled_back > UINT32_C(1)) {
                return CORE_WAL_ERR_CORRUPT_WAL;
            }
            core_wal_status_t app = wal_apply_forward(sim, e->from_acct, e->to_acct,
                                                      e->fee_acct, e->net_amount, e->fee_amount);
            if (app != CORE_WAL_OK) {
                return CORE_WAL_ERR_CORRUPT_WAL;
            }
        } else if (e->op == (uint32_t)CORE_WAL_OP_ROLLBACK) {
            if (e->rolled_back != UINT32_C(0) || e->target_seq == UINT32_C(0)) {
                return CORE_WAL_ERR_CORRUPT_WAL;
            }
            uint32_t tidx = UINT32_MAX;
            for (uint32_t j = UINT32_C(0); j < i; ++j) {
                if (ledger->entries[j].seq == (uint64_t)e->target_seq) {
                    tidx = j;
                    break;
                }
            }
            if (tidx == UINT32_MAX) {
                return CORE_WAL_ERR_CORRUPT_WAL;
            }
            const core_wal_entry_t *tgt = &ledger->entries[tidx];
            if (tgt->op != (uint32_t)CORE_WAL_OP_COMMIT ||
                tgt->rolled_back != UINT32_C(1) ||
                seen_rollback[tidx] != UINT8_C(0) ||
                tgt->from_acct != e->from_acct ||
                tgt->to_acct != e->to_acct ||
                tgt->fee_acct != e->fee_acct ||
                tgt->net_amount != e->net_amount ||
                tgt->fee_amount != e->fee_amount) {
                return CORE_WAL_ERR_CORRUPT_WAL;
            }
            seen_rollback[tidx] = UINT8_C(1);

            core_wal_status_t rev = wal_apply_reverse(sim, e->from_acct, e->to_acct,
                                                      e->fee_acct, e->net_amount, e->fee_amount);
            if (rev != CORE_WAL_OK) {
                return CORE_WAL_ERR_CORRUPT_WAL;
            }
        } else {
            return CORE_WAL_ERR_CORRUPT_WAL;
        }

        expected_prev = e->entry_hash;
        expected_seq++;
    }

    for (uint32_t i = UINT32_C(0); i < ledger->entry_count; ++i) {
        if (ledger->entries[i].op == (uint32_t)CORE_WAL_OP_COMMIT &&
            ledger->entries[i].rolled_back != UINT32_C(0) &&
            seen_rollback[i] == UINT8_C(0)) {
            return CORE_WAL_ERR_CORRUPT_WAL;
        }
    }

    if (ledger->last_hash != expected_prev || ledger->next_seq != expected_seq) {
        return CORE_WAL_ERR_CORRUPT_WAL;
    }

    uint64_t sim_sum = UINT64_C(0);
    for (uint32_t i = UINT32_C(0); i < CORE_WAL_MAX_ACCOUNTS; ++i) {
        if (sim[i] != ledger->balances[i]) {
            return CORE_WAL_ERR_CORRUPT_WAL;
        }
        sim_sum += sim[i];
    }
    if (sim_sum != ledger->total_supply) {
        return CORE_WAL_ERR_CONSERVATION;
    }
    return CORE_WAL_OK;
}

const char *core_wal_status_name(core_wal_status_t st) {
    if (st == CORE_WAL_OK) {
        return "OK";
    }
    if (st == CORE_WAL_ERR_NULL) {
        return "ERR_NULL";
    }
    if (st == CORE_WAL_ERR_BAD_ACCOUNT) {
        return "ERR_BAD_ACCOUNT";
    }
    if (st == CORE_WAL_ERR_SAME_ACCOUNT) {
        return "ERR_SAME_ACCOUNT";
    }
    if (st == CORE_WAL_ERR_ZERO_AMOUNT) {
        return "ERR_ZERO_AMOUNT";
    }
    if (st == CORE_WAL_ERR_INSUFFICIENT_FUNDS) {
        return "ERR_INSUFFICIENT_FUNDS";
    }
    if (st == CORE_WAL_ERR_OVERFLOW) {
        return "ERR_OVERFLOW";
    }
    if (st == CORE_WAL_ERR_WAL_FULL) {
        return "ERR_WAL_FULL";
    }
    if (st == CORE_WAL_ERR_BAD_TX_ID) {
        return "ERR_BAD_TX_ID";
    }
    if (st == CORE_WAL_ERR_ALREADY_ROLLED_BACK) {
        return "ERR_ALREADY_ROLLED_BACK";
    }
    if (st == CORE_WAL_ERR_CORRUPT_WAL) {
        return "ERR_CORRUPT_WAL";
    }
    if (st == CORE_WAL_ERR_CONSERVATION) {
        return "ERR_CONSERVATION";
    }
    if (st == CORE_WAL_ERR_BAD_FEE_BPS) {
        return "ERR_BAD_FEE_BPS";
    }
    return "UNKNOWN";
}
