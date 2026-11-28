/-
  Flow.SboxCertBundle — Pure-`Init` Lean 4.36.0 Exact 4-Bit S-Box MC=4 Certificates
  ===================================================================================
  Pure-`Init` modular certificate (zero Mathlib, zero axioms, zero `native_decide`).
  Certifies 16/16 bit-exact evaluation, well-formedness, AND-gate count (= 4),
  and multiplicative AND-depth for five symmetric block-cipher S-boxes:
    - GIFT (4 AND, depth 3)
    - RECTANGLE (4 AND, depth 2)
    - Piccolo (4 AND, depth 2)
    - SKINNY-64 (4 AND, depth 2)
    - Serpent S0 (4 AND, depth 2)
-/

namespace Flow.SboxCertBundle

structure AndGate where
  lhsMask : Nat
  rhsMask : Nat
  deriving Repr, DecidableEq

structure VecMcCircuit where
  numInputs : Nat
  gates : List AndGate
  outMasks : List Nat
  deriving Repr, DecidableEq

def isWellFormedGatesAux (idx : Nat) : List AndGate → Bool
  | [] => true
  | g :: gs =>
    decide (g.lhsMask < 2 ^ idx) && decide (g.rhsMask < 2 ^ idx) &&
      isWellFormedGatesAux (idx + 1) gs

def isWellFormedCircuit (c : VecMcCircuit) : Bool :=
  isWellFormedGatesAux (c.numInputs + 1) c.gates &&
    c.outMasks.all (fun om => decide (om < 2 ^ (c.numInputs + 1 + c.gates.length)))

def maxMaskDepthAux : List Nat → Nat → Nat → Nat
  | [], _, acc => acc
  | d :: ds, mask, acc =>
    if mask == 0 then acc
    else
      let acc' := if mask % 2 == 1 then max acc d else acc
      maxMaskDepthAux ds (mask / 2) acc'

def gateDepthsAux (depths : List Nat) : List AndGate → List Nat
  | [] => depths
  | g :: gs =>
    let d :=
      if g.lhsMask == 0 || g.rhsMask == 0 then 0
      else 1 + max (maxMaskDepthAux depths g.lhsMask 0) (maxMaskDepthAux depths g.rhsMask 0)
    gateDepthsAux (depths ++ [d]) gs

def circuitAndDepth (c : VecMcCircuit) : Nat :=
  let initD := List.replicate (c.numInputs + 1) 0
  let ds := gateDepthsAux initD c.gates
  ds.foldl max 0

def wireXorBool : List Bool → Nat → Bool → Bool
  | [], _, acc => acc
  | b :: bs, mask, acc =>
    if mask == 0 then acc
    else wireXorBool bs (mask / 2) (if mask % 2 == 1 then xor acc b else acc)

def evalPointwiseWires (wires : List Bool) : List AndGate → List Bool
  | [] => wires
  | g :: gs =>
    let lv := wireXorBool wires g.lhsMask false
    let rv := wireXorBool wires g.rhsMask false
    evalPointwiseWires (wires ++ [lv && rv]) gs

def initPointwiseWires (n x : Nat) : List Bool :=
  true :: (List.range n).map (fun i => x.testBit i)

def evalMcPointwise (c : VecMcCircuit) (x : Nat) : List Bool :=
  let ws := evalPointwiseWires (initPointwiseWires c.numInputs x) c.gates
  c.outMasks.map (fun om => wireXorBool ws om false)

def wireXorNat : List Nat → Nat → Nat → Nat
  | [], _, acc => acc
  | w :: ws, mask, acc =>
    if mask == 0 then acc
    else wireXorNat ws (mask / 2) (if mask % 2 == 1 then acc ^^^ w else acc)

def evalVecWires (wires : List Nat) : List AndGate → List Nat
  | [] => wires
  | g :: gs =>
    let lv := wireXorNat wires g.lhsMask 0
    let rv := wireXorNat wires g.rhsMask 0
    evalVecWires (wires ++ [lv &&& rv]) gs

def varTTFast : Nat → Nat → Nat
  | 0, _ => 0
  | n + 1, i =>
    if i < n then
      let v := varTTFast n i
      v + v * 2 ^ (2 ^ n)
    else if i = n then
      (2 ^ (2 ^ n) - 1) * 2 ^ (2 ^ n)
    else 0

def initVecWires (n : Nat) : List Nat :=
  (2 ^ (2 ^ n) - 1) :: (List.range n).map (fun i => varTTFast n i)

def evalVecOutputs (c : VecMcCircuit) : List Nat :=
  let ws := evalVecWires (initVecWires c.numInputs) c.gates
  c.outMasks.map (fun om => wireXorNat ws om 0)

private theorem two_pow_pos : ∀ n : Nat, 0 < 2 ^ n
  | 0 => by decide
  | n + 1 => by rw [Nat.pow_succ]; have := two_pow_pos n; omega

private theorem testBit_zero (x : Nat) : (0 : Nat).testBit x = false := by
  simp [Nat.testBit_eq_decide_div_mod_eq]

private theorem testBit_two_pow_sub_one : ∀ (m x : Nat), x < m → (2 ^ m - 1).testBit x = true
  | 0, x, hx => by omega
  | m + 1, 0, _ => by
    rw [Nat.testBit_eq_decide_div_mod_eq, Nat.pow_zero, Nat.div_one]
    have hpow : 2 ^ (m + 1) = 2 * 2 ^ m := by rw [Nat.pow_succ, Nat.mul_comm]
    have hp := two_pow_pos m
    have heq : (2 ^ (m + 1) - 1) % 2 = 1 := by omega
    simp [heq]
  | m + 1, x + 1, hx => by
    have ih := testBit_two_pow_sub_one m x (by omega)
    rw [Nat.testBit_eq_decide_div_mod_eq] at ih ⊢
    have hpow1 : 2 ^ (m + 1) = 2 * 2 ^ m := by rw [Nat.pow_succ, Nat.mul_comm]
    have hpow2 : 2 ^ (x + 1) = 2 * 2 ^ x := by rw [Nat.pow_succ, Nat.mul_comm]
    have hp := two_pow_pos m
    have hdiv : (2 ^ (m + 1) - 1) / 2 = 2 ^ m - 1 := by omega
    rw [hpow2, ← Nat.div_div_eq_div_mul, hdiv]
    exact ih

private theorem varTTFast_lt (i : Nat) : ∀ n : Nat, varTTFast n i < 2 ^ (2 ^ n)
  | 0 => by simp [varTTFast]
  | n + 1 => by
    unfold varTTFast
    dsimp only
    have ih := varTTFast_lt i n
    have hp : 2 ^ (2 ^ (n + 1)) = 2 ^ (2 ^ n) * 2 ^ (2 ^ n) := by
      have h2 : 2 ^ (n + 1) = 2 ^ n + 2 ^ n := by rw [Nat.pow_succ]; omega
      rw [h2, Nat.pow_add]
    have hpos := two_pow_pos (2 ^ n)
    have hge_p : 2 ^ (2 ^ n) ≤ 2 ^ (2 ^ n) * 2 ^ (2 ^ n) := Nat.le_mul_of_pos_left _ hpos
    by_cases hlt : i < n
    · simp only [hlt, ↓reduceIte]
      have hm : varTTFast n i * 2 ^ (2 ^ n) ≤ (2 ^ (2 ^ n) - 1) * 2 ^ (2 ^ n) :=
        Nat.mul_le_mul_right _ (by omega)
      have hsub : (2 ^ (2 ^ n) - 1) * 2 ^ (2 ^ n) = 2 ^ (2 ^ n) * 2 ^ (2 ^ n) - 2 ^ (2 ^ n) := by
        rw [Nat.sub_mul, Nat.one_mul]
      rw [hp]; omega
    · simp only [hlt, ↓reduceIte]
      by_cases heq : i = n
      · simp only [heq, ↓reduceIte]
        have hsub : (2 ^ (2 ^ n) - 1) * 2 ^ (2 ^ n) = 2 ^ (2 ^ n) * 2 ^ (2 ^ n) - 2 ^ (2 ^ n) := by
          rw [Nat.sub_mul, Nat.one_mul]
        rw [hp]; omega
      · simp only [heq, ↓reduceIte]
        rw [hp]
        exact Nat.mul_pos hpos hpos

private theorem testBit_add_mul_two_pow {a b m x : Nat} (ha : a < 2 ^ m) :
    (a + b * 2 ^ m).testBit x = if x < m then a.testBit x else b.testBit (x - m) := by
  by_cases hxm : x < m
  · simp only [hxm, ↓reduceIte]
    have hsub : m = x + (m - x) := by omega
    have hpow : 2 ^ m = 2 ^ x * 2 ^ (m - x) := by rw [← Nat.pow_add, ← hsub]
    have hmx : m - x ≥ 1 := by omega
    have heven : 2 ∣ 2 ^ (m - x) := by
      have hsucc : m - x = (m - x - 1) + 1 := by omega
      rw [hsucc, Nat.pow_succ]
      exact Nat.dvd_mul_left 2 _
    obtain ⟨q, hq⟩ := heven
    rw [Nat.testBit_eq_decide_div_mod_eq, Nat.testBit_eq_decide_div_mod_eq]
    have hmul : b * 2 ^ m = 2 ^ x * (2 * (b * q)) := by
      rw [hpow, hq, Nat.mul_comm b, Nat.mul_assoc (2 ^ x), Nat.mul_assoc 2 q, Nat.mul_comm q b]
    rw [hmul, Nat.add_mul_div_left _ _ (two_pow_pos x), Nat.add_mul_mod_self_left]
  · simp only [hxm, ↓reduceIte]
    have hge : m ≤ x := by omega
    have hsub : x = m + (x - m) := by omega
    have hpow : 2 ^ x = 2 ^ m * 2 ^ (x - m) := by rw [← Nat.pow_add, ← hsub]
    rw [Nat.testBit_eq_decide_div_mod_eq, Nat.testBit_eq_decide_div_mod_eq, hpow,
      ← Nat.div_div_eq_div_mul, Nat.mul_comm b (2 ^ m), Nat.add_mul_div_left _ _ (two_pow_pos m),
      Nat.div_eq_of_lt ha, Nat.zero_add]

private theorem testBit_ge_two_pow {x n : Nat} (hx : 2 ^ n ≤ x) (hx2 : x < 2 ^ (n + 1)) :
    x.testBit n = true := by
  rw [Nat.testBit_eq_decide_div_mod_eq]
  have hpow : 2 ^ (n + 1) = 2 ^ n * 2 := Nat.pow_succ 2 n
  have hd : x / 2 ^ n = 1 := by
    have h1 : 1 ≤ x / 2 ^ n := Nat.le_div_iff_mul_le (two_pow_pos n) |>.mpr (by omega)
    have h2 : x / 2 ^ n < 2 := Nat.div_lt_of_lt_mul (by rw [← hpow]; exact hx2)
    omega
  simp [hd]

private theorem varTTFast_testBit (n i x : Nat) (hi : i < n) (hx : x < 2 ^ n) :
    (varTTFast n i).testBit x = x.testBit i := by
  induction n generalizing x with
  | zero => omega
  | succ n ih =>
    unfold varTTFast
    dsimp only
    have hpow : 2 ^ (n + 1) = 2 ^ n + 2 ^ n := by rw [Nat.pow_succ]; omega
    by_cases hin : i < n
    · simp only [hin, ↓reduceIte]
      rw [testBit_add_mul_two_pow (varTTFast_lt i n)]
      by_cases hxn : x < 2 ^ n
      · simp only [hxn, ↓reduceIte]
        exact ih x hin hxn
      · simp only [hxn, ↓reduceIte]
        have hx' : x - 2 ^ n < 2 ^ n := by omega
        rw [ih (x - 2 ^ n) hin hx']
        have hsub : n = i + (n - i) := by omega
        have hp2 : 2 ^ n = 2 ^ i * 2 ^ (n - i) := by rw [← Nat.pow_add, ← hsub]
        have hni : n - i ≥ 1 := by omega
        have heven : 2 ∣ 2 ^ (n - i) := by
          have : n - i = (n - i - 1) + 1 := by omega
          rw [this, Nat.pow_succ]; exact Nat.dvd_mul_left 2 _
        obtain ⟨q, hq⟩ := heven
        have hmul : 2 ^ n = 2 ^ i * (2 * q) := by rw [hp2, hq]
        have hxge : 2 ^ n ≤ x := by omega
        have heq : x = (x - 2 ^ n) + 2 ^ n := by omega
        have hdiv : x / 2 ^ i = (x - 2 ^ n) / 2 ^ i + 2 * q := by
          calc x / 2 ^ i = ((x - 2 ^ n) + 2 ^ n) / 2 ^ i := by rw [← heq]
            _ = ((x - 2 ^ n) + 2 ^ i * (2 * q)) / 2 ^ i := by rw [hmul]
            _ = (x - 2 ^ n) / 2 ^ i + 2 * q := Nat.add_mul_div_left _ _ (two_pow_pos i)
        rw [Nat.testBit_eq_decide_div_mod_eq, Nat.testBit_eq_decide_div_mod_eq, hdiv,
          Nat.add_mul_mod_self_left]
    · simp only [hin, ↓reduceIte]
      have hieq : i = n := by omega
      subst hieq
      simp only [↓reduceIte]
      have hzero : (0 : Nat) < 2 ^ (2 ^ i) := two_pow_pos (2 ^ i)
      rw [← Nat.zero_add ((2 ^ (2 ^ i) - 1) * 2 ^ (2 ^ i)), testBit_add_mul_two_pow hzero]
      by_cases hxi : x < 2 ^ i
      · simp only [hxi, ↓reduceIte, Nat.testBit_eq_decide_div_mod_eq, Nat.zero_div, Nat.zero_mod,
          Nat.div_eq_of_lt hxi]
      · simp only [hxi, ↓reduceIte]
        have hsub_lt : x - 2 ^ i < 2 ^ i := by omega
        rw [testBit_two_pow_sub_one (2 ^ i) (x - 2 ^ i) hsub_lt]
        exact (testBit_ge_two_pow (by omega) hx).symm

private theorem wireXorNat_testBit (x : Nat) :
    ∀ (ws : List Nat) (mask acc : Nat),
      (wireXorNat ws mask acc).testBit x = wireXorBool (ws.map (fun w => w.testBit x)) mask (acc.testBit x)
  | [], _, _ => by simp [wireXorNat, wireXorBool]
  | w :: ws, mask, acc => by
    unfold wireXorNat wireXorBool
    by_cases hm : mask == 0
    · simp [hm]
    · simp only [hm, Bool.false_eq_true, ↓reduceIte, List.map_cons]
      have ih := wireXorNat_testBit x ws (mask / 2) (if mask % 2 == 1 then acc ^^^ w else acc)
      rw [ih]
      by_cases hb : (mask % 2 == 1) = true
      · simp only [hb, ↓reduceIte, Nat.testBit_xor]
      · simp only [hb, Bool.false_eq_true, ↓reduceIte]
termination_by ws _ _ => ws.length

private theorem evalVecWires_map_testBit (x : Nat) :
    ∀ (gs : List AndGate) (ws : List Nat),
      (evalVecWires ws gs).map (fun w => w.testBit x) =
        evalPointwiseWires (ws.map (fun w => w.testBit x)) gs
  | [], ws => by simp [evalVecWires, evalPointwiseWires]
  | g :: gs, ws => by
    unfold evalVecWires evalPointwiseWires
    dsimp only
    have ih := evalVecWires_map_testBit x gs
      (ws ++ [wireXorNat ws g.lhsMask 0 &&& wireXorNat ws g.rhsMask 0])
    rw [ih]
    have hmap : (ws ++ [wireXorNat ws g.lhsMask 0 &&& wireXorNat ws g.rhsMask 0]).map (fun w => w.testBit x) =
        ws.map (fun w => w.testBit x) ++
          [wireXorBool (ws.map (fun w => w.testBit x)) g.lhsMask false &&
           wireXorBool (ws.map (fun w => w.testBit x)) g.rhsMask false] := by
      rw [List.map_append]
      congr 1
      simp only [List.map_cons, List.map_nil, Nat.testBit_and]
      rw [wireXorNat_testBit x ws g.lhsMask 0, wireXorNat_testBit x ws g.rhsMask 0, testBit_zero]
    rw [hmap]

theorem evalVecOutputs_eq_pointwise (c : VecMcCircuit) (x : Nat) (hx : x < 2 ^ c.numInputs) :
    (evalVecOutputs c).map (fun t => t.testBit x) = evalMcPointwise c x := by
  unfold evalVecOutputs evalMcPointwise
  rw [List.map_map]
  have hinit : (initVecWires c.numInputs).map (fun w => w.testBit x) = initPointwiseWires c.numInputs x := by
    unfold initVecWires initPointwiseWires
    simp only [List.map_cons, List.map_map, testBit_two_pow_sub_one (2 ^ c.numInputs) x hx]
    congr 1
    apply List.map_congr_left
    intro i hi
    have hi' : i < c.numInputs := List.mem_range.mp hi
    exact varTTFast_testBit c.numInputs i x hi' hx
  have hw := evalVecWires_map_testBit x c.gates (initVecWires c.numInputs)
  rw [hinit] at hw
  apply List.map_congr_left
  intro om _
  dsimp only [Function.comp_def]
  rw [wireXorNat_testBit x (evalVecWires (initVecWires c.numInputs) c.gates) om 0, testBit_zero, hw]

theorem cert_of_vec {c : VecMcCircuit} {targetTTs : List Nat}
    (hEq : evalVecOutputs c = targetTTs) :
    ∀ x : Fin (2 ^ c.numInputs), evalMcPointwise c x.val = targetTTs.map (fun t => t.testBit x.val) := by
  intro x
  rw [← evalVecOutputs_eq_pointwise c x.val x.isLt, hEq]

def circuit_GIFT_4bit : VecMcCircuit where
  numInputs := 4
  gates := [⟨2, 10⟩, ⟨16, 38⟩, ⟨62, 66⟩, ⟨38, 116⟩]
  outMasks := [0x11b, 0x13c, 0x1c8, 0x42]

theorem cert_GIFT_4bit :
    isWellFormedCircuit circuit_GIFT_4bit = true ∧
      circuit_GIFT_4bit.gates.length = 4 ∧
      circuitAndDepth circuit_GIFT_4bit = 3 ∧
      (∀ x : Fin (2 ^ 4),
        evalMcPointwise circuit_GIFT_4bit x.val = ([0x1ee1, 0x8d72, 0x9a3c, 0xc6aa] : List Nat).map (fun t => t.testBit x.val)) := by
  have hwf : isWellFormedCircuit circuit_GIFT_4bit = true := by decide
  have hd : circuitAndDepth circuit_GIFT_4bit = 3 := by decide
  have hvec : evalVecOutputs circuit_GIFT_4bit = [0x1ee1, 0x8d72, 0x9a3c, 0xc6aa] := by decide
  exact ⟨hwf, rfl, hd, cert_of_vec hvec⟩

def circuit_RECTANGLE_4bit : VecMcCircuit where
  numInputs := 4
  gates := [⟨2, 6⟩, ⟨4, 16⟩, ⟨52, 76⟩, ⟨70, 122⟩]
  outMasks := [0x38, 0x4f, 0xff, 0x114]

theorem cert_RECTANGLE_4bit :
    isWellFormedCircuit circuit_RECTANGLE_4bit = true ∧
      circuit_RECTANGLE_4bit.gates.length = 4 ∧
      circuitAndDepth circuit_RECTANGLE_4bit = 2 ∧
      (∀ x : Fin (2 ^ 4),
        evalMcPointwise circuit_RECTANGLE_4bit x.val = ([0x2dd2, 0xa569, 0x6867, 0x39ac] : List Nat).map (fun t => t.testBit x.val)) := by
  have hwf : isWellFormedCircuit circuit_RECTANGLE_4bit = true := by decide
  have hd : circuitAndDepth circuit_RECTANGLE_4bit = 2 := by decide
  have hvec : evalVecOutputs circuit_RECTANGLE_4bit = [0x2dd2, 0xa569, 0x6867, 0x39ac] := by decide
  exact ⟨hwf, rfl, hd, cert_of_vec hvec⟩

def circuit_Piccolo_4bit : VecMcCircuit where
  numInputs := 4
  gates := [⟨8, 12⟩, ⟨52, 60⟩, ⟨10, 58⟩, ⟨26, 52⟩]
  outMasks := [0x104, 0x189, 0x35, 0x67]

theorem cert_Piccolo_4bit :
    isWellFormedCircuit circuit_Piccolo_4bit = true ∧
      circuit_Piccolo_4bit.gates.length = 4 ∧
      circuitAndDepth circuit_Piccolo_4bit = 2 ∧
      (∀ x : Fin (2 ^ 4),
        evalMcPointwise circuit_Piccolo_4bit x.val = ([0xcd94, 0x1e1d, 0xfc03, 0xaaa5] : List Nat).map (fun t => t.testBit x.val)) := by
  have hwf : isWellFormedCircuit circuit_Piccolo_4bit = true := by decide
  have hd : circuitAndDepth circuit_Piccolo_4bit = 2 := by decide
  have hvec : evalVecOutputs circuit_Piccolo_4bit = [0xcd94, 0x1e1d, 0xfc03, 0xaaa5] := by decide
  exact ⟨hwf, rfl, hd, cert_of_vec hvec⟩

def circuit_SKINNY64_4bit : VecMcCircuit where
  numInputs := 4
  gates := [⟨8, 12⟩, ⟨52, 60⟩, ⟨10, 58⟩, ⟨26, 52⟩]
  outMasks := [0x104, 0x188, 0x35, 0x67]

theorem cert_SKINNY64_4bit :
    isWellFormedCircuit circuit_SKINNY64_4bit = true ∧
      circuit_SKINNY64_4bit.gates.length = 4 ∧
      circuitAndDepth circuit_SKINNY64_4bit = 2 ∧
      (∀ x : Fin (2 ^ 4),
        evalMcPointwise circuit_SKINNY64_4bit x.val = ([0xcd94, 0xe1e2, 0xfc03, 0xaaa5] : List Nat).map (fun t => t.testBit x.val)) := by
  have hwf : isWellFormedCircuit circuit_SKINNY64_4bit = true := by decide
  have hd : circuitAndDepth circuit_SKINNY64_4bit = 2 := by decide
  have hvec : evalVecOutputs circuit_SKINNY64_4bit = [0xcd94, 0xe1e2, 0xfc03, 0xaaa5] := by decide
  exact ⟨hwf, rfl, hd, cert_of_vec hvec⟩

def circuit_Serpent_S0_4bit : VecMcCircuit where
  numInputs := 4
  gates := [⟨18, 20⟩, ⟨16, 18⟩, ⟨84, 120⟩, ⟨28, 54⟩]
  outMasks := [0x17f, 0x107, 0x1c0, 0x4e]

theorem cert_Serpent_S0_4bit :
    isWellFormedCircuit circuit_Serpent_S0_4bit = true ∧
      circuit_Serpent_S0_4bit.gates.length = 4 ∧
      circuitAndDepth circuit_Serpent_S0_4bit = 2 ∧
      (∀ x : Fin (2 ^ 4),
        evalMcPointwise circuit_Serpent_S0_4bit x.val = ([0x52cd, 0x19b5, 0x9764, 0xc396] : List Nat).map (fun t => t.testBit x.val)) := by
  have hwf : isWellFormedCircuit circuit_Serpent_S0_4bit = true := by decide
  have hd : circuitAndDepth circuit_Serpent_S0_4bit = 2 := by decide
  have hvec : evalVecOutputs circuit_Serpent_S0_4bit = [0x52cd, 0x19b5, 0x9764, 0xc396] := by decide
  exact ⟨hwf, rfl, hd, cert_of_vec hvec⟩

end Flow.SboxCertBundle
