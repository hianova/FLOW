/-
  Flow.FiniteSum — Canonical `Fin N` Summation, Cyclic Indexing & Fubini Algebra
  ===============================================================================
  Domain-free Layer 0 (`core/`) foundational summation algebra:
    1. Exact integer helpers (`absInt`, `absInt_nonneg`, `int_sq_nonneg`)
    2. Prefix-indexed `sumFin N f := sumPrefix f N` (linear, Fubini swap, single-hit, shift invariance)
    3. Cyclic index arithmetic (`nextIdx`, `prevIdx`, telescoping conservation).
-/
import Flow.Core

namespace Flow.FiniteSum

def absInt (x : Int) : Int :=
  if x < 0 then -x else x

theorem absInt_nonneg (x : Int) : 0 ≤ absInt x := by
  unfold absInt
  split <;> omega

theorem int_sq_nonneg (x : Int) : 0 ≤ x * x := by
  by_cases hx : 0 ≤ x
  · exact Int.mul_nonneg hx hx
  · have hnx : 0 ≤ -x := by omega
    have hsq : (-x) * (-x) = x * x := Int.neg_mul_neg x x
    rw [← hsq]
    exact Int.mul_nonneg hnx hnx

def nextIdx {L : Nat} (hL : 0 < L) (i : Fin L) : Fin L :=
  ⟨(i.val + 1) % L, Nat.mod_lt _ hL⟩

def prevIdx {L : Nat} (hL : 0 < L) (i : Fin L) : Fin L :=
  ⟨(i.val + L - 1) % L, Nat.mod_lt _ hL⟩

theorem nextIdx_prevIdx {L : Nat} (hL : 0 < L) (i : Fin L) :
    nextIdx hL (prevIdx hL i) = i := by
  ext
  simp only [nextIdx, prevIdx]
  have hi : i.val < L := i.isLt
  have heq : (i.val + L - 1) % L + 1 = (i.val + (L - 1)) % L + 1 := by
    congr 2; omega
  rw [heq, Nat.mod_add_mod]
  have hsum : i.val + (L - 1) + 1 = i.val + L := by omega
  rw [hsum, Nat.add_mod_right, Nat.mod_eq_of_lt hi]

theorem prevIdx_nextIdx {L : Nat} (hL : 0 < L) (i : Fin L) :
    prevIdx hL (nextIdx hL i) = i := by
  ext
  simp only [prevIdx, nextIdx]
  have hi : i.val < L := i.isLt
  have heq : (i.val + 1) % L + L - 1 = (i.val + 1) % L + (L - 1) := by omega
  rw [heq, Nat.mod_add_mod]
  have hsum : i.val + 1 + (L - 1) = i.val + L := by omega
  rw [hsum, Nat.add_mod_right, Nat.mod_eq_of_lt hi]

def sumPrefix {N : Nat} (f : Fin N → Int) : Nat → Int
  | 0 => 0
  | k + 1 => sumPrefix f k + if h : k < N then f ⟨k, h⟩ else 0

def sumFin (N : Nat) (f : Fin N → Int) : Int :=
  sumPrefix f N

theorem sumPrefix_congr {N : Nat} {f g : Fin N → Int} (h : ∀ i, f i = g i) (k : Nat) :
    sumPrefix f k = sumPrefix g k := by
  induction k with
  | zero => simp [sumPrefix]
  | succ k ih =>
    simp only [sumPrefix, ih]
    split
    · rw [h]
    · rfl

theorem sumFin_congr {N : Nat} {f g : Fin N → Int} (h : ∀ i, f i = g i) :
    sumFin N f = sumFin N g :=
  sumPrefix_congr h N

theorem sumPrefix_zero {N : Nat} (k : Nat) :
    sumPrefix (fun _ : Fin N => (0 : Int)) k = 0 := by
  induction k with
  | zero => simp [sumPrefix]
  | succ k ih =>
    simp only [sumPrefix, ih]
    split <;> simp

theorem sumFin_zero (N : Nat) :
    sumFin N (fun _ => (0 : Int)) = 0 :=
  sumPrefix_zero N

theorem sumPrefix_add {N : Nat} (f g : Fin N → Int) (k : Nat) :
    sumPrefix (fun i => f i + g i) k = sumPrefix f k + sumPrefix g k := by
  induction k with
  | zero => simp [sumPrefix]
  | succ k ih =>
    simp only [sumPrefix, ih]
    split <;> omega

theorem sumFin_add (N : Nat) (f g : Fin N → Int) :
    sumFin N (fun i => f i + g i) = sumFin N f + sumFin N g :=
  sumPrefix_add f g N

theorem sumPrefix_sub {N : Nat} (f g : Fin N → Int) (k : Nat) :
    sumPrefix (fun i => f i - g i) k = sumPrefix f k - sumPrefix g k := by
  induction k with
  | zero => simp [sumPrefix]
  | succ k ih =>
    simp only [sumPrefix, ih]
    split <;> omega

theorem sumFin_sub (N : Nat) (f g : Fin N → Int) :
    sumFin N (fun i => f i - g i) = sumFin N f - sumFin N g :=
  sumPrefix_sub f g N

theorem sumPrefix_neg {N : Nat} (f : Fin N → Int) (k : Nat) :
    sumPrefix (fun i => -(f i)) k = -sumPrefix f k := by
  induction k with
  | zero => simp [sumPrefix]
  | succ k ih =>
    simp only [sumPrefix, ih]
    split <;> omega

theorem sumFin_neg (N : Nat) (f : Fin N → Int) :
    sumFin N (fun i => -(f i)) = -sumFin N f :=
  sumPrefix_neg f N

theorem sumPrefix_const {N : Nat} (c : Int) (k : Nat) (hk : k ≤ N) :
    sumPrefix (fun _ : Fin N => c) k = (k : Int) * c := by
  induction k with
  | zero => simp [sumPrefix]
  | succ k ih =>
    have hkN : k < N := hk
    have hkLe : k ≤ N := Nat.le_of_lt hkN
    simp only [sumPrefix, hkN, ↓reduceDIte, ih hkLe]
    have hnat : ((k + 1 : Nat) : Int) = (k : Int) + 1 := by omega
    rw [hnat, Int.add_mul, Int.one_mul]

theorem sumFin_const (N : Nat) (c : Int) :
    sumFin N (fun _ => c) = (N : Int) * c :=
  sumPrefix_const c N (Nat.le_refl N)

theorem sumPrefix_mul_left {N : Nat} (c : Int) (f : Fin N → Int) (k : Nat) :
    sumPrefix (fun i => c * f i) k = c * sumPrefix f k := by
  induction k with
  | zero => simp [sumPrefix]
  | succ k ih =>
    simp only [sumPrefix, ih]
    split
    · rw [Int.mul_add]
    · simp

theorem sumFin_mul_left (N : Nat) (c : Int) (f : Fin N → Int) :
    sumFin N (fun i => c * f i) = c * sumFin N f :=
  sumPrefix_mul_left c f N

theorem sumPrefix_mul_right {N : Nat} (f : Fin N → Int) (c : Int) (k : Nat) :
    sumPrefix (fun i => f i * c) k = sumPrefix f k * c := by
  induction k with
  | zero => simp [sumPrefix]
  | succ k ih =>
    simp only [sumPrefix, ih]
    split
    · rw [Int.add_mul]
    · simp

theorem sumFin_mul_right (N : Nat) (f : Fin N → Int) (c : Int) :
    sumFin N (fun i => f i * c) = sumFin N f * c :=
  sumPrefix_mul_right f c N

theorem sumPrefix_nonneg {N : Nat} (f : Fin N → Int) (hf : ∀ i, 0 ≤ f i) (k : Nat) :
    0 ≤ sumPrefix f k := by
  induction k with
  | zero => simp [sumPrefix]
  | succ k ih =>
    simp only [sumPrefix]
    split
    · exact Int.add_nonneg ih (hf _)
    · exact Int.add_nonneg ih (Int.le_refl 0)

theorem sumFin_nonneg (N : Nat) (f : Fin N → Int) (hf : ∀ i, 0 ≤ f i) :
    0 ≤ sumFin N f :=
  sumPrefix_nonneg f hf N

theorem sumFin_le_sumFin (N : Nat) (f g : Fin N → Int) (h : ∀ i, f i ≤ g i) :
    sumFin N f ≤ sumFin N g := by
  have hd : 0 ≤ sumFin N (fun i => g i - f i) :=
    sumFin_nonneg N _ (fun i => by have := h i; omega)
  rw [sumFin_sub] at hd
  omega

private theorem nextIdx_mk_lt {N : Nat} (hN : 0 < N) {k : Nat}
    (hk : k < N) (hk1 : k + 1 < N) :
    nextIdx hN ⟨k, hk⟩ = ⟨k + 1, hk1⟩ := by
  ext
  simp only [nextIdx]
  exact Nat.mod_eq_of_lt hk1

private theorem sumPrefix_shift_aux {N : Nat} (hN : 0 < N) (f : Fin N → Int) :
    ∀ k : Nat, k < N →
      sumPrefix (fun i => f (nextIdx hN i)) k = sumPrefix f (k + 1) - f ⟨0, hN⟩
  | 0, _ => by
    simp only [sumPrefix, hN, ↓reduceDIte]
    omega
  | k + 1, hk => by
    have hkPrev : k < N := Nat.lt_trans (Nat.lt_succ_self k) hk
    have ih := sumPrefix_shift_aux hN f k hkPrev
    have hnext : nextIdx hN ⟨k, hkPrev⟩ = ⟨k + 1, hk⟩ := nextIdx_mk_lt hN hkPrev hk
    calc sumPrefix (fun i => f (nextIdx hN i)) (k + 1)
        = sumPrefix (fun i => f (nextIdx hN i)) k + f (nextIdx hN ⟨k, hkPrev⟩) := by
          simp only [sumPrefix, hkPrev, ↓reduceDIte]
      _ = (sumPrefix f (k + 1) - f ⟨0, hN⟩) + f ⟨k + 1, hk⟩ := by
          rw [ih, hnext]
      _ = sumPrefix f (k + 2) - f ⟨0, hN⟩ := by
          simp only [sumPrefix, hk, ↓reduceDIte]
          omega

theorem sumFin_shift_next {N : Nat} (hN : 0 < N) (f : Fin N → Int) :
    sumFin N (fun i => f (nextIdx hN i)) = sumFin N f := by
  unfold sumFin
  have hlast : N - 1 < N := Nat.sub_lt hN Nat.zero_lt_one
  have heqN : N = (N - 1) + 1 := by omega
  have hwrap : nextIdx hN ⟨N - 1, hlast⟩ = ⟨0, hN⟩ := by
    ext
    simp only [nextIdx]
    have hsum : (N - 1) + 1 = N := by omega
    rw [hsum, Nat.mod_self]
  calc sumPrefix (fun i => f (nextIdx hN i)) N
      = sumPrefix (fun i => f (nextIdx hN i)) ((N - 1) + 1) := by rw [← heqN]
    _ = sumPrefix (fun i => f (nextIdx hN i)) (N - 1) + f (nextIdx hN ⟨N - 1, hlast⟩) := by
        simp only [sumPrefix, hlast, ↓reduceDIte]
    _ = (sumPrefix f ((N - 1) + 1) - f ⟨0, hN⟩) + f ⟨0, hN⟩ := by
        rw [sumPrefix_shift_aux hN f (N - 1) hlast, hwrap]
    _ = sumPrefix f N := by
        rw [← heqN]
        omega

theorem sumFin_telescoping {N : Nat} (hN : 0 < N) (g : Fin N → Int) :
    sumFin N (fun i => g (nextIdx hN i) - g i) = 0 := by
  rw [sumFin_sub, sumFin_shift_next]
  omega

private theorem sumPrefix_single_hit {N : Nat} (idx : Fin N) (v : Int) (k : Nat) (hk : k ≤ N) :
    sumPrefix (fun i : Fin N => if i = idx then v else 0) k =
      if idx.val < k then v else 0 := by
  induction k with
  | zero =>
    simp [sumPrefix]
  | succ k ih =>
    have hkN : k < N := hk
    have hkLe : k ≤ N := Nat.le_of_lt hkN
    simp only [sumPrefix, hkN, ↓reduceDIte, ih hkLe]
    by_cases hlt : idx.val < k
    · have hlt1 : idx.val < k + 1 := by omega
      have hne : (⟨k, hkN⟩ : Fin N) ≠ idx := by
        intro heq
        have hv := congrArg Fin.val heq
        dsimp at hv
        omega
      simp [hlt, hlt1, hne]
    · by_cases heqv : idx.val = k
      · have hlt1 : idx.val < k + 1 := by omega
        have heq : (⟨k, hkN⟩ : Fin N) = idx := by
          ext; exact heqv.symm
        simp [hlt, hlt1, heq]
      · have hlt1 : ¬(idx.val < k + 1) := by omega
        have hne : (⟨k, hkN⟩ : Fin N) ≠ idx := by
          intro heq
          have hv := congrArg Fin.val heq
          dsimp at hv
          omega
        simp [hlt, hlt1, hne]

theorem sumFin_single_hit {N : Nat} (idx : Fin N) (v : Int) :
    sumFin N (fun i : Fin N => if i = idx then v else 0) = v := by
  unfold sumFin
  rw [sumPrefix_single_hit idx v N (Nat.le_refl N)]
  simp [idx.isLt]

theorem sumPrefix_swap_gen {A B : Nat} (g : Fin A → Fin B → Int) (ka kb : Nat) :
    sumPrefix (fun a => sumPrefix (fun b => g a b) kb) ka =
      sumPrefix (fun b => sumPrefix (fun a => g a b) ka) kb := by
  induction ka with
  | zero =>
    simp only [sumPrefix]
    exact (sumPrefix_zero kb).symm
  | succ ka ih =>
    have hsplit :
        (fun b : Fin B => sumPrefix (fun a : Fin A => g a b) (ka + 1)) =
        (fun b : Fin B => sumPrefix (fun a : Fin A => g a b) ka +
            if ha : ka < A then g ⟨ka, ha⟩ b else 0) := by
      funext b
      simp only [sumPrefix]
    rw [hsplit, sumPrefix_add]
    simp only [sumPrefix]
    rw [ih]
    congr 1
    split
    · rfl
    · exact (sumPrefix_zero kb).symm

theorem sumFin_swap {m n : Nat} (f : Fin m → Fin n → Int) :
    sumFin m (fun i => sumFin n (fun j => f i j)) =
      sumFin n (fun j => sumFin m (fun i => f i j)) :=
  sumPrefix_swap_gen f m n

theorem sumFin_swap_gen (A B : Nat) (g : Fin A → Fin B → Int) :
    sumFin A (fun a => sumFin B (fun b => g a b)) =
      sumFin B (fun b => sumFin A (fun a => g a b)) :=
  sumPrefix_swap_gen g A B

private theorem sumFin_bilinear_sq (N : Nat) (a x y : Fin N → Int) (A B : Int) :
    sumFin N (fun k => a k * ((A * x k + B * y k) * (A * x k + B * y k))) =
      A * A * sumFin N (fun k => a k * (x k * x k)) +
      2 * A * B * sumFin N (fun k => a k * (x k * y k)) +
      B * B * sumFin N (fun k => a k * (y k * y k)) := by
  have hfn :
      (fun k => a k * ((A * x k + B * y k) * (A * x k + B * y k))) =
      (fun k => (A * A * (a k * (x k * x k)) + 2 * A * B * (a k * (x k * y k))) +
        B * B * (a k * (y k * y k))) := by
    funext k
    grind
  rw [hfn, sumFin_add, sumFin_add, sumFin_mul_left, sumFin_mul_left, sumFin_mul_left]

/-- Exact weighted Cauchy-Schwarz inequality over `Fin N` for arbitrary nonnegative weights `a k >= 0`. -/
theorem weighted_cauchy_schwarz {N : Nat} (a x y : Fin N → Int) (ha : ∀ k, 0 ≤ a k) :
    sumFin N (fun k => a k * (x k * y k)) * sumFin N (fun k => a k * (x k * y k)) ≤
      sumFin N (fun k => a k * (x k * x k)) * sumFin N (fun k => a k * (y k * y k)) := by
  let Sxx := sumFin N (fun k => a k * (x k * x k))
  let Sxy := sumFin N (fun k => a k * (x k * y k))
  let Syy := sumFin N (fun k => a k * (y k * y k))
  have hQuad : ∀ A B : Int, 0 ≤ A * A * Sxx + 2 * A * B * Sxy + B * B * Syy := by
    intro A B
    rw [← sumFin_bilinear_sq N a x y A B]
    exact sumFin_nonneg N _ fun k => Int.mul_nonneg (ha k) (int_sq_nonneg _)
  have hXX : 0 ≤ Sxx := sumFin_nonneg N _ fun k => Int.mul_nonneg (ha k) (int_sq_nonneg (x k))
  have hYY : 0 ≤ Syy := sumFin_nonneg N _ fun k => Int.mul_nonneg (ha k) (int_sq_nonneg (y k))
  by_cases hY0 : Syy = 0
  · have hXY0 : Sxy = 0 := by
      by_cases hNe : Sxy = 0
      · exact hNe
      · by_cases hPos : 0 < Sxy
        · have hNeg := hQuad 1 (-(Sxx + 1))
          have hPosTail : 0 ≤ (Sxx + 1) * (Sxy - 1) :=
            Int.mul_nonneg (by omega) (by omega)
          have hExp :
              1 * 1 * Sxx + 2 * 1 * (-(Sxx + 1)) * Sxy + (-(Sxx + 1)) * (-(Sxx + 1)) * Syy =
              1 * 1 * Sxx + (-2 * (Sxx + 1) - 2 * ((Sxx + 1) * (Sxy - 1))) +
                (-(Sxx + 1)) * (-(Sxx + 1)) * Syy := by
            grind
          rw [hExp, hY0] at hNeg
          omega
        · have hNeg := hQuad 1 (Sxx + 1)
          have hPosTail : 0 ≤ (Sxx + 1) * (-Sxy - 1) :=
            Int.mul_nonneg (by omega) (by omega)
          have hExp :
              1 * 1 * Sxx + 2 * 1 * (Sxx + 1) * Sxy + (Sxx + 1) * (Sxx + 1) * Syy =
              1 * 1 * Sxx + (-2 * (Sxx + 1) - 2 * ((Sxx + 1) * (-Sxy - 1))) +
                (Sxx + 1) * (Sxx + 1) * Syy := by
            grind
          rw [hExp, hY0] at hNeg
          omega
    change Sxy * Sxy ≤ Sxx * Syy
    rw [hY0, hXY0]
    simp
  · have hYPos : 0 < Syy := by omega
    have hD := hQuad Syy (-Sxy)
    have hFactor :
        Syy * Syy * Sxx + 2 * Syy * (-Sxy) * Sxy + (-Sxy) * (-Sxy) * Syy =
        Syy * (Sxx * Syy - Sxy * Sxy) := by
      grind
    rw [hFactor] at hD
    by_cases hLt : Sxx * Syy - Sxy * Sxy < 0
    · have hNeg := Int.mul_neg_of_pos_of_neg hYPos hLt
      omega
    · change Sxy * Sxy ≤ Sxx * Syy
      omega

private theorem sumPrefix_init_eq (a b : Nat) (f : Fin (a + b) → Int) :
    ∀ k : Nat, k ≤ a →
      sumPrefix f k =
        sumPrefix (fun i : Fin a => f ⟨i.val, Nat.lt_of_lt_of_le i.isLt (Nat.le_add_right a b)⟩) k
  | 0, _ => rfl
  | k + 1, hk => by
    have hka : k < a := hk
    have hkab : k < a + b := Nat.lt_of_lt_of_le hka (Nat.le_add_right a b)
    simp only [sumPrefix, hkab, hka, ↓reduceDIte, sumPrefix_init_eq a b f k (Nat.le_of_lt hka)]

private theorem sumPrefix_split_offset (a b : Nat) (f : Fin (a + b) → Int) :
    ∀ k : Nat, k ≤ b →
      sumPrefix f (a + k) =
        sumFin a (fun i => f ⟨i.val, Nat.lt_of_lt_of_le i.isLt (Nat.le_add_right a b)⟩) +
        sumPrefix (fun j : Fin b => f ⟨a + j.val, Nat.add_lt_add_left j.isLt a⟩) k
  | 0, _ => by
    simp only [Nat.add_zero, sumFin, sumPrefix, Int.add_zero]
    exact sumPrefix_init_eq a b f a (Nat.le_refl a)
  | k + 1, hk => by
    have hkb : k < b := hk
    have hkab : a + k < a + b := Nat.add_lt_add_left hkb a
    have ih := sumPrefix_split_offset a b f k (Nat.le_of_lt hkb)
    have hadd : a + (k + 1) = (a + k) + 1 := by omega
    rw [hadd]
    simp only [sumPrefix, hkab, hkb, ↓reduceDIte, ih]
    omega

theorem sumFin_add_split (a b : Nat) (f : Fin (a + b) → Int) :
    sumFin (a + b) f =
      sumFin a (fun i => f ⟨i.val, Nat.lt_of_lt_of_le i.isLt (Nat.le_add_right a b)⟩) +
      sumFin b (fun j => f ⟨a + j.val, Nat.add_lt_add_left j.isLt a⟩) :=
  sumPrefix_split_offset a b f b (Nat.le_refl b)

theorem sumFin_zero_eq (f : Fin 0 → Int) : sumFin 0 f = 0 :=
  rfl

private theorem sumPrefix_castSucc {n : Nat} (f : Fin (n + 1) → Int) :
    ∀ k : Nat, k ≤ n →
      sumPrefix f k = sumPrefix (fun i : Fin n => f i.castSucc) k
  | 0, _ => rfl
  | k + 1, hk => by
    have hkn : k < n := hk
    have hk1 : k < n + 1 := Nat.lt_trans hkn (Nat.lt_succ_self n)
    simp only [sumPrefix, hk1, hkn, ↓reduceDIte, sumPrefix_castSucc f k (Nat.le_of_lt hkn)]
    rfl

theorem sumFin_succ (n : Nat) (f : Fin (n + 1) → Int) :
    sumFin (n + 1) f = sumFin n (fun i => f i.castSucc) + f ⟨n, Nat.lt_succ_self n⟩ := by
  unfold sumFin
  have hn : n < n + 1 := Nat.lt_succ_self n
  simp only [sumPrefix, hn, ↓reduceDIte, sumPrefix_castSucc f n (Nat.le_refl n)]

theorem sumFin_split_at (n : Nat) (f : Fin n → Int) (i : Fin n) :
    sumFin n f = f i + sumFin n (fun j => if j = i then 0 else f j) := by
  have h1 : f i = sumFin n (fun j => if j = i then f i else 0) :=
    (sumFin_single_hit i (f i)).symm
  rw [h1, ← sumFin_add]
  apply sumFin_congr
  intro j
  by_cases hj : j = i
  · subst hj; simp
  · simp [hj]

/-- Integer Linear Programming weak duality (`c^T x <= y^T b` for `x >= 0, y >= 0, A x <= b, c <= y^T A`). -/
theorem lp_weak_duality_int (m n : Nat)
    (A : Fin m → Fin n → Int)
    (b : Fin m → Int)
    (c : Fin n → Int)
    (x : Fin n → Int)
    (y : Fin m → Int)
    (hxNonneg : ∀ j, 0 ≤ x j)
    (hyNonneg : ∀ i, 0 ≤ y i)
    (hPrimal : ∀ i, sumFin n (fun j => A i j * x j) ≤ b i)
    (hDual : ∀ j, c j ≤ sumFin m (fun i => y i * A i j)) :
    sumFin n (fun j => c j * x j) ≤ sumFin m (fun i => y i * b i) := by
  have hStep1 : sumFin n (fun j => c j * x j) ≤
      sumFin n (fun j => sumFin m (fun i => y i * A i j) * x j) := by
    apply sumFin_le_sumFin
    intro j
    exact Int.mul_le_mul_of_nonneg_right (hDual j) (hxNonneg j)
  have hStep2Eq : sumFin n (fun j => sumFin m (fun i => y i * A i j) * x j) =
      sumFin m (fun i => y i * sumFin n (fun j => A i j * x j)) := by
    calc
      sumFin n (fun j => sumFin m (fun i => y i * A i j) * x j)
          = sumFin n (fun j => sumFin m (fun i => (y i * A i j) * x j)) := by
              congr 1; funext j; exact (sumFin_mul_right m (fun i => y i * A i j) (x j)).symm
      _ = sumFin m (fun i => sumFin n (fun j => (y i * A i j) * x j)) :=
          sumFin_swap (fun j i => (y i * A i j) * x j)
      _ = sumFin m (fun i => sumFin n (fun j => y i * (A i j * x j))) := by
          congr 1; funext i; congr 1; funext j; exact Int.mul_assoc (y i) (A i j) (x j)
      _ = sumFin m (fun i => y i * sumFin n (fun j => A i j * x j)) := by
          congr 1; funext i; exact sumFin_mul_left n (y i) (fun j => A i j * x j)
  have hStep3 : sumFin m (fun i => y i * sumFin n (fun j => A i j * x j)) ≤
      sumFin m (fun i => y i * b i) := by
    apply sumFin_le_sumFin
    intro i
    exact Int.mul_le_mul_of_nonneg_left (hPrimal i) (hyNonneg i)
  omega

end Flow.FiniteSum
