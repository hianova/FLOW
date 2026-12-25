-- SPDX-License-Identifier: MIT
-- Pure-Init Lean 4 bit-exact specifications for FLOW Ring-0 fixed-point kernels.

def wrap_flow_q16_add_sat_i64 (a b : Int64) : Int64 :=
  let ua : UInt64 := a.toUInt64
  let ub : UInt64 := b.toUInt64
  let us : UInt64 := ua + ub
  let sign : UInt64 := 0x8000000000000000
  let ovf : UInt64 := ((ua ^^^ ub ^^^ 0xFFFFFFFFFFFFFFFF) &&& (ua ^^^ us)) &&& sign
  if ovf != 0 then
    if (ua &&& sign) != 0 then -0x8000000000000000 else 0x7FFFFFFFFFFFFFFF
  else
    us.toInt64

def wrap_flow_q16_sub_sat_i64 (a b : Int64) : Int64 :=
  let ua : UInt64 := a.toUInt64
  let ub : UInt64 := b.toUInt64
  let ud : UInt64 := ua - ub
  let sign : UInt64 := 0x8000000000000000
  let ovf : UInt64 := ((ua ^^^ ub) &&& (ua ^^^ ud)) &&& sign
  if ovf != 0 then
    if (ua &&& sign) != 0 then -0x8000000000000000 else 0x7FFFFFFFFFFFFFFF
  else
    ud.toInt64

def wrap_flow_fixed128_abs_i64 (x : Int64) : UInt64 :=
  let ux : UInt64 := x.toUInt64
  if x < 0 then 0 - ux else ux

def wrap_flow_fixed128_abs_i32 (x : Int32) : UInt32 :=
  let ux : UInt32 := x.toUInt32
  if x < 0 then 0 - ux else ux

def wrap_flow_q16_mul_sat_i32 (a b : Int32) : Int32 :=
  let neg : Bool := (a < 0) != (b < 0)
  let absA : UInt64 := (if a < 0 then 0 - a.toUInt32 else a.toUInt32).toUInt64
  let absB : UInt64 := (if b < 0 then 0 - b.toUInt32 else b.toUInt32).toUInt64
  let mag : UInt64 := (absA * absB) >>> 16
  if neg then
    if mag >= 0x80000000 then -0x80000000 else (0 - mag.toUInt32).toInt32
  else
    if mag > 0x7FFFFFFF then 0x7FFFFFFF else mag.toUInt32.toInt32

def wrap_flow_q16_mul_round_sat_i32 (a b : Int32) : Int32 :=
  let neg : Bool := (a < 0) != (b < 0)
  let absA : UInt64 := (if a < 0 then 0 - a.toUInt32 else a.toUInt32).toUInt64
  let absB : UInt64 := (if b < 0 then 0 - b.toUInt32 else b.toUInt32).toUInt64
  let mag : UInt64 := (absA * absB + 32768) >>> 16
  if neg then
    if mag >= 0x80000000 then -0x80000000 else (0 - mag.toUInt32).toInt32
  else
    if mag > 0x7FFFFFFF then 0x7FFFFFFF else mag.toUInt32.toInt32
