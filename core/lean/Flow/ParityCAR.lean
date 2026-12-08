/-
  Flow.ParityCAR — Boolean-Parity Canonical Anticommutation Relations (CAR)
  =========================================================================
  Domain-free Layer 0 (`core/`) pure Lean 4 (Init-only) formalization of
  Jordan-Wigner signed toggle algebra over `Fin n -> Bool`:
    1. `toggleBit` involution and commutativity on bit-vectors `FockState n`;
    2. `jwParityPrefix` and `jwSign` prefix-parity flip laws;
    3. Pauli exclusion (`pauli_exclusion_annih`, `pauli_exclusion_create`),
       exact CAR anticommutators (`car_annih_anticomm`, `car_create_anticomm`,
       `car_canonical_anticomm`), and occupation idempotence (`fermion_number_idempotent`).
-/

namespace Flow.ParityCAR

abbrev FockState (n : Nat) : Type := Fin n → Bool
abbrev FockVec (n : Nat) : Type := FockState n → Int

def toggleBit {n : Nat} (s : FockState n) (k : Fin n) : FockState n :=
  fun i => if i = k then !s i else s i

def jwParityPrefix {n : Nat} (s : FockState n) : Nat → Int
  | 0 => 1
  | m + 1 =>
    (if h : m < n then (if s ⟨m, h⟩ then (-1 : Int) else 1) else 1) * jwParityPrefix s m

def jwSign {n : Nat} (s : FockState n) (k : Fin n) : Int :=
  jwParityPrefix s k.val

def cAnnih {n : Nat} (k : Fin n) (ψ : FockVec n) : FockVec n :=
  fun s => if s k = true then 0 else jwSign s k * ψ (toggleBit s k)

def cCreate {n : Nat} (k : Fin n) (ψ : FockVec n) : FockVec n :=
  fun s => if s k = false then 0 else jwSign s k * ψ (toggleBit s k)

def numOp {n : Nat} (k : Fin n) (ψ : FockVec n) : FockVec n :=
  cCreate k (cAnnih k ψ)

theorem toggleBit_at {n : Nat} (s : FockState n) (k : Fin n) :
    toggleBit s k k = !s k := by
  simp [toggleBit]

theorem toggleBit_ne {n : Nat} (s : FockState n) {i k : Fin n} (hik : i ≠ k) :
    toggleBit s k i = s i := by
  simp [toggleBit, hik]

theorem toggleBit_self {n : Nat} (s : FockState n) (k : Fin n) :
    toggleBit (toggleBit s k) k = s := by
  funext i
  by_cases hi : i = k
  · simp only [toggleBit, hi, ↓reduceIte, Bool.not_not]
  · simp [toggleBit, hi]

theorem toggleBit_comm {n : Nat} (s : FockState n) (j k : Fin n) :
    toggleBit (toggleBit s j) k = toggleBit (toggleBit s k) j := by
  funext i
  unfold toggleBit
  by_cases hij : i = j <;> by_cases hik : i = k
  · subst hij; subst hik; simp
  · subst hij; simp [hik]
  · subst hik; simp [hij]
  · simp [hij, hik]

theorem jwParityPrefix_sq_one {n : Nat} (s : FockState n) (m : Nat) :
    jwParityPrefix s m * jwParityPrefix s m = 1 := by
  induction m with
  | zero => simp [jwParityPrefix]
  | succ m ih =>
    unfold jwParityPrefix
    by_cases hm : m < n
    · cases hbm : s ⟨m, hm⟩
      · simp [hm, hbm]; exact ih
      · simp [hm, hbm]; grind
    · simp [hm]; exact ih

theorem jwParityPrefix_toggle_ge {n : Nat} (s : FockState n) (k : Fin n) (m : Nat)
    (hm : m ≤ k.val) :
    jwParityPrefix (toggleBit s k) m = jwParityPrefix s m := by
  induction m with
  | zero => simp [jwParityPrefix]
  | succ m ih =>
    have hm1 : m ≤ k.val := by omega
    have hne : ∀ h : m < n, (⟨m, h⟩ : Fin n) ≠ k := by
      intro _ heq
      have hval : m = k.val := congrArg Fin.val heq
      omega
    unfold jwParityPrefix
    by_cases hmn : m < n
    · simp [hmn, toggleBit_ne s (hne hmn), ih hm1]
    · simp [hmn, ih hm1]

theorem jwParityPrefix_toggle_lt {n : Nat} (s : FockState n) (k : Fin n) (m : Nat)
    (hm : k.val < m) :
    jwParityPrefix (toggleBit s k) m = -jwParityPrefix s m := by
  induction m with
  | zero => omega
  | succ m ih =>
    unfold jwParityPrefix
    by_cases hkm : k.val = m
    · have hklt : m < n := by have hkl := k.isLt; omega
      have hidx : (⟨m, hklt⟩ : Fin n) = k := Fin.ext hkm.symm
      have hpre : jwParityPrefix (toggleBit s k) m = jwParityPrefix s m :=
        jwParityPrefix_toggle_ge s k m (by omega)
      simp only [hklt, ↓reduceDIte, hidx, toggleBit_at, hpre]
      cases s k <;> simp <;> grind
    · have hltm : k.val < m := by omega
      have hne : ∀ h : m < n, (⟨m, h⟩ : Fin n) ≠ k := by
        intro _ heq
        exact hkm (congrArg Fin.val heq).symm
      by_cases hmn : m < n
      · simp only [hmn, ↓reduceDIte, toggleBit_ne s (hne hmn), ih hltm]
        cases s ⟨m, hmn⟩ <;> simp <;> grind
      · simp [hmn, ih hltm]

theorem jwSign_sq_one {n : Nat} (s : FockState n) (k : Fin n) :
    jwSign s k * jwSign s k = 1 :=
  jwParityPrefix_sq_one s k.val

theorem jwSign_toggle_self {n : Nat} (s : FockState n) (k : Fin n) :
    jwSign (toggleBit s k) k = jwSign s k :=
  jwParityPrefix_toggle_ge s k k.val (Nat.le_refl k.val)

theorem jwSign_toggle_lt {n : Nat} (s : FockState n) {j k : Fin n} (hjk : j.val < k.val) :
    jwSign (toggleBit s j) k = -jwSign s k :=
  jwParityPrefix_toggle_lt s j k.val hjk

theorem jwSign_toggle_gt {n : Nat} (s : FockState n) {j k : Fin n} (hjk : k.val < j.val) :
    jwSign (toggleBit s j) k = jwSign s k :=
  jwParityPrefix_toggle_ge s j k.val (Nat.le_of_lt hjk)

theorem pauli_exclusion_annih {n : Nat} (k : Fin n) (ψ : FockVec n) (s : FockState n) :
    cAnnih k (cAnnih k ψ) s = 0 := by
  unfold cAnnih
  cases hsk : s k
  · simp [hsk, toggleBit_at]
  · simp

theorem pauli_exclusion_create {n : Nat} (k : Fin n) (ψ : FockVec n) (s : FockState n) :
    cCreate k (cCreate k ψ) s = 0 := by
  unfold cCreate
  cases hsk : s k
  · simp
  · simp [hsk, toggleBit_at]

theorem car_annih_anticomm {n : Nat} (j k : Fin n) (ψ : FockVec n) (s : FockState n) :
    cAnnih j (cAnnih k ψ) s + cAnnih k (cAnnih j ψ) s = 0 := by
  by_cases hjk : j = k
  · subst hjk
    rw [pauli_exclusion_annih]
    omega
  · have hlt_or_gt : j.val < k.val ∨ k.val < j.val := by
      rcases Nat.lt_trichotomy j.val k.val with h1 | h2 | h3
      · exact Or.inl h1
      · exact absurd (Fin.ext h2) hjk
      · exact Or.inr h3
    unfold cAnnih
    have hj_at_k : toggleBit s k j = s j := toggleBit_ne s hjk
    have hk_at_j : toggleBit s j k = s k := toggleBit_ne s (fun h => hjk h.symm)
    cases hsj : s j <;> cases hsk : s k
    · rcases hlt_or_gt with hlt | hgt
      · have hs1 := jwSign_toggle_lt s hlt
        have hs2 := jwSign_toggle_gt s hlt
        simp [hsj, hsk, hj_at_k, hk_at_j, hs1, hs2, toggleBit_comm s j k]
        grind
      · have hs1 := jwSign_toggle_gt s hgt
        have hs2 := jwSign_toggle_lt s hgt
        simp [hsj, hsk, hj_at_k, hk_at_j, hs1, hs2, toggleBit_comm s j k]
        grind
    · simp [hsk, hk_at_j]
    · simp [hsj, hj_at_k]
    · simp

theorem car_create_anticomm {n : Nat} (j k : Fin n) (ψ : FockVec n) (s : FockState n) :
    cCreate j (cCreate k ψ) s + cCreate k (cCreate j ψ) s = 0 := by
  by_cases hjk : j = k
  · subst hjk
    rw [pauli_exclusion_create]
    omega
  · have hlt_or_gt : j.val < k.val ∨ k.val < j.val := by
      rcases Nat.lt_trichotomy j.val k.val with h1 | h2 | h3
      · exact Or.inl h1
      · exact absurd (Fin.ext h2) hjk
      · exact Or.inr h3
    unfold cCreate
    have hj_at_k : toggleBit s k j = s j := toggleBit_ne s hjk
    have hk_at_j : toggleBit s j k = s k := toggleBit_ne s (fun h => hjk h.symm)
    cases hsj : s j <;> cases hsk : s k
    · simp
    · simp [hsj, hj_at_k]
    · simp [hsk, hk_at_j]
    · rcases hlt_or_gt with hlt | hgt
      · have hs1 := jwSign_toggle_lt s hlt
        have hs2 := jwSign_toggle_gt s hlt
        simp [hsj, hsk, hj_at_k, hk_at_j, hs1, hs2, toggleBit_comm s j k]
        grind
      · have hs1 := jwSign_toggle_gt s hgt
        have hs2 := jwSign_toggle_lt s hgt
        simp [hsj, hsk, hj_at_k, hk_at_j, hs1, hs2, toggleBit_comm s j k]
        grind

theorem car_canonical_anticomm {n : Nat} (j k : Fin n) (ψ : FockVec n) (s : FockState n) :
    cAnnih j (cCreate k ψ) s + cCreate k (cAnnih j ψ) s = if j = k then ψ s else 0 := by
  by_cases hjk : j = k
  · subst hjk
    unfold cAnnih cCreate
    cases hsj : s j
    · simp [hsj, toggleBit_at, toggleBit_self, jwSign_toggle_self]
      have hsq : jwSign s j * jwSign s j = 1 := jwSign_sq_one s j
      grind
    · simp [hsj, toggleBit_at, toggleBit_self, jwSign_toggle_self]
      have hsq : jwSign s j * jwSign s j = 1 := jwSign_sq_one s j
      grind
  · have hlt_or_gt : j.val < k.val ∨ k.val < j.val := by
      rcases Nat.lt_trichotomy j.val k.val with h1 | h2 | h3
      · exact Or.inl h1
      · exact absurd (Fin.ext h2) hjk
      · exact Or.inr h3
    unfold cAnnih cCreate
    dsimp only
    have hj_at_k : toggleBit s k j = s j := toggleBit_ne s hjk
    have hk_at_j : toggleBit s j k = s k := toggleBit_ne s (fun h => hjk h.symm)
    cases hsj : s j <;> cases hsk : s k
    · simp [hjk, hk_at_j, hsk]
    · rw [hj_at_k, hk_at_j]
      simp only [hsj, hsk, ↓reduceIte, Bool.false_eq_true, Bool.true_eq_false]
      rcases hlt_or_gt with hlt | hgt
      · rw [jwSign_toggle_lt s hlt, jwSign_toggle_gt s hlt, toggleBit_comm s j k]
        simp [hjk]; grind
      · rw [jwSign_toggle_gt s hgt, jwSign_toggle_lt s hgt, toggleBit_comm s j k]
        simp [hjk]; grind
    · simp [hjk]
    · simp [hjk, hj_at_k, hsj]

theorem fermion_number_idempotent {n : Nat} (k : Fin n) (ψ : FockVec n) (s : FockState n) :
    numOp k (numOp k ψ) s = numOp k ψ s := by
  unfold numOp cCreate cAnnih
  cases hsk : s k
  · simp
  · simp only [hsk, toggleBit_at, toggleBit_self, jwSign_toggle_self]
    simp only [Bool.false_eq_true, ↓reduceIte, Bool.not_true]
    have hsq : jwSign s k * jwSign s k = 1 := jwSign_sq_one s k
    grind

end Flow.ParityCAR
