/* SPDX-License-Identifier: MIT */
#include "flow_fixed128_ring0.h"

flow_f128_i64 wrap_flow_q16_add_sat_i64(flow_f128_i64 a, flow_f128_i64 b);
flow_f128_i64 wrap_flow_q16_sub_sat_i64(flow_f128_i64 a, flow_f128_i64 b);
flow_f128_u64 wrap_flow_fixed128_abs_i64(flow_f128_i64 x);
flow_f128_u32 wrap_flow_fixed128_abs_i32(flow_f128_i32 x);
flow_f128_i32 wrap_flow_q16_mul_sat_i32(flow_f128_i32 a, flow_f128_i32 b);
flow_f128_i32 wrap_flow_q16_mul_round_sat_i32(flow_f128_i32 a, flow_f128_i32 b);

flow_f128_i64 wrap_flow_q16_add_sat_i64(flow_f128_i64 a, flow_f128_i64 b) {
    return flow_q16_add_sat_i64(a, b);
}

flow_f128_i64 wrap_flow_q16_sub_sat_i64(flow_f128_i64 a, flow_f128_i64 b) {
    return flow_q16_sub_sat_i64(a, b);
}

flow_f128_u64 wrap_flow_fixed128_abs_i64(flow_f128_i64 x) {
    return flow_fixed128_abs_i64(x);
}

flow_f128_u32 wrap_flow_fixed128_abs_i32(flow_f128_i32 x) {
    return flow_fixed128_abs_i32(x);
}

flow_f128_i32 wrap_flow_q16_mul_sat_i32(flow_f128_i32 a, flow_f128_i32 b) {
    return flow_q16_mul_sat_i32(a, b);
}

flow_f128_i32 wrap_flow_q16_mul_round_sat_i32(flow_f128_i32 a, flow_f128_i32 b) {
    return flow_q16_mul_round_sat_i32(a, b);
}
