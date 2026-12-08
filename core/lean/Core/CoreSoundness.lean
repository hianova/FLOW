/-
  Core.CoreSoundness — Pure-Init Lean 4 Formalization of Core Ring-0 Primitives

  Zero external imports, Pure-Init Lean 4 proof kernel.
  Covers all 4 Layer-0 pillars of include/core_ring0.h:
    1. Belnap B4 four-valued lattice laws, taint monotonicity, & KleinV4 Klein-V4 involutions
    2. Cech 1-cochain Z4/V4 coboundary gauge invariance & simplicial d1 o d2 = 0
    3. Quotient DAG passthrough compression invariant & 6-bit lifecycle preservation
    4. Atomic Double-Entry WAL conservation & compensating rollback invertibility
-/

namespace Core

/- ============================================================================
   Pillar 1: Belnap B4 Four-Valued Lattice, Taint Monotonicity & KleinV4 Klein-V4
   ============================================================================ -/

/-- Belnap 4-valued truth/knowledge type matching core_b4_t:
    bot = 0b00, f = 0b01, t = 0b10, top = 0b11. -/
inductive B4
  | bot
  | f
  | t
  | top
  deriving DecidableEq, Repr

namespace B4

/-- Bit representation matching core_b4_t (bit 0 = false-evidence, bit 1 = true-evidence). -/
def toBits : B4 → Fin 4
  | bot => ⟨0, by decide⟩
  | f   => ⟨1, by decide⟩
  | t   => ⟨2, by decide⟩
  | top => ⟨3, by decide⟩

def ofBits (x : Fin 4) : B4 :=
  match x.val with
  | 0 => bot
  | 1 => f
  | 2 => t
  | _ => top

theorem ofBits_toBits (a : B4) : ofBits (toBits a) = a := by
  cases a <;> rfl

theorem toBits_ofBits (x : Fin 4) : toBits (ofBits x) = x := by
  rcases x with ⟨v, hv⟩
  match v with
  | 0 => rfl
  | 1 => rfl
  | 2 => rfl
  | 3 => rfl

/-- Truth meet (false-evidence OR, true-evidence AND). -/
def tmeet (a b : B4) : B4 :=
  match a, b with
  | f, _     => f
  | _, f     => f
  | t, x     => x
  | x, t     => x
  | bot, bot => bot
  | top, top => top
  | bot, top => f
  | top, bot => f

/-- Truth join (true-evidence OR, false-evidence AND). -/
def tjoin (a b : B4) : B4 :=
  match a, b with
  | t, _     => t
  | _, t     => t
  | f, x     => x
  | x, f     => x
  | bot, bot => bot
  | top, top => top
  | bot, top => t
  | top, bot => t

/-- Knowledge meet (evidence intersection). -/
def kmeet (a b : B4) : B4 :=
  match a, b with
  | bot, _   => bot
  | _, bot   => bot
  | top, x   => x
  | x, top   => x
  | f, f     => f
  | t, t     => t
  | f, t     => bot
  | t, f     => bot

/-- Knowledge join (evidence union / taint aggregation). -/
def kjoin (a b : B4) : B4 :=
  match a, b with
  | top, _   => top
  | _, top   => top
  | bot, x   => x
  | x, bot   => x
  | f, f     => f
  | t, t     => t
  | f, t     => top
  | t, f     => top

/-- Truth negation: bot->bot, f<->t, top->top. -/
def neg : B4 → B4
  | bot => bot
  | f   => t
  | t   => f
  | top => top

/-- Conflation (knowledge negation): bot<->top, f->f, t->t. -/
def conf : B4 → B4
  | bot => top
  | f   => f
  | t   => t
  | top => bot

/-- Truth partial order (a <=_t b). -/
def tle (a b : B4) : Bool :=
  tmeet a b == a

/-- Knowledge/information partial order (a <=_k b). -/
def kle (a b : B4) : Bool :=
  kmeet a b == a

theorem tmeet_comm (a b : B4) : tmeet a b = tmeet b a := by
  cases a <;> cases b <;> rfl

theorem tmeet_assoc (a b c : B4) : tmeet (tmeet a b) c = tmeet a (tmeet b c) := by
  cases a <;> cases b <;> cases c <;> rfl

theorem tmeet_idem (a : B4) : tmeet a a = a := by
  cases a <;> rfl

theorem tjoin_comm (a b : B4) : tjoin a b = tjoin b a := by
  cases a <;> cases b <;> rfl

theorem tjoin_assoc (a b c : B4) : tjoin (tjoin a b) c = tjoin a (tjoin b c) := by
  cases a <;> cases b <;> cases c <;> rfl

theorem tjoin_idem (a : B4) : tjoin a a = a := by
  cases a <;> rfl

theorem kmeet_comm (a b : B4) : kmeet a b = kmeet b a := by
  cases a <;> cases b <;> rfl

theorem kmeet_assoc (a b c : B4) : kmeet (kmeet a b) c = kmeet a (kmeet b c) := by
  cases a <;> cases b <;> cases c <;> rfl

theorem kmeet_idem (a : B4) : kmeet a a = a := by
  cases a <;> rfl

theorem kjoin_comm (a b : B4) : kjoin a b = kjoin b a := by
  cases a <;> cases b <;> rfl

theorem kjoin_assoc (a b c : B4) : kjoin (kjoin a b) c = kjoin a (kjoin b c) := by
  cases a <;> cases b <;> cases c <;> rfl

theorem kjoin_idem (a : B4) : kjoin a a = a := by
  cases a <;> rfl

theorem truth_absorption (a b : B4) :
    tmeet a (tjoin a b) = a ∧ tjoin a (tmeet a b) = a := by
  cases a <;> cases b <;> exact ⟨rfl, rfl⟩

theorem knowledge_absorption (a b : B4) :
    kmeet a (kjoin a b) = a ∧ kjoin a (kmeet a b) = a := by
  cases a <;> cases b <;> exact ⟨rfl, rfl⟩

theorem truth_distributive (a b c : B4) :
    tmeet a (tjoin b c) = tjoin (tmeet a b) (tmeet a c) ∧
    tjoin a (tmeet b c) = tmeet (tjoin a b) (tjoin a c) := by
  cases a <;> cases b <;> cases c <;> exact ⟨rfl, rfl⟩

theorem knowledge_distributive (a b c : B4) :
    kmeet a (kjoin b c) = kjoin (kmeet a b) (kmeet a c) ∧
    kjoin a (kmeet b c) = kmeet (kjoin a b) (kjoin a c) := by
  cases a <;> cases b <;> cases c <;> exact ⟨rfl, rfl⟩

theorem neg_involutive (a : B4) : neg (neg a) = a := by
  cases a <;> rfl

theorem conf_involutive (a : B4) : conf (conf a) = a := by
  cases a <;> rfl

theorem neg_conf_comm (a : B4) : neg (conf a) = conf (neg a) := by
  cases a <;> rfl

theorem neg_demorgan (a b : B4) :
    neg (tmeet a b) = tjoin (neg a) (neg b) ∧
    neg (tjoin a b) = tmeet (neg a) (neg b) := by
  cases a <;> cases b <;> exact ⟨rfl, rfl⟩

theorem conf_demorgan (a b : B4) :
    conf (kmeet a b) = kjoin (conf a) (conf b) ∧
    conf (kjoin a b) = kmeet (conf a) (conf b) := by
  cases a <;> cases b <;> exact ⟨rfl, rfl⟩

theorem neg_preserves_knowledge (a b : B4) :
    neg (kmeet a b) = kmeet (neg a) (neg b) ∧
    neg (kjoin a b) = kjoin (neg a) (neg b) := by
  cases a <;> cases b <;> exact ⟨rfl, rfl⟩

theorem conf_preserves_truth (a b : B4) :
    conf (tmeet a b) = tmeet (conf a) (conf b) ∧
    conf (tjoin a b) = tjoin (conf a) (conf b) := by
  cases a <;> cases b <;> exact ⟨rfl, rfl⟩

theorem kle_refl (a : B4) : kle a a = true := by
  cases a <;> rfl

theorem kle_antisymm (a b : B4) (hab : kle a b = true) (hba : kle b a = true) : a = b := by
  cases a <;> cases b <;> first | rfl | contradiction

theorem kle_trans (a b c : B4) (hab : kle a b = true) (hbc : kle b c = true) :
    kle a c = true := by
  cases a <;> cases b <;> cases c <;> first | rfl | contradiction

theorem tle_refl (a : B4) : tle a a = true := by
  cases a <;> rfl

theorem tle_antisymm (a b : B4) (hab : tle a b = true) (hba : tle b a = true) : a = b := by
  cases a <;> cases b <;> first | rfl | contradiction

theorem tle_trans (a b c : B4) (hab : tle a b = true) (hbc : tle b c = true) :
    tle a c = true := by
  cases a <;> cases b <;> cases c <;> first | rfl | contradiction

/-- Monotone taint propagation under knowledge order: kjoin, kmeet, tmeet, tjoin, and neg
    all preserve <=_k. -/
theorem kjoin_kle_mono (a1 a2 b1 b2 : B4)
    (ha : kle a1 a2 = true) (hb : kle b1 b2 = true) :
    kle (kjoin a1 b1) (kjoin a2 b2) = true := by
  cases a1 <;> cases a2 <;> cases ha <;> cases b1 <;> cases b2 <;> first | rfl | cases hb

theorem kmeet_kle_mono (a1 a2 b1 b2 : B4)
    (ha : kle a1 a2 = true) (hb : kle b1 b2 = true) :
    kle (kmeet a1 b1) (kmeet a2 b2) = true := by
  cases a1 <;> cases a2 <;> cases ha <;> cases b1 <;> cases b2 <;> first | rfl | cases hb

theorem tmeet_kle_mono (a1 a2 b1 b2 : B4)
    (ha : kle a1 a2 = true) (hb : kle b1 b2 = true) :
    kle (tmeet a1 b1) (tmeet a2 b2) = true := by
  cases a1 <;> cases a2 <;> cases ha <;> cases b1 <;> cases b2 <;> first | rfl | cases hb

theorem tjoin_kle_mono (a1 a2 b1 b2 : B4)
    (ha : kle a1 a2 = true) (hb : kle b1 b2 = true) :
    kle (tjoin a1 b1) (tjoin a2 b2) = true := by
  cases a1 <;> cases a2 <;> cases ha <;> cases b1 <;> cases b2 <;> first | rfl | cases hb

theorem neg_kle_mono (a b : B4) (h : kle a b = true) :
    kle (neg a) (neg b) = true := by
  cases a <;> cases b <;> first | rfl | contradiction

/-- Taint absorption: top (contradiction/taint) is absorbing under kjoin and upper bound of <=_k. -/
theorem kjoin_top_absorbing (a : B4) :
    kjoin a top = top ∧ kjoin top a = top ∧ kle a top = true ∧ kle bot a = true := by
  cases a <;> exact ⟨rfl, rfl, rfl, rfl⟩

/-- Taint monotonicity witness: joining any evidence can only increase knowledge taint. -/
theorem kjoin_increases_taint (a b : B4) :
    kle a (kjoin a b) = true ∧ kle b (kjoin a b) = true := by
  cases a <;> cases b <;> exact ⟨rfl, rfl⟩

end B4

/-- KleinV4ian fundamental legal relations (two Klein-V4 squares) matching core_hohfeld_t. -/
inductive KleinV4
  | right
  | duty
  | noRight
  | privilege
  | power
  | liability
  | disability
  | immunity
  deriving DecidableEq, Repr

namespace KleinV4

def toNat : KleinV4 → Nat
  | right      => 0
  | duty       => 1
  | noRight    => 2
  | privilege  => 3
  | power      => 4
  | liability  => 5
  | disability => 6
  | immunity   => 7

def fromNat : Nat → KleinV4
  | 0 => right
  | 1 => duty
  | 2 => noRight
  | 3 => privilege
  | 4 => power
  | 5 => liability
  | 6 => disability
  | _ => immunity

/-- Correlative (r ^ 1). -/
def correlative : KleinV4 → KleinV4
  | right      => duty
  | duty       => right
  | noRight    => privilege
  | privilege  => noRight
  | power      => liability
  | liability  => power
  | disability => immunity
  | immunity   => disability

/-- Opposite (r ^ 2). -/
def opposite : KleinV4 → KleinV4
  | right      => noRight
  | duty       => privilege
  | noRight    => right
  | privilege  => duty
  | power      => disability
  | liability  => immunity
  | disability => power
  | immunity   => liability

/-- Dual (r ^ 3). -/
def dual : KleinV4 → KleinV4
  | right      => privilege
  | duty       => noRight
  | noRight    => duty
  | privilege  => right
  | power      => immunity
  | liability  => disability
  | disability => liability
  | immunity   => power

theorem correlative_xor1 (r : KleinV4) : toNat (correlative r) = (toNat r) ^^^ 1 := by
  cases r <;> decide

theorem opposite_xor2 (r : KleinV4) : toNat (opposite r) = (toNat r) ^^^ 2 := by
  cases r <;> decide

theorem dual_xor3 (r : KleinV4) : toNat (dual r) = (toNat r) ^^^ 3 := by
  cases r <;> decide

theorem correlative_involutive (r : KleinV4) : correlative (correlative r) = r := by
  cases r <;> rfl

theorem opposite_involutive (r : KleinV4) : opposite (opposite r) = r := by
  cases r <;> rfl

theorem dual_involutive (r : KleinV4) : dual (dual r) = r := by
  cases r <;> rfl

theorem klein_v4_composition (r : KleinV4) :
    correlative (opposite r) = dual r ∧
    opposite (correlative r) = dual r ∧
    correlative (dual r) = opposite r ∧
    opposite (dual r) = correlative r := by
  cases r <;> exact ⟨rfl, rfl, rfl, rfl⟩

theorem square_closed (r : KleinV4) :
    (toNat r < 4 ↔ toNat (correlative r) < 4) ∧
    (toNat r < 4 ↔ toNat (opposite r) < 4) ∧
    (toNat r < 4 ↔ toNat (dual r) < 4) := by
  cases r <;> decide

end KleinV4

/-- Klein-V4 addition matching core_v4_add(a, b) = (a ^ b) & 3 on Fin 4. -/
def v4Add (a b : Fin 4) : Fin 4 :=
  match a.val, b.val with
  | 0, _ => b
  | _, 0 => a
  | 1, 1 => ⟨0, by decide⟩
  | 1, 2 => ⟨3, by decide⟩
  | 1, 3 => ⟨2, by decide⟩
  | 2, 1 => ⟨3, by decide⟩
  | 2, 2 => ⟨0, by decide⟩
  | 2, 3 => ⟨1, by decide⟩
  | 3, 1 => ⟨2, by decide⟩
  | 3, 2 => ⟨1, by decide⟩
  | 3, 3 => ⟨0, by decide⟩
  | _, _ => ⟨0, by decide⟩

theorem v4Add_eq_bitXor (a b : Fin 4) :
    (v4Add a b).val = (a.val ^^^ b.val) % 4 := by
  rcases a with ⟨a, ha⟩; rcases b with ⟨b, hb⟩
  match a, b with
  | 0, 0 | 0, 1 | 0, 2 | 0, 3
  | 1, 0 | 1, 1 | 1, 2 | 1, 3
  | 2, 0 | 2, 1 | 2, 2 | 2, 3
  | 3, 0 | 3, 1 | 3, 2 | 3, 3 => simp [v4Add] <;> decide +revert

theorem v4Add_comm (a b : Fin 4) : v4Add a b = v4Add b a := by
  rcases a with ⟨a, ha⟩; rcases b with ⟨b, hb⟩
  apply Fin.ext
  match a, b with
  | 0, 0 | 0, 1 | 0, 2 | 0, 3
  | 1, 0 | 1, 1 | 1, 2 | 1, 3
  | 2, 0 | 2, 1 | 2, 2 | 2, 3
  | 3, 0 | 3, 1 | 3, 2 | 3, 3 => rfl

theorem v4Add_assoc (a b c : Fin 4) : v4Add (v4Add a b) c = v4Add a (v4Add b c) := by
  rcases a with ⟨a, ha⟩; rcases b with ⟨b, hb⟩; rcases c with ⟨c, hc⟩
  apply Fin.ext
  match a, b, c with
  | 0, 0, 0 | 0, 0, 1 | 0, 0, 2 | 0, 0, 3
  | 0, 1, 0 | 0, 1, 1 | 0, 1, 2 | 0, 1, 3
  | 0, 2, 0 | 0, 2, 1 | 0, 2, 2 | 0, 2, 3
  | 0, 3, 0 | 0, 3, 1 | 0, 3, 2 | 0, 3, 3
  | 1, 0, 0 | 1, 0, 1 | 1, 0, 2 | 1, 0, 3
  | 1, 1, 0 | 1, 1, 1 | 1, 1, 2 | 1, 1, 3
  | 1, 2, 0 | 1, 2, 1 | 1, 2, 2 | 1, 2, 3
  | 1, 3, 0 | 1, 3, 1 | 1, 3, 2 | 1, 3, 3
  | 2, 0, 0 | 2, 0, 1 | 2, 0, 2 | 2, 0, 3
  | 2, 1, 0 | 2, 1, 1 | 2, 1, 2 | 2, 1, 3
  | 2, 2, 0 | 2, 2, 1 | 2, 2, 2 | 2, 2, 3
  | 2, 3, 0 | 2, 3, 1 | 2, 3, 2 | 2, 3, 3
  | 3, 0, 0 | 3, 0, 1 | 3, 0, 2 | 3, 0, 3
  | 3, 1, 0 | 3, 1, 1 | 3, 1, 2 | 3, 1, 3
  | 3, 2, 0 | 3, 2, 1 | 3, 2, 2 | 3, 2, 3
  | 3, 3, 0 | 3, 3, 1 | 3, 3, 2 | 3, 3, 3 => rfl

theorem v4Add_self (a : Fin 4) : v4Add a a = ⟨0, by decide⟩ := by
  rcases a with ⟨a, ha⟩
  apply Fin.ext
  match a with
  | 0 | 1 | 2 | 3 => rfl

theorem v4Add_zero_right (a : Fin 4) : v4Add a ⟨0, by decide⟩ = a := by
  rcases a with ⟨a, ha⟩
  apply Fin.ext
  match a with
  | 0 | 1 | 2 | 3 => rfl

/- ============================================================================
   Pillar 2: Cech 1-Cochain Z4/V4 Coboundary Gauge Invariance & d1 o d2 = 0
   ============================================================================ -/

def z4Add (a b : Fin 4) : Fin 4 :=
  ⟨if a.val + b.val < 4 then a.val + b.val else a.val + b.val - 4, by
    rcases a with ⟨a, ha⟩; rcases b with ⟨b, hb⟩; dsimp; split <;> omega⟩

def z4Sub (a b : Fin 4) : Fin 4 :=
  ⟨if b.val ≤ a.val then a.val - b.val else 4 + a.val - b.val, by
    rcases a with ⟨a, ha⟩; rcases b with ⟨b, hb⟩; dsimp; split <;> omega⟩

theorem z4Add_eq_mod (a b : Fin 4) : (z4Add a b).val = (a.val + b.val) % 4 := by
  rcases a with ⟨a, ha⟩; rcases b with ⟨b, hb⟩; dsimp [z4Add]; split <;> omega

theorem z4Sub_eq_mod (a b : Fin 4) : (z4Sub a b).val = (4 + a.val - b.val) % 4 := by
  rcases a with ⟨a, ha⟩; rcases b with ⟨b, hb⟩; dsimp [z4Sub]; split <;> omega

/-- Z4 3-cycle holonomy defect matching core_z4_cycle3: (e01 + e12 - e02) mod 4. -/
def z4Cycle3 (e01 e12 e02 : Fin 4) : Fin 4 :=
  z4Sub (z4Add e01 e12) e02

/-- Z4 0-cochain coboundary on triangle (0,1,2): (phi1 - phi0, phi2 - phi1, phi2 - phi0). -/
def z4Coboundary3 (phi0 phi1 phi2 : Fin 4) : Fin 4 × Fin 4 × Fin 4 :=
  (z4Sub phi1 phi0, z4Sub phi2 phi1, z4Sub phi2 phi0)

theorem z4_coboundary_zero_holonomy (phi0 phi1 phi2 : Fin 4) :
    let (e01, e12, e02) := z4Coboundary3 phi0 phi1 phi2
    z4Cycle3 e01 e12 e02 = ⟨0, by decide⟩ := by
  revert phi0 phi1 phi2
  decide

theorem z4Cycle3_val (e01 e12 e02 : Fin 4) :
    (z4Cycle3 e01 e12 e02).val = (e01.val + e12.val + (4 - e02.val)) % 4 := by
  revert e01 e12 e02
  decide

theorem z4_cycle3_add_hom (a01 a12 a02 b01 b12 b02 : Fin 4) :
    z4Cycle3 (z4Add a01 b01) (z4Add a12 b12) (z4Add a02 b02) =
    z4Add (z4Cycle3 a01 a12 a02) (z4Cycle3 b01 b12 b02) := by
  apply Fin.ext
  rw [z4Cycle3_val, z4Add_eq_mod, z4Add_eq_mod, z4Add_eq_mod, z4Add_eq_mod,
      z4Cycle3_val, z4Cycle3_val]
  rcases a01 with ⟨a1, ha1⟩; rcases a12 with ⟨a2, ha2⟩; rcases a02 with ⟨a3, ha3⟩
  rcases b01 with ⟨b1, hb1⟩; rcases b12 with ⟨b2, hb2⟩; rcases b02 with ⟨b3, hb3⟩
  dsimp
  have hL : ((a1 + b1) % 4 + (a2 + b2) % 4 + (4 - (a3 + b3) % 4)) % 4 =
      ((a1 + a2 + (4 - a3)) + (b1 + b2 + (4 - b3))) % 4 := by
    have h1 : (a1 + b1) % 4 = if a1 + b1 < 4 then a1 + b1 else a1 + b1 - 4 := by
      by_cases h : a1 + b1 < 4 <;> simp [h] <;> omega
    have h2 : (a2 + b2) % 4 = if a2 + b2 < 4 then a2 + b2 else a2 + b2 - 4 := by
      by_cases h : a2 + b2 < 4 <;> simp [h] <;> omega
    have h3 : (a3 + b3) % 4 = if a3 + b3 < 4 then a3 + b3 else a3 + b3 - 4 := by
      by_cases h : a3 + b3 < 4 <;> simp [h] <;> omega
    rw [h1, h2, h3]
    by_cases c1 : a1 + b1 < 4 <;> by_cases c2 : a2 + b2 < 4 <;> by_cases c3 : a3 + b3 < 4 <;>
      simp [c1, c2, c3] <;> omega
  rw [hL, Nat.add_mod]

theorem z4_gauge_invariance (e01 e12 e02 psi0 psi1 psi2 : Fin 4) :
    let (g01, g12, g02) := z4Coboundary3 psi0 psi1 psi2
    z4Cycle3 (z4Add e01 g01) (z4Add e12 g12) (z4Add e02 g02) = z4Cycle3 e01 e12 e02 := by
  dsimp [z4Coboundary3]
  rw [z4_cycle3_add_hom]
  have hzero : z4Cycle3 (z4Sub psi1 psi0) (z4Sub psi2 psi1) (z4Sub psi2 psi0) = ⟨0, by decide⟩ :=
    z4_coboundary_zero_holonomy psi0 psi1 psi2
  rw [hzero]
  rcases z4Cycle3 e01 e12 e02 with ⟨v, hv⟩
  apply Fin.ext
  dsimp [z4Add]
  split <;> omega

theorem z4_is_coboundary_iff_zero_cycle (e01 e12 e02 : Fin 4) :
    (∃ phi0 phi1 phi2 : Fin 4, z4Coboundary3 phi0 phi1 phi2 = (e01, e12, e02)) ↔
    z4Cycle3 e01 e12 e02 = ⟨0, by decide⟩ := by
  constructor
  · rintro ⟨phi0, phi1, phi2, h⟩
    have h0 := z4_coboundary_zero_holonomy phi0 phi1 phi2
    dsimp [z4Coboundary3] at h h0
    injection h with h1 h23
    injection h23 with h2 h3
    rw [← h1, ← h2, ← h3]
    exact h0
  · intro hz
    refine ⟨⟨0, by decide⟩, e01, e02, ?_⟩
    rcases e01 with ⟨v01, hv01⟩
    rcases e12 with ⟨v12, hv12⟩
    rcases e02 with ⟨v02, hv02⟩
    have hval := congrArg Fin.val hz
    rw [z4Cycle3_val] at hval
    dsimp at hval
    have h12 : (if v01 ≤ v02 then v02 - v01 else 4 + v02 - v01) = v12 := by
      split <;> omega
    have h01 : (if 0 ≤ v01 then v01 - 0 else 4 + v01 - 0) = v01 := by split <;> omega
    have h02 : (if 0 ≤ v02 then v02 - 0 else 4 + v02 - 0) = v02 := by split <;> omega
    dsimp [z4Coboundary3, z4Sub]
    refine Prod.ext (Fin.ext ?_) (Prod.ext (Fin.ext ?_) (Fin.ext ?_))
    · exact h01
    · exact h12
    · exact h02

/-- V4 3-cycle holonomy defect matching core_v4_cycle3: e01 ^ e12 ^ e02. -/
def v4Cycle3 (e01 e12 e02 : Fin 4) : Fin 4 :=
  v4Add (v4Add e01 e12) e02

/-- V4 0-cochain coboundary on triangle (0,1,2): (phi0^phi1, phi1^phi2, phi0^phi2). -/
def v4Coboundary3 (phi0 phi1 phi2 : Fin 4) : Fin 4 × Fin 4 × Fin 4 :=
  (v4Add phi0 phi1, v4Add phi1 phi2, v4Add phi0 phi2)

theorem v4_coboundary_zero_holonomy (phi0 phi1 phi2 : Fin 4) :
    let (e01, e12, e02) := v4Coboundary3 phi0 phi1 phi2
    v4Cycle3 e01 e12 e02 = ⟨0, by decide⟩ := by
  revert phi0 phi1 phi2
  decide

theorem v4_cycle3_add_hom (a01 a12 a02 b01 b12 b02 : Fin 4) :
    v4Cycle3 (v4Add a01 b01) (v4Add a12 b12) (v4Add a02 b02) =
    v4Add (v4Cycle3 a01 a12 a02) (v4Cycle3 b01 b12 b02) := by
  dsimp [v4Cycle3]
  rw [v4Add_assoc a01 b01 (v4Add a12 b12)]
  rw [v4Add_comm b01 (v4Add a12 b12), v4Add_assoc a12 b12 b01]
  rw [← v4Add_assoc a01 a12 (v4Add b12 b01)]
  rw [v4Add_comm b12 b01]
  rw [v4Add_assoc (v4Add a01 a12) (v4Add b01 b12) (v4Add a02 b02)]
  rw [v4Add_comm (v4Add b01 b12) (v4Add a02 b02)]
  rw [v4Add_assoc a02 b02 (v4Add b01 b12)]
  rw [← v4Add_assoc (v4Add a01 a12) a02 (v4Add b02 (v4Add b01 b12))]
  rw [v4Add_comm b02 (v4Add b01 b12)]

theorem v4_gauge_invariance (e01 e12 e02 psi0 psi1 psi2 : Fin 4) :
    let (g01, g12, g02) := v4Coboundary3 psi0 psi1 psi2
    v4Cycle3 (v4Add e01 g01) (v4Add e12 g12) (v4Add e02 g02) = v4Cycle3 e01 e12 e02 := by
  dsimp [v4Coboundary3]
  rw [v4_cycle3_add_hom]
  have hzero : v4Cycle3 (v4Add psi0 psi1) (v4Add psi1 psi2) (v4Add psi0 psi2) = ⟨0, by decide⟩ :=
    v4_coboundary_zero_holonomy psi0 psi1 psi2
  rw [hzero, v4Add_zero_right]

theorem v4_is_coboundary_iff_zero_cycle (e01 e12 e02 : Fin 4) :
    (∃ phi0 phi1 phi2 : Fin 4, v4Coboundary3 phi0 phi1 phi2 = (e01, e12, e02)) ↔
    v4Cycle3 e01 e12 e02 = ⟨0, by decide⟩ := by
  constructor
  · rintro ⟨phi0, phi1, phi2, h⟩
    have h0 := v4_coboundary_zero_holonomy phi0 phi1 phi2
    dsimp [v4Coboundary3] at h h0
    injection h with h1 h23
    injection h23 with h2 h3
    rw [← h1, ← h2, ← h3]
    exact h0
  · intro hz
    refine ⟨0, e01, e02, ?_⟩
    dsimp [v4Coboundary3]
    have h01 : v4Add 0 e01 = e01 := by
      rw [v4Add_comm]; exact v4Add_zero_right e01
    have h02 : v4Add 0 e02 = e02 := by
      rw [v4Add_comm]; exact v4Add_zero_right e02
    have h12 : v4Add e01 e02 = e12 := by
      dsimp [v4Cycle3] at hz
      have h := congrArg (fun x => v4Add x e02) hz
      rw [v4Add_assoc (v4Add e01 e12) e02 e02, v4Add_self, v4Add_zero_right] at h
      have hz0 : v4Add (0 : Fin 4) e02 = e02 := by
        rw [v4Add_comm]; exact v4Add_zero_right e02
      change v4Add e01 e12 = v4Add 0 e02 at h
      rw [hz0] at h
      have h' := congrArg (fun x => v4Add e01 x) h
      rw [← v4Add_assoc e01 e01 e12, v4Add_self] at h'
      have hz1 : v4Add (0 : Fin 4) e12 = e12 := by
        rw [v4Add_comm]; exact v4Add_zero_right e12
      change v4Add 0 e12 = v4Add e01 e02 at h'
      rw [hz1] at h'
      exact h'.symm
    rw [h01, h12, h02]

/-- Bounded integer matrix multiplication (for chain complex nilpotence d1 o d2 = 0). -/
def matMul3x3x1 (A : Fin 3 → Fin 3 → Int) (B : Fin 3 → Fin 1 → Int) : Fin 3 → Fin 1 → Int :=
  fun r c => A r 0 * B 0 c + A r 1 * B 1 c + A r 2 * B 2 c

/-- Triangle boundary d1 (C1 -> C0) matching core_chain_build_triangle_boundary. -/
def triangleD1 : Fin 3 → Fin 3 → Int
  | ⟨0, _⟩, ⟨0, _⟩ => -1
  | ⟨0, _⟩, ⟨1, _⟩ => 0
  | ⟨0, _⟩, ⟨2, _⟩ => -1
  | ⟨1, _⟩, ⟨0, _⟩ => 1
  | ⟨1, _⟩, ⟨1, _⟩ => -1
  | ⟨1, _⟩, ⟨2, _⟩ => 0
  | ⟨2, _⟩, ⟨0, _⟩ => 0
  | ⟨2, _⟩, ⟨1, _⟩ => 1
  | ⟨2, _⟩, ⟨2, _⟩ => 1

/-- Triangle boundary d2 (C2 -> C1) matching core_chain_build_triangle_boundary. -/
def triangleD2 : Fin 3 → Fin 1 → Int
  | ⟨0, _⟩, _ => 1
  | ⟨1, _⟩, _ => 1
  | ⟨2, _⟩, _ => -1

/-- Exact matrix boundary nilpotence d1 * d2 = 0 on the canonical triangle. -/
theorem triangle_boundary_nilpotent (r : Fin 3) (c : Fin 1) :
    matMul3x3x1 triangleD1 triangleD2 r c = 0 := by
  rcases r with ⟨r, hr⟩; rcases c with ⟨c, hc⟩
  match r, c with
  | 0, 0 => rfl
  | 1, 0 => rfl
  | 2, 0 => rfl

/-- General oriented 1-simplex boundary operator on vertex chain Nat -> Int. -/
def edgeBoundary (u v : Nat) (coeff : Int) (w : Nat) : Int :=
  (if w = v then coeff else 0) - (if w = u then coeff else 0)

/-- General oriented 2-simplex composition d1(d2([v0, v1, v2])). -/
def simplex2Boundary (v0 v1 v2 : Nat) (coeff : Int) (w : Nat) : Int :=
  edgeBoundary v1 v2 coeff w - edgeBoundary v0 v2 coeff w + edgeBoundary v0 v1 coeff w

/-- Universal simplicial boundary nilpotence: d1(d2(sigma)) = 0 for ANY triangle (v0, v1, v2). -/
theorem simplex2_boundary_nilpotent (v0 v1 v2 : Nat) (coeff : Int) (w : Nat) :
    simplex2Boundary v0 v1 v2 coeff w = 0 := by
  unfold simplex2Boundary edgeBoundary
  by_cases h0 : w = v0 <;> by_cases h1 : w = v1 <;> by_cases h2 : w = v2 <;>
    simp [h0, h1, h2] <;> omega

/- ============================================================================
   Pillar 3: Quotient DAG Passthrough Compression & Lifecycle Mask Preservation
   ============================================================================ -/

/-- 6-bit lifecycle mask matching CORE_LC_* bits 0..5 (CORE_LC_ALL_MASK = 0x3F). -/
structure LcMask where
  b0 : Bool
  b1 : Bool
  b2 : Bool
  b3 : Bool
  b4 : Bool
  b5 : Bool
  deriving DecidableEq, Repr

namespace LcMask

def empty : LcMask := ⟨false, false, false, false, false, false⟩

def all : LcMask := ⟨true, true, true, true, true, true⟩

def union (x y : LcMask) : LcMask :=
  ⟨x.b0 || y.b0, x.b1 || y.b1, x.b2 || y.b2, x.b3 || y.b3, x.b4 || y.b4, x.b5 || y.b5⟩

def toNat (m : LcMask) : Nat :=
  (if m.b0 then 1 else 0) +
  (if m.b1 then 2 else 0) +
  (if m.b2 then 4 else 0) +
  (if m.b3 then 8 else 0) +
  (if m.b4 then 16 else 0) +
  (if m.b5 then 32 else 0)

def popcount (m : LcMask) : Nat :=
  (if m.b0 then 1 else 0) +
  (if m.b1 then 1 else 0) +
  (if m.b2 then 1 else 0) +
  (if m.b3 then 1 else 0) +
  (if m.b4 then 1 else 0) +
  (if m.b5 then 1 else 0)

theorem union_comm (x y : LcMask) : union x y = union y x := by
  cases x; cases y
  simp [union, Bool.or_comm]

theorem union_assoc (x y z : LcMask) : union (union x y) z = union x (union y z) := by
  cases x; cases y; cases z
  simp [union, Bool.or_assoc]

theorem union_empty_left (x : LcMask) : union empty x = x := by
  cases x
  simp [union, empty]

theorem union_empty_right (x : LcMask) : union x empty = x := by
  cases x
  simp [union, empty]

theorem union_idem (x : LcMask) : union x x = x := by
  cases x
  simp [union, Bool.or_self]

theorem toNat_bounded (m : LcMask) : m.toNat ≤ 63 := by
  cases m; simp [toNat]
  split <;> split <;> split <;> split <;> split <;> split <;> omega

theorem popcount_bounded (m : LcMask) : m.popcount ≤ 6 := by
  cases m; simp [popcount]
  split <;> split <;> split <;> split <;> split <;> split <;> omega

theorem toNat_all : all.toNat = 63 := rfl
theorem popcount_all : all.popcount = 6 := rfl

end LcMask

/-- DAG node matching core_dag_node_t. -/
structure DagNode where
  id : Nat
  kind : Nat
  lcMask : LcMask
  isUserFacing : Bool
  isPassthroughCandidate : Bool
  deriving DecidableEq, Repr

/-- A node is collapsible when it is a passthrough candidate and not user-facing. -/
def isCollapsible (n : DagNode) : Bool :=
  n.isPassthroughCandidate && !n.isUserFacing

/-- Aggregate 6-bit lifecycle mask across a node list. -/
def aggLcMask : List DagNode → LcMask
  | [] => LcMask.empty
  | n :: ns => LcMask.union n.lcMask (aggLcMask ns)

/-- Merge residual collapsed lifecycle mask into the first surviving node. -/
def mergeMaskIntoFirst (m : LcMask) : List DagNode → List DagNode
  | [] => []
  | n :: ns => { n with lcMask := LcMask.union m n.lcMask } :: ns

/-- Collect surviving (non-collapsible) nodes along with the union of collapsed masks. -/
def collectSurvivors : List DagNode → List DagNode × LcMask
  | [] => ([], LcMask.empty)
  | n :: ns =>
    let (ks, rem) := collectSurvivors ns
    if isCollapsible n then (ks, LcMask.union n.lcMask rem)
    else (n :: ks, rem)

/-- Quotient DAG node compression: collapses passthrough nodes while preserving lifecycle bits. -/
def quotientDagNodes (nodes : List DagNode) : List DagNode :=
  let (ks, rem) := collectSurvivors nodes
  mergeMaskIntoFirst rem ks

theorem mergeMaskIntoFirst_length (m : LcMask) (nodes : List DagNode) :
    (mergeMaskIntoFirst m nodes).length = nodes.length := by
  cases nodes <;> rfl

theorem collectSurvivors_length_le (nodes : List DagNode) :
    (collectSurvivors nodes).1.length ≤ nodes.length := by
  induction nodes with
  | nil => simp [collectSurvivors]
  | cons n ns ih =>
    dsimp [collectSurvivors]
    cases h : isCollapsible n <;> simp
    · omega
    · exact Nat.le_succ_of_le ih

/-- Quotient compression invariant: quotient_nodes <= raw_nodes unconditionally. -/
theorem quotientNodes_le_rawNodes (nodes : List DagNode) :
    (quotientDagNodes nodes).length ≤ nodes.length := by
  dsimp [quotientDagNodes]
  rw [mergeMaskIntoFirst_length]
  exact collectSurvivors_length_le nodes

/-- Passthrough collapsed count conservation: quotient + collapsed = raw_nodes. -/
theorem quotient_collapsed_sum (nodes : List DagNode) :
    let q := (quotientDagNodes nodes).length
    let collapsed := nodes.length - q
    q + collapsed = nodes.length := by
  have h := quotientNodes_le_rawNodes nodes
  dsimp
  omega

theorem collectSurvivors_mask_invariant (nodes : List DagNode) :
    let (ks, rem) := collectSurvivors nodes
    LcMask.union rem (aggLcMask ks) = aggLcMask nodes := by
  induction nodes with
  | nil =>
    simp [collectSurvivors, aggLcMask, LcMask.union_empty_left]
  | cons n ns ih =>
    dsimp [collectSurvivors]
    by_cases hc : isCollapsible n
    · simp only [hc, ↓reduceIte, aggLcMask]
      rw [← ih, LcMask.union_assoc]
    · simp only [hc, Bool.false_eq_true, ↓reduceIte, aggLcMask]
      rw [← ih, ← LcMask.union_assoc, LcMask.union_comm _ n.lcMask, LcMask.union_assoc]

theorem mergeMaskIntoFirst_mask (m : LcMask) (n : DagNode) (ns : List DagNode) :
    aggLcMask (mergeMaskIntoFirst m (n :: ns)) = LcMask.union m (aggLcMask (n :: ns)) := by
  dsimp [mergeMaskIntoFirst, aggLcMask]
  rw [LcMask.union_assoc]

/-- Whenever at least one non-collapsible anchor exists, quotient compression preserves the
    exact 6-bit lifecycle mask and lifecycle popcount. -/
theorem quotient_preserves_lifecycle_mask (nodes : List DagNode)
    (hsurv : (collectSurvivors nodes).1 ≠ []) :
    aggLcMask (quotientDagNodes nodes) = aggLcMask nodes ∧
    (aggLcMask (quotientDagNodes nodes)).popcount = (aggLcMask nodes).popcount := by
  have hinv := collectSurvivors_mask_invariant nodes
  dsimp [quotientDagNodes] at *
  cases hcs : collectSurvivors nodes with
  | mk ks rem =>
    rw [hcs] at hsurv hinv
    cases ks with
    | nil => contradiction
    | cons k ks' =>
      dsimp at hinv ⊢
      rw [mergeMaskIntoFirst_mask, hinv]
      exact ⟨rfl, rfl⟩

/-- FLWA 40B header + 16B record wire size bound for bounded DAGs (<= 64 nodes, <= 256 edges). -/
def flwaWireBytes (recCount : Nat) : Nat :=
  40 + recCount * 16

theorem flwa_dag_wire_bounded (nodeCount edgeCount : Nat)
    (hn : nodeCount ≤ 64) (he : edgeCount ≤ 256) :
    flwaWireBytes (1 + nodeCount + edgeCount) ≤ 5176 := by
  dsimp [flwaWireBytes]
  omega

/- ============================================================================
   Pillar 4: Atomic Double-Entry WAL Conservation & Compensating Rollback
   ============================================================================ -/

def walMaxAccounts : Nat := 64
def walMaxEntries : Nat := 256

inductive WalStatus
  | ok
  | errBadAccount
  | errSameAccount
  | errZeroAmount
  | errInsufficientFunds
  | errWalFull
  | errBadTxId
  | errAlreadyRolledBack
  | errBadFeeBps
  deriving DecidableEq, Repr

structure Tx where
  fromAcct : Nat
  toAcct   : Nat
  feeAcct  : Nat
  feeBps   : Nat
  amount   : Nat
  deriving DecidableEq, Repr

/-- Integer basis-point fee matching core_divmod_u64(amount * fee_bps, 10000). -/
def computeFee (amount feeBps : Nat) : Nat :=
  (amount * feeBps) / 10000

def computeNet (amount feeBps : Nat) : Nat :=
  amount - computeFee amount feeBps

theorem computeFee_le_amount (amount feeBps : Nat) (h : feeBps ≤ 10000) :
    computeFee amount feeBps ≤ amount := by
  dsimp [computeFee]
  have hmul : amount * feeBps ≤ amount * 10000 := Nat.mul_le_mul_left amount h
  have hdiv := Nat.div_le_div_right hmul (c := 10000)
  have hsimp : (amount * 10000) / 10000 = amount := Nat.mul_div_cancel amount (by decide)
  omega

theorem computeFee_add_net (amount feeBps : Nat) (h : feeBps ≤ 10000) :
    computeFee amount feeBps + computeNet amount feeBps = amount := by
  have hle := computeFee_le_amount amount feeBps h
  dsimp [computeNet]
  omega

/-- Balance-map sum over accounts 0 .. n-1. -/
def sumRange (b : Nat → Nat) : Nat → Nat
  | 0     => 0
  | n + 1 => sumRange b n + b n

def addBal (b : Nat → Nat) (idx delta : Nat) : Nat → Nat :=
  fun k => if k = idx then b k + delta else b k

def subBal (b : Nat → Nat) (idx delta : Nat) : Nat → Nat :=
  fun k => if k = idx then b k - delta else b k

theorem sumRange_addBal_out (b : Nat → Nat) (idx delta n : Nat) (hout : n ≤ idx) :
    sumRange (addBal b idx delta) n = sumRange b n := by
  induction n with
  | zero => rfl
  | succ k ih =>
    have hk : k ≤ idx := by omega
    have hne : k ≠ idx := by omega
    dsimp [sumRange, addBal]
    rw [ih hk]
    simp [hne]

theorem sumRange_addBal_in (b : Nat → Nat) (idx delta n : Nat) (hin : idx < n) :
    sumRange (addBal b idx delta) n = sumRange b n + delta := by
  induction n with
  | zero => omega
  | succ k ih =>
    dsimp [sumRange]
    by_cases hEq : k = idx
    · subst hEq
      have hout := sumRange_addBal_out b k delta k (Nat.le_refl k)
      dsimp [addBal]
      simp [hout]
      omega
    · have hin' : idx < k := by omega
      rw [ih hin']
      dsimp [addBal]
      simp [hEq]
      omega

theorem sumRange_subBal_out (b : Nat → Nat) (idx delta n : Nat) (hout : n ≤ idx) :
    sumRange (subBal b idx delta) n = sumRange b n := by
  induction n with
  | zero => rfl
  | succ k ih =>
    have hk : k ≤ idx := by omega
    have hne : k ≠ idx := by omega
    dsimp [sumRange, subBal]
    rw [ih hk]
    simp [hne]

theorem le_sumRange (b : Nat → Nat) (idx k : Nat) (h : idx < k) :
    b idx ≤ sumRange b k := by
  induction k with
  | zero => omega
  | succ m ih =>
    dsimp [sumRange]
    by_cases hm : m = idx
    · subst hm; omega
    · have hm' : idx < m := by omega
      have := ih hm'
      omega

theorem sumRange_subBal_in (b : Nat → Nat) (idx delta n : Nat)
    (hin : idx < n) (hle : delta ≤ b idx) :
    sumRange (subBal b idx delta) n = sumRange b n - delta := by
  induction n with
  | zero => omega
  | succ k ih =>
    dsimp [sumRange]
    by_cases hEq : k = idx
    · subst hEq
      have hout := sumRange_subBal_out b k delta k (Nat.le_refl k)
      dsimp [subBal]
      simp [hout]
      omega
    · have hin' : idx < k := by omega
      have hge : delta ≤ sumRange b k := Nat.le_trans hle (le_sumRange b idx k hin')
      rw [ih hin']
      dsimp [subBal]
      simp [hEq]
      omega

theorem subBal_addBal_cancel (b : Nat → Nat) (idx delta : Nat) :
    subBal (addBal b idx delta) idx delta = b := by
  funext k
  dsimp [subBal, addBal]
  by_cases h : k = idx
  · simp [h]
  · simp [h]

theorem addBal_subBal_cancel (b : Nat → Nat) (idx delta : Nat) (hle : delta ≤ b idx) :
    addBal (subBal b idx delta) idx delta = b := by
  funext k
  dsimp [addBal, subBal]
  by_cases h : k = idx
  · subst h; simp; omega
  · simp [h]

/-- Atomic forward balance transition: debit fromAcct by gross, credit toAcct net, feeAcct fee. -/
def applyBalances (b : Nat → Nat) (tx : Tx) : Nat → Nat :=
  let fee := computeFee tx.amount tx.feeBps
  let net := computeNet tx.amount tx.feeBps
  addBal (addBal (subBal b tx.fromAcct tx.amount) tx.toAcct net) tx.feeAcct fee

/-- Exact compensating rollback transition in reverse step order. -/
def rollbackBalances (b : Nat → Nat) (tx : Tx) : Nat → Nat :=
  let fee := computeFee tx.amount tx.feeBps
  let net := computeNet tx.amount tx.feeBps
  addBal (subBal (subBal b tx.feeAcct fee) tx.toAcct net) tx.fromAcct tx.amount

theorem applyBalances_conserves_supply (b : Nat → Nat) (n : Nat) (tx : Tx)
    (hfrom : tx.fromAcct < n) (hto : tx.toAcct < n) (hfee : tx.feeAcct < n)
    (hbps : tx.feeBps ≤ 10000) (hbal : tx.amount ≤ b tx.fromAcct) :
    sumRange (applyBalances b tx) n = sumRange b n := by
  dsimp [applyBalances]
  rw [sumRange_addBal_in _ tx.feeAcct _ n hfee]
  rw [sumRange_addBal_in _ tx.toAcct _ n hto]
  rw [sumRange_subBal_in b tx.fromAcct tx.amount n hfrom hbal]
  have hge : tx.amount ≤ sumRange b n := by
    clear hto hfee hbps
    induction n with
    | zero => omega
    | succ k ih =>
      dsimp [sumRange]
      by_cases hk : k = tx.fromAcct
      · subst hk; omega
      · have h' : tx.fromAcct < k := by omega
        have := ih h'
        omega
  have hsplit := computeFee_add_net tx.amount tx.feeBps hbps
  omega

/-- Compensating rollback invertibility on balances (even when feeAcct aliases fromAcct or toAcct). -/
theorem rollbackBalances_after_apply (b : Nat → Nat) (tx : Tx) (hbal : tx.amount ≤ b tx.fromAcct) :
    rollbackBalances (applyBalances b tx) tx = b := by
  dsimp [rollbackBalances, applyBalances]
  rw [subBal_addBal_cancel]
  rw [subBal_addBal_cancel]
  rw [addBal_subBal_cancel b tx.fromAcct tx.amount hbal]

theorem rollbackBalances_conserves_supply (b : Nat → Nat) (n : Nat) (tx : Tx)
    (_hfrom : tx.fromAcct < n) (_hto : tx.toAcct < n) (_hfee : tx.feeAcct < n)
    (_hbps : tx.feeBps ≤ 10000) (hbal : tx.amount ≤ b tx.fromAcct) :
    sumRange (rollbackBalances (applyBalances b tx) tx) n = sumRange b n := by
  rw [rollbackBalances_after_apply b tx hbal]

/-- WAL entry matching core_wal_entry_t. -/
structure WalEntry where
  seq        : Nat
  op         : Nat  -- 1 = commit, 2 = rollback
  targetSeq  : Nat
  fromAcct   : Nat
  toAcct     : Nat
  feeAcct    : Nat
  rolledBack : Bool
  feeBps     : Nat
  amount     : Nat
  deriving DecidableEq, Repr

/-- Bounded WAL ledger state matching core_wal_ledger_t. -/
structure WalLedger where
  accountCount : Nat
  balances     : Nat → Nat
  totalSupply  : Nat
  nextSeq      : Nat
  entries      : List WalEntry

def walInit (accountCount : Nat) (initBalances : Nat → Nat) : WalLedger :=
  { accountCount := accountCount
    balances := initBalances
    totalSupply := sumRange initBalances accountCount
    nextSeq := 1
    entries := [] }

theorem walInit_conserves_supply (accountCount : Nat) (initBalances : Nat → Nat) :
    sumRange (walInit accountCount initBalances).balances (walInit accountCount initBalances).accountCount =
    (walInit accountCount initBalances).totalSupply := rfl

def guardTx (s : WalLedger) (tx : Tx) : WalStatus :=
  if s.entries.length ≥ walMaxEntries then WalStatus.errWalFull
  else if tx.fromAcct ≥ s.accountCount ∨ tx.toAcct ≥ s.accountCount ∨ tx.feeAcct ≥ s.accountCount then
    WalStatus.errBadAccount
  else if tx.fromAcct = tx.toAcct then WalStatus.errSameAccount
  else if tx.amount = 0 then WalStatus.errZeroAmount
  else if tx.feeBps > 10000 then WalStatus.errBadFeeBps
  else if s.balances tx.fromAcct < tx.amount then WalStatus.errInsufficientFunds
  else WalStatus.ok

def commitTx (s : WalLedger) (tx : Tx) : WalStatus × WalLedger :=
  match guardTx s tx with
  | WalStatus.ok =>
    let b' := applyBalances s.balances tx
    let e : WalEntry :=
      { seq := s.nextSeq
        op := 1
        targetSeq := 0
        fromAcct := tx.fromAcct
        toAcct := tx.toAcct
        feeAcct := tx.feeAcct
        rolledBack := false
        feeBps := tx.feeBps
        amount := tx.amount }
    (WalStatus.ok,
      { s with
        balances := b'
        nextSeq := s.nextSeq + 1
        entries := s.entries ++ [e] })
  | st => (st, s)

def findEntry : List WalEntry → Nat → Option WalEntry
  | [], _ => none
  | e :: es, seq => if e.seq = seq then some e else findEntry es seq

def markRolledBack : List WalEntry → Nat → List WalEntry
  | [], _ => []
  | e :: es, seq =>
    if e.seq = seq then { e with rolledBack := true } :: es
    else e :: markRolledBack es seq

def entryToTx (e : WalEntry) : Tx :=
  { fromAcct := e.fromAcct
    toAcct := e.toAcct
    feeAcct := e.feeAcct
    feeBps := e.feeBps
    amount := e.amount }

def rollbackTx (s : WalLedger) (targetSeq : Nat) : WalStatus × WalLedger :=
  if s.entries.length ≥ walMaxEntries then (WalStatus.errWalFull, s)
  else
    match findEntry s.entries targetSeq with
    | none => (WalStatus.errBadTxId, s)
    | some e =>
      if e.op ≠ 1 then (WalStatus.errBadTxId, s)
      else if e.rolledBack then (WalStatus.errAlreadyRolledBack, s)
      else
        let tx := entryToTx e
        let b' := rollbackBalances s.balances tx
        let rb : WalEntry :=
          { seq := s.nextSeq
            op := 2
            targetSeq := targetSeq
            fromAcct := e.fromAcct
            toAcct := e.toAcct
            feeAcct := e.feeAcct
            rolledBack := false
            feeBps := e.feeBps
            amount := e.amount }
        (WalStatus.ok,
          { s with
            balances := b'
            nextSeq := s.nextSeq + 1
            entries := markRolledBack s.entries targetSeq ++ [rb] })

theorem guardTx_ok_props (s : WalLedger) (tx : Tx) (hok : guardTx s tx = WalStatus.ok) :
    s.entries.length < walMaxEntries ∧
    tx.fromAcct < s.accountCount ∧
    tx.toAcct < s.accountCount ∧
    tx.feeAcct < s.accountCount ∧
    tx.fromAcct ≠ tx.toAcct ∧
    tx.amount ≠ 0 ∧
    tx.feeBps ≤ 10000 ∧
    tx.amount ≤ s.balances tx.fromAcct := by
  unfold guardTx at hok
  split at hok
  · contradiction
  · split at hok
    · contradiction
    · split at hok
      · contradiction
      · split at hok
        · contradiction
        · split at hok
          · contradiction
          · split at hok
            · contradiction
            · omega

/-- Atomic WAL commit preserves total supply and ledger conservation invariant. -/
theorem commitTx_conserves_supply (s : WalLedger) (tx : Tx)
    (hcons : sumRange s.balances s.accountCount = s.totalSupply) :
    let (st, s') := commitTx s tx
    s'.totalSupply = s.totalSupply ∧
    sumRange s'.balances s'.accountCount = s'.totalSupply ∧
    (st ≠ WalStatus.ok → s' = s) := by
  dsimp [commitTx]
  cases hg : guardTx s tx
  · obtain ⟨_, hfrom, hto, hfee, _, _, hbps, hbal⟩ := guardTx_ok_props s tx hg
    dsimp
    refine ⟨rfl, ?_, fun h => absurd rfl h⟩
    rw [applyBalances_conserves_supply s.balances s.accountCount tx hfrom hto hfee hbps hbal]
    exact hcons
  all_goals exact ⟨rfl, hcons, fun _ => rfl⟩

theorem findEntry_append_self (es : List WalEntry) (e : WalEntry)
    (hfresh : ∀ x ∈ es, x.seq ≠ e.seq) :
    findEntry (es ++ [e]) e.seq = some e := by
  induction es with
  | nil => simp [findEntry]
  | cons x xs ih =>
    dsimp [findEntry]
    have hx : x.seq ≠ e.seq := hfresh x (by simp)
    have hxs : ∀ y ∈ xs, y.seq ≠ e.seq := fun y hy => hfresh y (by simp [hy])
    simp [hx, ih hxs]

theorem markRolledBack_append_self (es : List WalEntry) (e : WalEntry)
    (hfresh : ∀ x ∈ es, x.seq ≠ e.seq) :
    markRolledBack (es ++ [e]) e.seq = es ++ [{ e with rolledBack := true }] := by
  induction es with
  | nil => simp [markRolledBack]
  | cons x xs ih =>
    dsimp [markRolledBack]
    have hx : x.seq ≠ e.seq := hfresh x (by simp)
    have hxs : ∀ y ∈ xs, y.seq ≠ e.seq := fun y hy => hfresh y (by simp [hy])
    simp [hx, ih hxs]

/-- Full state-machine theorem: committing tx then executing compensating rollback
    succeeds (when WAL has capacity), restores exact account balances, and preserves
    total supply. -/
theorem wal_commit_then_rollback_invertible (s : WalLedger) (tx : Tx)
    (hcons : sumRange s.balances s.accountCount = s.totalSupply)
    (hg : guardTx s tx = WalStatus.ok)
    (hcap : s.entries.length + 1 < walMaxEntries)
    (hfresh : ∀ x ∈ s.entries, x.seq ≠ s.nextSeq) :
    let (_, s1) := commitTx s tx
    let (st2, s2) := rollbackTx s1 s.nextSeq
    st2 = WalStatus.ok ∧
    s2.balances = s.balances ∧
    s2.totalSupply = s.totalSupply ∧
    sumRange s2.balances s2.accountCount = s2.totalSupply := by
  obtain ⟨_, _, _, _, _, _, _, hbal⟩ := guardTx_ok_props s tx hg
  dsimp [commitTx]
  rw [hg]
  dsimp [rollbackTx]
  let e1 : WalEntry :=
    { seq := s.nextSeq, op := 1, targetSeq := 0,
      fromAcct := tx.fromAcct, toAcct := tx.toAcct, feeAcct := tx.feeAcct,
      rolledBack := false, feeBps := tx.feeBps, amount := tx.amount }
  have hnotfull1 : ¬ (s.entries ++ [e1]).length ≥ walMaxEntries := by
    simp only [List.length_append, List.length_singleton]; omega
  simp only [e1] at hnotfull1 ⊢
  simp only [hnotfull1, ↓reduceIte]
  have hfind1 := findEntry_append_self s.entries e1 hfresh
  simp only [e1] at hfind1
  rw [hfind1]
  dsimp [entryToTx]
  have hrb : rollbackBalances (applyBalances s.balances tx) tx = s.balances :=
    rollbackBalances_after_apply s.balances tx hbal
  refine ⟨rfl, hrb, rfl, ?_⟩
  rw [hrb]
  exact hcons

theorem findEntry_append_left (es1 es2 : List WalEntry) (seq : Nat)
    (e : WalEntry) (h : findEntry es1 seq = some e) :
    findEntry (es1 ++ es2) seq = some e := by
  induction es1 with
  | nil => simp [findEntry] at h
  | cons x xs ih =>
    dsimp [findEntry] at h ⊢
    by_cases hx : x.seq = seq
    · simp [hx] at h ⊢; exact h
    · simp [hx] at h ⊢; exact ih h

/-- Attempting a second rollback on an already rolled-back entry is rejected and
    leaves balances and total supply untouched. -/
theorem wal_double_rollback_blocked (s : WalLedger) (tx : Tx)
    (hg : guardTx s tx = WalStatus.ok)
    (hcap : s.entries.length + 2 < walMaxEntries)
    (hfresh : ∀ x ∈ s.entries, x.seq ≠ s.nextSeq) :
    let (_, s1) := commitTx s tx
    let (_, s2) := rollbackTx s1 s.nextSeq
    let (st3, s3) := rollbackTx s2 s.nextSeq
    st3 = WalStatus.errAlreadyRolledBack ∧ s3 = s2 := by
  dsimp [commitTx]
  rw [hg]
  dsimp [rollbackTx]
  let e1 : WalEntry :=
    { seq := s.nextSeq, op := 1, targetSeq := 0,
      fromAcct := tx.fromAcct, toAcct := tx.toAcct, feeAcct := tx.feeAcct,
      rolledBack := false, feeBps := tx.feeBps, amount := tx.amount }
  let e1rb : WalEntry := { e1 with rolledBack := true }
  let e2 : WalEntry :=
    { seq := s.nextSeq + 1, op := 2, targetSeq := s.nextSeq,
      fromAcct := tx.fromAcct, toAcct := tx.toAcct, feeAcct := tx.feeAcct,
      rolledBack := false, feeBps := tx.feeBps, amount := tx.amount }
  have hnotfull1 : ¬ (s.entries ++ [e1]).length ≥ walMaxEntries := by
    simp only [List.length_append, List.length_singleton]; omega
  have hfind1 := findEntry_append_self s.entries e1 hfresh
  have hmark := markRolledBack_append_self s.entries e1 hfresh
  have hnotfull2 : ¬ ((s.entries ++ [e1rb]) ++ [e2]).length ≥ walMaxEntries := by
    simp only [List.length_append, List.length_singleton]; omega
  have hfind2_sub : findEntry (s.entries ++ [e1rb]) s.nextSeq = some e1rb :=
    findEntry_append_self s.entries e1rb hfresh
  have hfind2 := findEntry_append_left (s.entries ++ [e1rb]) [e2] s.nextSeq e1rb hfind2_sub
  simp only [e1, e1rb, e2] at hnotfull1 hfind1 hmark hnotfull2 hfind2 ⊢
  simp only [hnotfull1, ↓reduceIte, hfind1, hmark]
  dsimp [rollbackTx]
  simp only [hnotfull2, ↓reduceIte, hfind2]
  exact ⟨rfl, rfl⟩

/-- Any rejected rollback leaves the entire WAL ledger unchanged. -/
theorem rollbackTx_rejected_preserves_state (s : WalLedger) (targetSeq : Nat)
    (hne : (rollbackTx s targetSeq).1 ≠ WalStatus.ok) :
    (rollbackTx s targetSeq).2 = s := by
  dsimp [rollbackTx] at hne ⊢
  by_cases hfull : s.entries.length ≥ walMaxEntries
  · simp [hfull]
  · simp only [hfull, ↓reduceIte] at hne ⊢
    cases hfind : findEntry s.entries targetSeq with
    | none => simp
    | some e =>
      simp only [hfind] at hne ⊢
      by_cases hop : e.op ≠ 1
      · simp [hop]
      · simp only [hop, ↓reduceIte] at hne ⊢
        by_cases hrb : e.rolledBack
        · simp [hrb]
        · simp [hrb] at hne

end Core
