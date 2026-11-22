/-
  Flow.CholeskySDD — Domain-Free Integer Cholesky + SDD Positive Semidefinite Verifier
  =====================================================================================
  Layer 0 (`core/`) certified matrix quadratic-form lower-bound checker:
    Given symmetric integer `A : Int^(n x n)`, lower triangular `L`, and spectral
    shift `mu : Int`, verifies `E = A - mu*I - L*L^T` is symmetric diagonally dominant,
    certifying `mu * ||v||^2 ≤ v^T A v` for all integer vectors `v` (`0 IO`, `0 sorryAx`).
-/
import Flow.FiniteSum

namespace Flow.CholeskySDD

open Flow.FiniteSum

def vecNormSq (n : Nat) (v : Fin n → Int) : Int :=
  sumFin n (fun i => v i * v i)

theorem vecNormSq_nonneg (n : Nat) (v : Fin n → Int) : 0 ≤ vecNormSq n v := by
  unfold vecNormSq
  exact sumFin_nonneg n _ (fun i => int_sq_nonneg (v i))

def matQuad (n : Nat) (A : Fin n → Fin n → Int) (v : Fin n → Int) : Int :=
  sumFin n (fun i => sumFin n (fun j => v i * A i j * v j))

def gramLLt (n : Nat) (L : Fin n → Fin n → Int) (i j : Fin n) : Int :=
  sumFin n (fun k => L i k * L j k)

def IsSDD (n : Nat) (E : Fin n → Fin n → Int) : Prop :=
  (∀ i j, E i j = E j i) ∧
  (∀ i, sumFin n (fun j => if j = i then 0 else absInt (E i j)) ≤ E i i)

theorem sdd_pair_nonneg (a x y : Int) :
    0 ≤ absInt a * (x * x) + 2 * (a * (x * y)) + absInt a * (y * y) := by
  by_cases ha : a < 0
  · have habs : absInt a = -a := by unfold absInt; simp [ha]
    rw [habs]
    have hna : 0 ≤ -a := by omega
    have hsq : 0 ≤ (x - y) * (x - y) := int_sq_nonneg (x - y)
    have hid : (-a) * ((x - y) * (x - y)) =
        (-a) * (x * x) + 2 * (a * (x * y)) + (-a) * (y * y) := by
      grind
    rw [← hid]
    exact Int.mul_nonneg hna hsq
  · have habs : absInt a = a := by unfold absInt; simp [ha]
    rw [habs]
    have hpa : 0 ≤ a := by omega
    have hsq : 0 ≤ (x + y) * (x + y) := int_sq_nonneg (x + y)
    have hid : a * ((x + y) * (x + y)) =
        a * (x * x) + 2 * (a * (x * y)) + a * (y * y) := by
      grind
    rw [← hid]
    exact Int.mul_nonneg hpa hsq

theorem sdd_quadratic_form_nonneg (n : Nat) (E : Fin n → Fin n → Int) (hSDD : IsSDD n E) :
    ∀ v : Fin n → Int, 0 ≤ matQuad n E v := by
  intro v
  rcases hSDD with ⟨hSymm, hDom⟩
  let offDiag : Fin n → Int := fun i => sumFin n (fun j => if j = i then 0 else absInt (E i j))
  let diagSum : Int := sumFin n (fun i => (E i i - offDiag i) * (v i * v i))
  let offSqI : Int := sumFin n (fun i => offDiag i * (v i * v i))
  let pairSum : Int :=
    sumFin n (fun i => sumFin n (fun j =>
      if j = i then 0
      else absInt (E i j) * (v i * v i) + 2 * (E i j * (v i * v j)) + absInt (E i j) * (v j * v j)))
  have h1 : matQuad n E v =
      diagSum + offSqI + sumFin n (fun i => sumFin n (fun j => if j = i then 0 else E i j * (v i * v j))) := by
    have hA : matQuad n E v =
        sumFin n (fun i => E i i * (v i * v i) + sumFin n (fun j => if j = i then 0 else E i j * (v i * v j))) := by
      unfold matQuad
      apply sumFin_congr
      intro i
      have hSplit :
          (fun j : Fin n => v i * E i j * v j) =
            (fun j : Fin n => (if j = i then E i i * (v i * v i) else 0) +
              (if j = i then 0 else E i j * (v i * v j))) := by
        funext j
        by_cases hj : j = i
        · subst hj; simp; grind
        · simp [hj]; grind
      rw [hSplit, sumFin_add, sumFin_single_hit]
    rw [hA, sumFin_add]
    have hD : sumFin n (fun i => E i i * (v i * v i)) = diagSum + offSqI := by
      have hSplit : (fun i => E i i * (v i * v i)) =
          (fun i => (E i i - offDiag i) * (v i * v i) + offDiag i * (v i * v i)) := by
        funext i; grind
      rw [hSplit, sumFin_add]
    rw [hD]
  have hOff1 : offSqI = sumFin n (fun i => sumFin n (fun j => if j = i then 0 else absInt (E i j) * (v i * v i))) := by
    unfold offSqI
    apply sumFin_congr
    intro i
    change sumFin n (fun j => if j = i then 0 else absInt (E i j)) * (v i * v i) = _
    rw [← sumFin_mul_right]
    apply sumFin_congr
    intro j
    by_cases hj : j = i <;> simp [hj]
  have hOff2 : offSqI = sumFin n (fun i => sumFin n (fun j => if j = i then 0 else absInt (E i j) * (v j * v j))) := by
    rw [hOff1]
    have hSw := sumFin_swap (fun i j : Fin n => if j = i then 0 else absInt (E i j) * (v i * v i))
    rw [hSw]
    apply sumFin_congr
    intro i
    apply sumFin_congr
    intro j
    by_cases hji : j = i
    · subst hji; rfl
    · have hij' : i ≠ j := fun h => hji h.symm
      simp only [hji, hij', ↓reduceIte]
      rw [hSymm j i]
  have hPairEq :
      2 * offSqI + 2 * sumFin n (fun i => sumFin n (fun j => if j = i then 0 else E i j * (v i * v j))) = pairSum := by
    have hCross :
        2 * sumFin n (fun i => sumFin n (fun j => if j = i then 0 else E i j * (v i * v j))) =
          sumFin n (fun i => sumFin n (fun j => if j = i then 0 else 2 * (E i j * (v i * v j)))) := by
      rw [← sumFin_mul_left]
      apply sumFin_congr
      intro i
      rw [← sumFin_mul_left]
      apply sumFin_congr
      intro j
      by_cases hj : j = i <;> simp [hj]
    have hSumOff :
        offSqI + offSqI =
          sumFin n (fun i => sumFin n (fun j =>
            if j = i then 0 else absInt (E i j) * (v i * v i) + absInt (E i j) * (v j * v j))) := by
      calc offSqI + offSqI
          = sumFin n (fun i => sumFin n (fun j => if j = i then 0 else absInt (E i j) * (v i * v i))) +
              sumFin n (fun i => sumFin n (fun j => if j = i then 0 else absInt (E i j) * (v j * v j))) := by
                rw [← hOff1, ← hOff2]
        _ = sumFin n (fun i =>
              sumFin n (fun j => if j = i then 0 else absInt (E i j) * (v i * v i)) +
              sumFin n (fun j => if j = i then 0 else absInt (E i j) * (v j * v j))) := by
                rw [sumFin_add]
        _ = sumFin n (fun i => sumFin n (fun j =>
              if j = i then 0 else absInt (E i j) * (v i * v i) + absInt (E i j) * (v j * v j))) := by
                apply sumFin_congr; intro i
                rw [← sumFin_add]
                apply sumFin_congr; intro j
                by_cases hj : j = i <;> simp [hj]
    have h2 : 2 * offSqI = offSqI + offSqI := by omega
    rw [h2, hSumOff, hCross]
    unfold pairSum
    rw [← sumFin_add]
    apply sumFin_congr
    intro i
    rw [← sumFin_add]
    apply sumFin_congr
    intro j
    by_cases hj : j = i <;> simp [hj] <;> omega
  have h2Quad : 2 * matQuad n E v = 2 * diagSum + pairSum := by
    omega
  have hDiagNonneg : 0 ≤ diagSum := by
    apply sumFin_nonneg
    intro i
    have hd : 0 ≤ E i i - offDiag i := by have := hDom i; grind
    exact Int.mul_nonneg hd (int_sq_nonneg (v i))
  have hPairNonneg : 0 ≤ pairSum := by
    apply sumFin_nonneg
    intro i
    apply sumFin_nonneg
    intro j
    by_cases hj : j = i
    · simp [hj]
    · simp only [hj, ↓reduceIte]
      exact sdd_pair_nonneg (E i j) (v i) (v j)
  omega

theorem gramLLt_psd (n : Nat) (L : Fin n → Fin n → Int) (v : Fin n → Int) :
    0 ≤ matQuad n (gramLLt n L) v := by
  have hEq : matQuad n (gramLLt n L) v =
      sumFin n (fun k => (sumFin n (fun i => v i * L i k)) * (sumFin n (fun j => v j * L j k))) := by
    unfold matQuad gramLLt
    calc
      sumFin n (fun i => sumFin n (fun j => v i * sumFin n (fun k => L i k * L j k) * v j))
          = sumFin n (fun i => sumFin n (fun j => sumFin n (fun k => (v i * L i k) * (v j * L j k)))) := by
            apply sumFin_congr; intro i
            apply sumFin_congr; intro j
            rw [← sumFin_mul_left, ← sumFin_mul_right]
            apply sumFin_congr; intro k; grind
      _ = sumFin n (fun i => sumFin n (fun k => sumFin n (fun j => (v i * L i k) * (v j * L j k)))) := by
            apply sumFin_congr; intro i; exact sumFin_swap _
      _ = sumFin n (fun k => sumFin n (fun i => sumFin n (fun j => (v i * L i k) * (v j * L j k)))) :=
            sumFin_swap _
      _ = sumFin n (fun k => sumFin n (fun i => (v i * L i k) * sumFin n (fun j => v j * L j k))) := by
            apply sumFin_congr; intro k
            apply sumFin_congr; intro i
            exact sumFin_mul_left n (v i * L i k) (fun j => v j * L j k)
      _ = sumFin n (fun k => sumFin n (fun i => v i * L i k) * sumFin n (fun j => v j * L j k)) := by
            apply sumFin_congr; intro k
            exact sumFin_mul_right n (fun i => v i * L i k) (sumFin n (fun j => v j * L j k))
  rw [hEq]
  apply sumFin_nonneg
  intro k
  exact int_sq_nonneg _

theorem cholesky_sdd_certified_psd (n : Nat) (A L : Fin n → Fin n → Int) (mu : Int)
    (hSDD : IsSDD n (fun i j => A i j - (if i = j then mu else 0) - gramLLt n L i j)) :
    ∀ v : Fin n → Int, mu * vecNormSq n v ≤ matQuad n A v := by
  intro v
  let E : Fin n → Fin n → Int := fun i j => A i j - (if i = j then mu else 0) - gramLLt n L i j
  have hNonneg : 0 ≤ matQuad n E v := sdd_quadratic_form_nonneg n E hSDD v
  have hGram : 0 ≤ matQuad n (gramLLt n L) v := gramLLt_psd n L v
  have hDecomp : matQuad n E v = matQuad n A v - mu * vecNormSq n v - matQuad n (gramLLt n L) v := by
    have hD : sumFin n (fun i => sumFin n (fun j => v i * (if i = j then mu else 0) * v j)) = mu * vecNormSq n v := by
      unfold vecNormSq
      rw [← sumFin_mul_left]
      apply sumFin_congr
      intro i
      have hSub : (fun j : Fin n => v i * (if i = j then mu else 0) * v j) =
          (fun j : Fin n => if j = i then mu * (v i * v i) else 0) := by
        funext j
        by_cases hj : j = i
        · subst hj; simp; grind
        · have hij : i ≠ j := fun h => hj h.symm
          simp [hj, hij]
      rw [hSub, sumFin_single_hit]
    unfold matQuad E
    calc
      sumFin n (fun i => sumFin n (fun j => v i * (A i j - (if i = j then mu else 0) - gramLLt n L i j) * v j))
          = sumFin n (fun i => sumFin n (fun j =>
              (v i * A i j * v j - v i * (if i = j then mu else 0) * v j) - v i * gramLLt n L i j * v j)) := by
            apply sumFin_congr; intro i
            apply sumFin_congr; intro j; grind
      _ = sumFin n (fun i => sumFin n (fun j => v i * A i j * v j) -
              sumFin n (fun j => v i * (if i = j then mu else 0) * v j) -
              sumFin n (fun j => v i * gramLLt n L i j * v j)) := by
            apply sumFin_congr; intro i
            rw [sumFin_sub, sumFin_sub]
      _ = matQuad n A v -
            sumFin n (fun i => sumFin n (fun j => v i * (if i = j then mu else 0) * v j)) -
            matQuad n (gramLLt n L) v := by
            rw [sumFin_sub, sumFin_sub]; rfl
      _ = matQuad n A v - mu * vecNormSq n v - matQuad n (gramLLt n L) v := by
            rw [hD]
  omega

def matAt {n : Nat} (rows : List (List Int)) (i j : Fin n) : Int :=
  (rows.getD i.val []).getD j.val 0

def triAt {n : Nat} (rows : List (List Int)) (i k : Fin n) : Int :=
  if k.val ≤ i.val then matAt rows i k else 0

private def allFinAux (n : Nat) (p : Fin n → Bool) : (k : Nat) → k ≤ n → Bool
  | 0, _ => true
  | k + 1, hk => allFinAux n p k (Nat.le_of_lt hk) && p ⟨k, hk⟩

def allFinB (n : Nat) (p : Fin n → Bool) : Bool :=
  allFinAux n p n (Nat.le_refl n)

private theorem allFinAux_true (n : Nat) (p : Fin n → Bool) :
    ∀ k (hk : k ≤ n), allFinAux n p k hk = true → ∀ j (hj : j < k), p ⟨j, Nat.lt_of_lt_of_le hj hk⟩ = true
  | 0, _, _, _, hj => by omega
  | k + 1, hk, hall, j, hj => by
    simp only [allFinAux, Bool.and_eq_true] at hall
    by_cases hjk : j = k
    · subst hjk; exact hall.2
    · have hjlt : j < k := by omega
      exact allFinAux_true n p k (Nat.le_of_lt hk) hall.1 j hjlt

theorem allFinB_true (n : Nat) (p : Fin n → Bool) (h : allFinB n p = true) :
    ∀ i : Fin n, p i = true := by
  intro i
  exact allFinAux_true n p n (Nat.le_refl n) h i.val i.isLt

def checkCholeskySDD (n : Nat) (A L : List (List Int)) (mu : Int) : Bool :=
  let E : Fin n → Fin n → Int := fun i j =>
    matAt A i j - (if i = j then mu else 0) - gramLLt n (triAt L) i j
  let symOk := allFinB n (fun i => allFinB n (fun j => decide (matAt A i j = matAt A j i)))
  let domOk := allFinB n (fun i =>
    decide (sumFin n (fun j => if j = i then 0 else absInt (E i j)) ≤ E i i))
  symOk && domOk

theorem checkCholeskySDD_sound (n : Nat) (A L : List (List Int)) (mu : Int)
    (hCheck : checkCholeskySDD n A L mu = true) :
    ∀ v : Fin n → Int, mu * vecNormSq n v ≤ matQuad n (matAt A) v := by
  unfold checkCholeskySDD at hCheck
  simp only [Bool.and_eq_true] at hCheck
  have hSymmMat : ∀ i j : Fin n, matAt A i j = matAt A j i := by
    intro i j
    have hi := allFinB_true n _ hCheck.1 i
    have hj := allFinB_true n _ hi j
    exact of_decide_eq_true hj
  have hDomE : ∀ i : Fin n,
      sumFin n (fun j => if j = i then 0 else absInt (matAt A i j - (if i = j then mu else 0) - gramLLt n (triAt L) i j)) ≤
        matAt A i i - (if i = i then mu else 0) - gramLLt n (triAt L) i i := by
    intro i
    simpa using of_decide_eq_true (allFinB_true n _ hCheck.2 i)
  refine cholesky_sdd_certified_psd n (matAt A) (triAt L) mu ⟨?_, hDomE⟩
  intro i j
  have hg : gramLLt n (triAt L) i j = gramLLt n (triAt L) j i := by
    unfold gramLLt
    apply sumFin_congr; intro k; exact Int.mul_comm _ _
  by_cases hij : i = j
  · subst hij; rfl
  · have hji : j ≠ i := fun h => hij h.symm
    simp only [hij, hji, ↓reduceIte, hSymmMat i j, hg]

end Flow.CholeskySDD
