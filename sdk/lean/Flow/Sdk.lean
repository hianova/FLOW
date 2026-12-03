/-
  Flow.Sdk — Layer 1 Engineering Toolchain Umbrella (`FLOW/sdk`)
  ================================================================
  Combines Layer 0 domain-free math (`Flow.Math`) with Layer 1 engineering tools:
    - `Flow.Emit`      : File IO emitters for `.flow` cells, arenas, and bundles
    - `Flow.Schema`    : Full-512-bit C17/WGSL ABI generator + `stdHeader64`
    - `Flow.Morphism`       : QTT resource-typed (`linear` | `cartesian`) SSA `.fir` builder
    - `Flow.Canonical`      : Shared algebraic `.linear` morphisms for scalar/lattice/unitary projection
    - `Flow.SboxCertBundle` : Exact 4-bit S-box MC=4 circuit certificates
-/
import Flow.Math
import Flow.Emit
import Flow.Schema
import Flow.Morphism
import Flow.Canonical
import Flow.SboxCertBundle
