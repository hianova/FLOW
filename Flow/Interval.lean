/-
  Flow.Interval — Constructive 1D/2D Intervals & Snap-Grid Order Algebra
  =======================================================================
  Pure domain-free geometric algebra covering interval unions/intersections,
  snap-grid order preservation, disjoint spans, and 2D axis-aligned boxes
  (zero IO, zero `sorryAx`).
-/
import Flow.Core

namespace Flow.Interval

structure Interval1D where
  lo : Int
  hi : Int
  deriving Repr, DecidableEq

def Interval1D.contains (iv : Interval1D) (x : Int) : Prop :=
  iv.lo ≤ x ∧ x ≤ iv.hi

def Interval1D.union (a b : Interval1D) : Interval1D :=
  { lo := if a.lo ≤ b.lo then a.lo else b.lo
    hi := if a.hi ≥ b.hi then a.hi else b.hi }

def Interval1D.intersect (a b : Interval1D) : Interval1D :=
  { lo := if a.lo ≥ b.lo then a.lo else b.lo
    hi := if a.hi ≤ b.hi then a.hi else b.hi }

def Interval1D.width (a : Interval1D) : Int :=
  a.hi - a.lo

theorem union_encloses_operands (left right : Interval1D) (x : Int)
    (h : left.contains x ∨ right.contains x) :
    (left.union right).contains x := by
  unfold Interval1D.contains Interval1D.union at *
  dsimp
  rcases h with ⟨hl0, hl1⟩ | ⟨hr0, hr1⟩
  · constructor <;> split <;> omega
  · constructor <;> split <;> omega

theorem intersect_tightens_width (a b : Interval1D)
    (hNonEmpty : (a.intersect b).lo ≤ (a.intersect b).hi) :
    0 ≤ (a.intersect b).width ∧
    (a.intersect b).width ≤ a.width ∧
    (a.intersect b).width ≤ b.width := by
  unfold Interval1D.intersect Interval1D.width at *
  dsimp at *
  split at hNonEmpty <;> split at hNonEmpty <;> omega

theorem padded_subspan_bounded (parentLo parentHi pad offset childSpan : Int)
    (hPad : 0 ≤ pad) (hOff : 0 ≤ offset) (hSpan : 0 ≤ childSpan)
    (hFit : 2 * pad + offset + childSpan ≤ parentHi - parentLo) :
    parentLo ≤ parentLo + pad + offset ∧
    parentLo + pad + offset ≤ parentLo + pad + offset + childSpan ∧
    parentLo + pad + offset + childSpan ≤ parentHi - pad ∧
    parentHi - pad ≤ parentHi := by
  omega

theorem midpoint_cut_disjoint (x0 c x1 halfGap : Int)
    (hOrder : x0 + halfGap ≤ c ∧ c + halfGap ≤ x1) (hGap : 1 ≤ halfGap) :
    x0 ≤ c - halfGap ∧ (c - halfGap) < (c + halfGap) ∧ c + halfGap ≤ x1 := by
  omega

def snapGrid (x g : Nat) : Nat :=
  (x / g) * g

theorem snap_grid_aligned (x g : Nat) :
    snapGrid x g % g = 0 := by
  unfold snapGrid
  exact Nat.mul_mod_left (x / g) g

theorem snap_grid_monotone (x1 x2 g : Nat) (hLe : x1 ≤ x2) :
    snapGrid x1 g ≤ snapGrid x2 g := by
  unfold snapGrid
  exact Nat.mul_le_mul_right g (Nat.div_le_div_right hLe)

theorem ordered_span_disjoint (x1 x2 w1 minGap : Int)
    (_hSpace : 0 ≤ minGap) (hOrder : x1 + w1 + minGap ≤ x2) :
    x1 + w1 ≤ x2 ∧ minGap ≤ x2 - (x1 + w1) := by
  omega

structure Box2D where
  x0 : Int
  y0 : Int
  x1 : Int
  y1 : Int
  deriving Repr, DecidableEq

def boxPts5 (b : Box2D) : List (Int × Int) :=
  [(b.x0, b.y0), (b.x1, b.y0), (b.x1, b.y1), (b.x0, b.y1), (b.x0, b.y0)]

def boxArea (b : Box2D) : Int :=
  (b.x1 - b.x0) * (b.y1 - b.y0)

theorem closed_box_five_pts (b : Box2D) :
    (boxPts5 b).length = 5 ∧ (boxPts5 b).head? = (boxPts5 b).getLast? := by
  simp [boxPts5]

theorem positive_box_area (b : Box2D) (hx : b.x0 < b.x1) (hy : b.y0 < b.y1) :
    0 < boxArea b := by
  unfold boxArea
  exact Int.mul_pos (by omega) (by omega)

theorem mirror_coord_dist_sym (x1 x2 : Int) :
    Int.natAbs ((-x1) - (-x2)) = Int.natAbs (x1 - x2) := by
  omega

/-! ## 2. Clamping, Positive/Negative Parts & Discrete Barrier Invariance -/

def clampInt (x lo hi : Int) : Int :=
  if x < lo then lo else if x > hi then hi else x

theorem clampInt_bounds (x lo hi : Int) (hBox : lo ≤ hi) :
    lo ≤ clampInt x lo hi ∧ clampInt x lo hi ≤ hi := by
  unfold clampInt
  split
  · exact ⟨Int.le_refl lo, hBox⟩
  · split
    · exact ⟨hBox, Int.le_refl hi⟩
    · omega

theorem clampInt_idempotent (x lo hi : Int) (hBox : lo ≤ hi) :
    clampInt (clampInt x lo hi) lo hi = clampInt x lo hi := by
  unfold clampInt
  omega

theorem clampInt_eq_self (x lo hi : Int) (hLo : lo ≤ x) (hHi : x ≤ hi) :
    clampInt x lo hi = x := by
  unfold clampInt
  omega

def posPart (x : Int) : Int :=
  if 0 < x then x else 0

theorem posPart_nonneg (x : Int) : 0 ≤ posPart x := by
  unfold posPart
  split <;> omega

theorem posPart_ge (x : Int) : x ≤ posPart x := by
  unfold posPart
  split <;> omega

theorem posPart_add_le (a b : Int) : posPart (a + b) ≤ posPart a + posPart b := by
  unfold posPart
  split <;> split <;> split <;> omega

def negPart (x : Int) : Int :=
  if x < 0 then x else 0

theorem negPart_le (x : Int) : negPart x ≤ x := by
  unfold negPart
  split <;> omega

theorem negPart_nonpos (x : Int) : negPart x ≤ 0 := by
  unfold negPart
  split <;> omega

def barrierNext (h dh u dist : Int) : Int :=
  h + dh + u + dist

theorem barrier_step_invariant (h dh u dist dMax decay pad : Int)
    (hDecay : decay ≤ h - pad)
    (hStep : h + dh + u ≥ h - decay + dMax)
    (hDist : dist ≥ -dMax) :
    barrierNext h dh u dist ≥ pad := by
  unfold barrierNext
  omega

theorem barrier_horizon_invariant (pad : Int) (hPad : 0 ≤ pad)
    (hSeq dhSeq uSeq distSeq dMaxSeq decaySeq : Nat → Int)
    (hStepDef : ∀ k, hSeq (k + 1) = barrierNext (hSeq k) (dhSeq k) (uSeq k) (distSeq k))
    (hInit : hSeq 0 ≥ pad)
    (hDecay : ∀ k, decaySeq k ≤ hSeq k - pad)
    (hStep : ∀ k, hSeq k + dhSeq k + uSeq k ≥ hSeq k - decaySeq k + dMaxSeq k)
    (hDist : ∀ k, distSeq k ≥ -(dMaxSeq k)) :
    ∀ k : Nat, hSeq k ≥ pad ∧ hSeq k ≥ 0 := by
  intro k
  induction k with
  | zero => exact ⟨hInit, Int.le_trans hPad hInit⟩
  | succ m _ =>
    have hNext : hSeq (m + 1) ≥ pad := by
      rw [hStepDef m]
      exact barrier_step_invariant (hSeq m) (dhSeq m) (uSeq m) (distSeq m)
        (dMaxSeq m) (decaySeq m) pad (hDecay m) (hStep m) (hDist m)
    exact ⟨hNext, Int.le_trans hPad hNext⟩

/-! ## 3. 3D Integer Euclidean Vector Algebra & Cauchy-Schwarz -/

structure Vec3Int where
  x : Int
  y : Int
  z : Int
  deriving DecidableEq, Repr

def dot3 (a b : Vec3Int) : Int :=
  a.x * b.x + a.y * b.y + a.z * b.z

def normSq3 (a : Vec3Int) : Int :=
  a.x * a.x + a.y * a.y + a.z * a.z

def distSq3 (a b : Vec3Int) : Int :=
  let dx := a.x - b.x
  let dy := a.y - b.y
  let dz := a.z - b.z
  dx * dx + dy * dy + dz * dz

private theorem intSq_nonneg (t : Int) : 0 ≤ t * t := by
  rcases Int.le_total 0 t with h | h
  · exact Int.mul_nonneg h h
  · exact Int.mul_nonneg_of_nonpos_of_nonpos h h

theorem normSq3_nonneg (a : Vec3Int) : 0 ≤ normSq3 a := by
  unfold normSq3
  have hx := intSq_nonneg a.x
  have hy := intSq_nonneg a.y
  have hz := intSq_nonneg a.z
  omega

theorem distSq3_nonneg (a b : Vec3Int) : 0 ≤ distSq3 a b := by
  unfold distSq3
  dsimp only
  have hx := intSq_nonneg (a.x - b.x)
  have hy := intSq_nonneg (a.y - b.y)
  have hz := intSq_nonneg (a.z - b.z)
  omega

theorem distSq3_symm (a b : Vec3Int) : distSq3 a b = distSq3 b a := by
  unfold distSq3
  dsimp only
  have hx : (a.x - b.x) * (a.x - b.x) = (b.x - a.x) * (b.x - a.x) := by
    have h : a.x - b.x = -(b.x - a.x) := by omega
    rw [h, Int.neg_mul_neg]
  have hy : (a.y - b.y) * (a.y - b.y) = (b.y - a.y) * (b.y - a.y) := by
    have h : a.y - b.y = -(b.y - a.y) := by omega
    rw [h, Int.neg_mul_neg]
  have hz : (a.z - b.z) * (a.z - b.z) = (b.z - a.z) * (b.z - a.z) := by
    have h : a.z - b.z = -(b.z - a.z) := by omega
    rw [h, Int.neg_mul_neg]
  omega

theorem distSq3_expand (a b : Vec3Int) :
    distSq3 a b = normSq3 a + normSq3 b - 2 * dot3 a b := by
  unfold distSq3 normSq3 dot3
  dsimp only
  grind

theorem cauchy_schwarz_3d (a b : Vec3Int) :
    dot3 a b * dot3 a b ≤ normSq3 a * normSq3 b := by
  unfold dot3 normSq3
  have hLagrange :
      (a.x * a.x + a.y * a.y + a.z * a.z) * (b.x * b.x + b.y * b.y + b.z * b.z) -
      (a.x * b.x + a.y * b.y + a.z * b.z) * (a.x * b.x + a.y * b.y + a.z * b.z) =
      (a.x * b.y - a.y * b.x) * (a.x * b.y - a.y * b.x) +
      (a.y * b.z - a.z * b.y) * (a.y * b.z - a.z * b.y) +
      (a.z * b.x - a.x * b.z) * (a.z * b.x - a.x * b.z) := by
    grind
  have h1 := intSq_nonneg (a.x * b.y - a.y * b.x)
  have h2 := intSq_nonneg (a.y * b.z - a.z * b.y)
  have h3 := intSq_nonneg (a.z * b.x - a.x * b.z)
  omega

end Flow.Interval
