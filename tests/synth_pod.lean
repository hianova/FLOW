-- SPDX-License-Identifier: MIT
-- Synthetic Pure-Init Lean 4 Flat POD ABI test fixture (zero imports).

namespace SynthPod

-- Covers all 8 fixed-width scalar POD types with explicit alignment padding.
-- Offsets: tag_u8(0), delta_i8(1), flags_u16(2), bias_i16(4), _pad0(6),
--          seq_u32(8), val_i32(12), ts_u64(16), signed_i64(24) => 32B (align 8).
structure SynthHeader where
  tag_u8 : UInt8
  delta_i8 : Int8
  flags_u16 : UInt16
  bias_i16 : Int16
  _pad0 : UInt16
  seq_u32 : UInt32
  val_i32 : Int32
  ts_u64 : UInt64
  signed_i64 : Int64
  deriving Repr, DecidableEq

-- Covers fixed-length Vector fields alongside 64-bit scalar alignment.
-- Offsets: samples(0..32), weights(32..40), checksum(40..48) => 48B (align 8).
structure SynthFrame where
  samples : Vector Int32 8
  weights : Vector UInt16 4
  checksum : UInt64
  deriving Repr

end SynthPod
