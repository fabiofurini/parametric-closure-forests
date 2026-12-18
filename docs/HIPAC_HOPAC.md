# HIPaC, HOPaC and HPaC: new implementations (December 2026)

HIPaC (in-forests), HOPaC (out-forests) and HPaC (any forest) are the heap-based
Peel-and-Contract algorithms of [DFL26]. After an audit of the code on 17 December 2026
their implementations were rewritten. This page documents what was slow in v0.4.0, what
changed, how it was checked, and how the new codes compare with v0.4.0 and with
[KPR](KPR.md) on the official instances.

**Summary.**

| | v0.4.0 | now | against KPR (official instances, Section 8) |
|---|---|---|---|
| HIPaC / HOPaC | Θ(n²) time and memory on adversarial inputs | O(n log n), same greedy choices | **1.8× / 1.6× faster** (E) |
| HIPaC-local / HOPaC-local (new) | – | same contractions, selected bottom-up | **3.2× / 2.6× faster** (E); 2.6× / 4.2× at n = 2·10⁶ (Section 9) |
| HPaC | Θ(n²) visits on stars; large constants | same greedy choices, 1.4–1.9× faster than v0.4.0 (3.4× on stars) | 1.4–2× slower on mixed forests |
| HPaC-PD (new) | – | primal-dual local rule plus HPaC steps | **1.4× faster on stars**; 1.3–2× slower on the other mixed forests |

All codes return the same closure layers as KPR on every instance tested (Section 6). The
v0.4.0 release cited in the paper is not modified; the new codes are in `main`.

## 1. HIPaC/HOPaC in v0.4.0: two quadratic loops

HIPaC repeatedly takes the block of maximum ratio P/W. If the block has no live successor
it is peeled as a closure layer; otherwise it is contracted into the block of its
successor. HOPaC is the dual (minimum ratio, predecessor). For L2 isotonic regression on a
rooted tree this is the minimum violator algorithm of Thompson [Tho62, §6, Theorem 6]: the
vertex of globally minimum value is pooled with its parent, or fixed if it is the root.
[PX99] reports it as O(n²); with a heap and the representation of Section 2 it is
O(n log n), as for Horn's rule in scheduling [Hor72]. In v0.4.0 every contraction of a
block u into a block v did two things whose cost is not bounded by the heap operations:

1. **It copied the member vector of u into v.** On a path contracted from one end (path
   0 → 1 → … → n−1, profits 2n, …, n+1, unit weights) this copies 1 + 2 + … + (n−1)
   vertex ids, and the vectors of dead blocks stay allocated: Θ(n²) time and Θ(n²) memory.
2. **It rewrote the arcs of all neighbours of u** (all predecessors for HIPaC, all
   successors for HOPaC) to point to v. With k leaves of very low profit hanging from the
   first vertex of a path of k vertices, every contraction along the path rewrites the
   arcs of the same k leaves: k(k−1) rewrites, each a set operation.

The proof of the O(n log n) bound in [DFL26] (`prop:heaped_algorithm_complexity`) counts
the heap operations but not the rewriting loop of the pseudocode (`alg:in-tree`). The bound
holds for the algorithm, but only with a representation in which that loop is not needed:
the one below.

## 2. HIPaC/HOPaC: new data structures, same greedy choices

Shared implementation for both orientations:
[`src/internal/specialized_pac.hpp`](../src/internal/specialized_pac.hpp).

- **Blocks as union-find** (union by size, path compression). The root of each set stores
  the live representative of the block, or the layer it was peeled into.
- **No arc is rewritten.** A block with representative r is the subtree hanging from r,
  so its unique outgoing arc (HIPaC) or incoming arc (HOPaC) is the original arc of r.
  When a block is taken from the heap, its neighbour block is found with one `find`.
- **Indexed 4-ary heap** with one item per live block. The key of the absorbing block is
  updated in place, so there are no stale entries.
- **Fast exact comparisons.** Each item stores P/W as a double. Two doubles that differ by
  more than 10⁻¹² in relative terms decide the order. Otherwise the exact 128-bit cross
  product decides, then the smaller vertex. With |P|, W ≤ 2⁶² (guaranteed by
  `validate_instance`) the relative error of the double is below 4·2⁻⁵³. The order is
  therefore exactly the order of the rational ratios, and the greedy choices are those of
  v0.4.0.
- **Output by counting.** A peeled block records its layer at its union-find root. At the
  end every vertex is placed in its layer in increasing order, so the layers come out
  sorted with no further pass.

Cost: n extractions, at most n − 1 in-place key updates, O(n α(n)) for union-find:
**O(n log n) time and O(n) space.**

## 3. HIPaC-local and HOPaC-local: the same contractions, selected bottom-up

[`src/internal/specialized_local.hpp`](../src/internal/specialized_local.hpp), algorithms
`hipac_local` and `hopac_local`.

The closure layers are the level sets, by decreasing value, of the unique weighted
isotonic regression θ of the ratios r = p/w, with θ<sub>x</sub> ≤ θ<sub>y</sub> for every
arc x → y. HIPaC contracts a block into its successor block when the block has the
globally maximum ratio. The global maximum is not needed.

Any order of contractions gives the same layers, as long as every contraction merges two
blocks that lie in the same level set of θ. HIPaC ensures this by always taking the global
maximum. The bottom-up order below ensures it too: it is algorithm IRT-BIN of Pardalos and
Xue for L2 isotonic regression on rooted trees with positive weights [PX99, Fig. 2 and
Theorem 3.1], which they introduce to improve on Thompson's O(n²) global rule. At a vertex
v it merges, among the open blocks below v, the one
of largest ratio into the block of v, while that ratio is larger than the ratio of v's
block. For an in-forest the tree is rooted at the vertices without successor and
θ<sub>child</sub> ≤ θ<sub>parent</sub>. An out-forest is the dual: roots without
predecessor, smallest ratio first. Correctness is the correctness of [PX99]. The layers
are also checked against HIPaC, HOPaC, HPaC and KPR on every instance (Section 6).

**Algorithm.**
- Vertices are processed children before parents. Every subtree keeps its open blocks in
  a pairing heap, stored in flat arrays.
- At vertex v the heaps of its children are melded. The best open block is contracted into
  the block of v while it beats it.
- Blocks never contracted are never extracted from a heap: at the end they are sorted
  once by ratio.

Cost: O(n log n) time, O(n) space. Most heaps are small, so the work stays in cache, while
HIPaC and KPR touch one global structure of size n at every step. This order of
selection is the one of Pardalos and Xue [PX99], who use binomial heaps; here they are
pairing heaps. The contraction rule is that of HIPaC/HOPaC.

## 4. HPaC: why it was slow, and the constant-factor fixes

HPaC ([`src/hpac_bounded.cpp`](../src/hpac_bounded.cpp)) handles any orientation. It keeps
the closure sums S<sub>x</sub> = (P(F<sub>x</sub>), W(F<sub>x</sub>)) of every vertex. At
every step it takes the best of:
- the wings (S<sub>u</sub> − S<sub>v</sub>) of the arcs u → v;
- the final blocks.

A peel or a contraction changes the closure sums of all ancestors of the vertex (the
vertices that reach it). HPaC therefore visits them and re-keys their incident arcs.
Instrumented runs (n = 10⁵) show two different problems:

1. **Constant factors.** On mixed paths and binary trees each step touches few objects:
   4–7 ancestors, 3–7 arcs and 2–3 heap pushes per vertex. Yet v0.4.0 was 2.5–3× slower
   than KPR. The causes:
   - a gcd for every heap key (the constructor of `Ratio`);
   - a sort and an allocation for every layer (`make_closure_layer`);
   - 128-bit comparisons everywhere;
   - lazy heaps carrying stale entries.

   **Fixed, same greedy choices:**
   - raw (P, W) keys with a double and the exact fallback of Section 2;
   - layers built by counting;
   - no allocation in the loop;
   - re-keying skipped when a touched arc keeps the same key. A peel shifts the sums of
     many vertices by the same vector, so many keys do not change: 77% on a mixed star
     with 4,000 vertices.
2. **Stars are quadratic.** Every leaf peeled out of the hub shifts the key of every arc
   of the hub, and every in-leaf of the hub is an ancestor that HPaC visits. At
   n = 20,000 this is 124 million ancestor visits and 300 million arc touches. This is a
   property of HPaC's rule, not of its code.

## 5. HPaC-PD: a primal-dual local rule

[`src/hpac_pd.cpp`](../src/hpac_pd.cpp), algorithm `hpac_pd`.

**Two local facts**, valid on every contracted instance (the blocks are again the vertices
of a forest):

- **Primal.** Let m be a block of maximum ratio.
  - If m has no successor, θ = r<sub>m</sub> on m, and m belongs to the top layer.
  - If m has exactly one successor y, then θ<sub>m</sub> = θ<sub>y</sub>, and m and y can
    be contracted.
- **Dual.** The same for a block of minimum ratio with at most one predecessor. With no
  predecessor it belongs to the bottom layer; with exactly one predecessor it can be
  contracted into it.

*Proof of the primal fact.* Every level-set component of θ has mean at most r<sub>max</sub>
= r<sub>m</sub>, so θ<sub>m</sub> ≤ r<sub>m</sub>. If m had no successor, or if
θ<sub>m</sub> < θ<sub>y</sub>, then raising θ<sub>m</sub> slightly would stay feasible (only
the arcs into m and the arc m → y constrain it) and would reduce the objective, unless
θ<sub>m</sub> = r<sub>m</sub>. In that case θ<sub>y</sub> ≤ r<sub>m</sub> = θ<sub>m</sub>
forces equality. The dual is symmetric.

*Literature.* On a rooted tree, where every vertex has at most one predecessor, the dual
fact is Theorem 6 of Thompson [Tho62]. For general partial orders, the Min-Max algorithm
of Lee [Lee83] starts from the block of minimum average. That block is a solution block if
it has no predecessor; otherwise it is pooled with the predecessor of largest average, and
the union may have to be split again. With a single predecessor no split is needed, which
is the dual rule above. HPaC-PD applies both facts on mixed forests and falls back on
HPaC steps when both are blocked. Note that "primal" and "dual" here mean the maximum and
minimum side, not primal and dual feasibility in the sense of active set methods
[BC90].

These are the rules of HIPaC and HOPaC, applied to the global extreme blocks of a mixed
forest. They need no closure sums: two indexed heaps on the blocks (maximum and minimum
ratio) and the block degrees are enough. Without closure sums a contraction keeps the id
of the endpoint with more arcs, so every arc is moved O(log n) times.

**When both rules are blocked** (the maximum block has two or more successors and the
minimum block two or more predecessors), HPaC-PD takes one exact HPaC step.
- The closure sums, the wing heap and the final heap are rebuilt from scratch at that
  moment, then maintained incrementally.
- They are dropped again once the work since the rebuild exceeds a multiple of its cost
  and a local rule applies, so every rebuild is paid for by earlier work.
- All heaps are indexed 4-ary heaps with the double keys of Section 2.

Every step is valid on the current instance, so the layers are those of HPaC and KPR.

**What it changes.**
- On stars the local rules are never blocked, and the run takes O(n log n) instead of
  Θ(n²).
- On mixed paths and binary trees the local rules are blocked in about 85% of the steps,
  even when the dual rule is tried first: the maximum block often has two outgoing arcs
  and the minimum block two incoming arcs. There HPaC-PD is essentially HPaC with indexed
  heaps, and the cost of the wings (ancestor visits) remains.

**Open question.** The key of an arc a → y is S<sub>a</sub> − S<sub>y</sub>: p<sub>a</sub>
plus the sums of the other branches leaving a. When a branch changes, all other keys
leaving a shift by the same vector. The best arc leaving a is therefore the tangent from
the moving point (W<sub>a</sub>, P<sub>a</sub>) to the convex hull of the points
(W<sub>y</sub>, P<sub>y</sub>) of its out-neighbours. Per-vertex dynamic hulls, together
with a way to skip ancestors that have a single outgoing arc, might remove the explicit
ancestor visits. That is the step still missing for a Peel-and-Contract algorithm that
beats KPR on every mixed forest.

**Update (17 December 2026, evening, under review).** A separate research note gives a
different answer to the asymptotic part of the question:
- **Static priorities.** For an arc e = (u, v), let α<sub>e</sub> be the optimal value at u
  after deleting e alone. These priorities never change during PaC, and PaC contracts e
  exactly at α<sub>e</sub>. With all α<sub>e</sub> known, PaC runs with one sorted arc list,
  a sink heap and union-find: no key updates and no ancestor visits.
- **Preprocessing.** All α<sub>e</sub> (and the head values β<sub>e</sub>) are computed in
  O(n log n) operations and O(n log n) memory:
  - an upward pass with the derivative recurrence of [KPR16];
  - a downward pass on persistent segment trees, where each arc needs one splice.
- **Checks.** The note reports 270,498 instances checked exactly, with no discrepancy.
- **Speed.** In the author's 35 local runs KPR was always faster (4.4× on mixed forests
  with n = 10⁵).

The proof and the code are not yet part of this repository. They are being read
independently before any claim is made.

**Update (18 December 2026).** An optimized implementation is now in the repository as
`static_pac`, with tests and a paired campaign against KPR on the official instances:
see [`STATIC_PAC.md`](STATIC_PAC.md). KPR stays faster on every mixed forest, path,
binary tree, star and out-forest. On in-forests the two are level.

## 6. Correctness checks

- The full `pcf_tests` suite:
  - HIPaC, HOPaC and their local versions against HPaC on 6,000 + 6,000 enumerated in- and
    out-forests with up to 11 vertices, and on 2,000 + 2,000 forests with up to 500
    vertices;
  - HPaC-PD against the enumeration oracle on 10,000 random mixed forests with up to 11
    vertices, and against PaC on 2,000 mixed forests with up to 100 vertices.
- Before the campaign:
  - HIPaC, HOPaC and the local versions on all 12,480 in-/out-forests of campaign E (seeds
    0–9, plus the seeds 0–2 test bed): same layers as the previous code;
  - new HPaC on the 1,944 mixed instances of the KPR test beds (B, C, D): same layers as
    the previous code;
  - HPaC-PD on 4,908 instances (B, C, D including the stars with n = 10⁵, E, adversarial,
    tiny): same layers as KPR.
- In the campaign of Section 8 the analysis script checks every algorithm against KPR on
  every instance.

## 7. Adversarial instances (HIPaC/HOPaC)

Generator: [`tools/generate_adversarial_specialized.py`](../tools/generate_adversarial_specialized.py)
(`path` and `leaves` families of Section 1, in-forest version for HIPaC and its dual
out-forest version for HOPaC). Driver:
[`tools/run_specialized_adversarial.sh`](../tools/run_specialized_adversarial.sh). Each
algorithm runs in its own process, so peak memory is per algorithm; median of 3
repetitions on one P-core. "new local" is HIPaC-local or HOPaC-local. Raw data:
[`results/raw_specialized/adversarial.csv`](../results/raw_specialized/adversarial.csv).

| family | algorithm | n | v0.4.0 | new | new local | KPR | v0.4.0 memory | new memory |
|---|---|---:|---:|---:|---:|---:|---:|---:|
| path in | HIPaC | 1,000 | 0.96 ms | 0.11 ms | 0.04 ms | 0.12 ms | 6 MB | 4 MB |
| path in | HIPaC | 4,000 | 12 ms | 0.54 ms | 0.18 ms | 0.58 ms | 35 MB | 4 MB |
| path in | HIPaC | 16,000 | 176 ms | 2.21 ms | 0.85 ms | 2.73 ms | 496 MB | 5 MB |
| path in | HIPaC | 32,000 | 580 ms | 3.66 ms | 1.08 ms | 4.76 ms | 1964 MB | 7 MB |
| path out | HOPaC | 1,000 | 0.80 ms | 0.11 ms | 0.04 ms | 0.10 ms | 6 MB | 4 MB |
| path out | HOPaC | 4,000 | 11 ms | 0.47 ms | 0.17 ms | 0.49 ms | 35 MB | 4 MB |
| path out | HOPaC | 16,000 | 155 ms | 1.85 ms | 0.77 ms | 2.44 ms | 496 MB | 5 MB |
| path out | HOPaC | 32,000 | 577 ms | 3.76 ms | 1.14 ms | 4.62 ms | 1964 MB | 7 MB |
| leaves in | HIPaC | 1,000 | 21 ms | 0.11 ms | 0.04 ms | 0.16 ms | 5 MB | 4 MB |
| leaves in | HIPaC | 4,000 | 371 ms | 0.54 ms | 0.22 ms | 0.72 ms | 13 MB | 4 MB |
| leaves in | HIPaC | 16,000 | 6.8 s | 2.31 ms | 1.09 ms | 3.42 ms | 131 MB | 5 MB |
| leaves in | HIPaC | 32,000 | 28.5 s | 3.79 ms | 1.55 ms | 5.69 ms | 502 MB | 7 MB |
| leaves out | HOPaC | 1,000 | 18 ms | 0.09 ms | 0.04 ms | 0.16 ms | 5 MB | 4 MB |
| leaves out | HOPaC | 4,000 | 303 ms | 0.41 ms | 0.20 ms | 0.78 ms | 13 MB | 4 MB |
| leaves out | HOPaC | 16,000 | 5.6 s | 1.85 ms | 0.86 ms | 3.92 ms | 131 MB | 5 MB |
| leaves out | HOPaC | 32,000 | 24.7 s | 3.66 ms | 1.29 ms | 8.59 ms | 502 MB | 7 MB |

All sizes (1,000 to 32,000, doubling) are in the raw data. The layer sequences of the four
codes are identical on all 24 instances. From n = 16,000 to n = 32,000 the v0.4.0 time
grows about 4× (quadratic), and its memory on the path family reaches 2 GB. The new codes
grow about 2× and stay within a few MB.

## 8. Campaign on the official instances

Script: [`tools/run_specialized_campaign.sh`](../tools/run_specialized_campaign.sh), run on
17 December 2026 at commit `82b3e68` on an Intel i5-14500T (16 GB), one P-core per lane.
Analysis: [`tools/analyze_specialized_campaign.py`](../tools/analyze_specialized_campaign.py)
(`--markdown` prints the tables below). Raw data:
[`results/raw_specialized/`](../results/raw_specialized/).

**Instances.** The official test beds of the v0.3.0 release, checked against
[`instances/manifests/`](../instances/manifests/):
- E: 4,800 in-forests and 4,800 out-forests;
- B, C: 2,400 mixed forests each;
- D: 600 paths, 600 binary trees and 600 stars (all with mixed orientations).

**Protocol** (that of the official campaigns): `pcf_benchmark` through `run_benchmark.py`,
algorithm order randomized per repetition, 300 s timeout, 8 GB memory ceiling.
- Repetitions and shuffle seeds: E 3 repetitions, seed 4; B 11 repetitions, seed 1; C 3,
  seed 2; D 3, seed 3.
- The new algorithms and KPR run in the same process (paired).
- The v0.4.0 algorithms (commit `cc541c1`) run on the same instances, at the same time, on
  other cores.
- On stars HPaC (new and v0.4.0) runs only up to n = 20,000, because it is quadratic there.

**Reading the tables.**
- Times are the geometric mean over instances of the median per instance, in ms.
- "×KPR" is the geometric mean of the per-instance ratio to KPR (below 1 means faster).
- "faster than KPR on" counts the instances where the algorithm beats KPR.
- "v0.4.0 / new" is the geometric mean of the per-instance ratio v0.4.0 / new for HIPaC,
  HOPaC or HPaC.

Every algorithm returns the same layers as KPR on every instance. No run failed or timed out.

### Summary (all sizes)

| set | instances | KPR | ours (time, ×KPR, faster than KPR on) | v0.4.0 / new |
|---|---:|---:|---|---:|
| E in-forests | 4800 | 2.40 ms | HIPaC 1.35 ms (×0.56, 4792/4800); HIPaC-local 0.739 ms (×0.31, 4800/4800) | 3.07 |
| E out-forests | 4800 | 2.44 ms | HOPaC 1.53 ms (×0.63, 4787/4800); HOPaC-local 0.937 ms (×0.38, 4800/4800) | 2.64 |
| B mixed forests | 2400 | 0.187 ms | HPaC 0.257 ms (×1.37, 423/2400); HPaC-PD 0.246 ms (×1.31, 424/2400) | 1.73 |
| C mixed forests | 2400 | 24.38 ms | HPaC 48.84 ms (×2.00, 157/2400); HPaC-PD 48.13 ms (×1.97, 26/2400) | 1.93 |
| D paths | 600 | 1.37 ms | HPaC 2.05 ms (×1.50, 4/600); HPaC-PD 1.86 ms (×1.36, 4/600) | 1.43 |
| D binary trees | 600 | 1.80 ms | HPaC 3.03 ms (×1.68, 2/600); HPaC-PD 2.82 ms (×1.56, 2/600) | 1.49 |
| D stars | 600 | 1.78 ms | HPaC 29.10 ms (×38.44, 0/480); HPaC-PD 1.30 ms (×0.73, 587/600) | 3.37 (n ≤ 20,000) |

- **In- and out-forests (E).**
  - HIPaC and HOPaC beat KPR on 4,792 and 4,787 of 4,800 instances: 1.8× and 1.6× faster
    overall.
  - The local versions beat KPR on every instance: 3.2× and 2.6× faster overall, and
    up to 3.4× at n = 10⁵.
  - The new HIPaC/HOPaC are about 3× faster than v0.4.0 on these random forests. The
    adversarial cases of Section 7 are worse for v0.4.0.
- **Mixed forests (B, C, D path and binary).**
  - The new HPaC is 1.4–1.9× faster than v0.4.0 (3.4× on stars).
  - HPaC is still 1.4–2× slower than KPR, and HPaC-PD 1.3–2× slower. The gap grows with n.
  - The cause is the ancestor visits of the wing updates (Sections 4–5).
- **Stars (D).** HPaC-PD beats KPR on 587 of 600 instances, and it runs at all sizes up to
  n = 100,000. HPaC is quadratic there and was run only up to n = 20,000: 3.4× faster
  than v0.4.0, but 382× slower than KPR at n = 20,000.

### E in-forests: HIPaC, HIPaC-local, KPR, HIPaC v0.4.0

| n | inst | KPR | HIPaC | HIPaC-local | HIPaC v0.4.0 | HIPaC/KPR | HIPaC-local/KPR | v0.4.0/HIPaC | HIPaC < KPR | HIPaC-local < KPR |
|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 100 | 240 | 0.036 | 0.022 | 0.013 | 0.088 | 0.60 | 0.35 | 4.09 | 239/240 | 240/240 |
| 200 | 240 | 0.081 | 0.045 | 0.027 | 0.132 | 0.56 | 0.33 | 2.91 | 239/240 | 240/240 |
| 300 | 240 | 0.129 | 0.071 | 0.041 | 0.198 | 0.55 | 0.32 | 2.81 | 239/240 | 240/240 |
| 400 | 240 | 0.184 | 0.100 | 0.058 | 0.288 | 0.54 | 0.32 | 2.87 | 239/240 | 240/240 |
| 500 | 240 | 0.224 | 0.125 | 0.071 | 0.332 | 0.56 | 0.32 | 2.66 | 240/240 | 240/240 |
| 600 | 240 | 0.269 | 0.151 | 0.086 | 0.400 | 0.56 | 0.32 | 2.65 | 240/240 | 240/240 |
| 700 | 240 | 0.316 | 0.178 | 0.101 | 0.467 | 0.56 | 0.32 | 2.62 | 240/240 | 240/240 |
| 800 | 240 | 0.374 | 0.208 | 0.117 | 0.538 | 0.56 | 0.31 | 2.58 | 240/240 | 240/240 |
| 900 | 240 | 0.419 | 0.238 | 0.133 | 0.563 | 0.57 | 0.32 | 2.37 | 239/240 | 240/240 |
| 1,000 | 240 | 0.469 | 0.265 | 0.148 | 0.795 | 0.57 | 0.32 | 3.00 | 237/240 | 240/240 |
| 10,000 | 240 | 5.51 | 3.00 | 1.66 | 8.76 | 0.54 | 0.30 | 2.92 | 240/240 | 240/240 |
| 20,000 | 240 | 11.80 | 6.52 | 3.52 | 20.15 | 0.55 | 0.30 | 3.09 | 240/240 | 240/240 |
| 30,000 | 240 | 18.25 | 10.04 | 5.45 | 32.13 | 0.55 | 0.30 | 3.20 | 240/240 | 240/240 |
| 40,000 | 240 | 24.99 | 13.92 | 7.32 | 46.86 | 0.56 | 0.29 | 3.37 | 240/240 | 240/240 |
| 50,000 | 240 | 32.10 | 17.99 | 9.43 | 61.32 | 0.56 | 0.29 | 3.41 | 240/240 | 240/240 |
| 60,000 | 240 | 39.78 | 22.36 | 11.65 | 76.47 | 0.56 | 0.29 | 3.42 | 240/240 | 240/240 |
| 70,000 | 240 | 46.31 | 26.34 | 13.52 | 88.64 | 0.57 | 0.29 | 3.37 | 240/240 | 240/240 |
| 80,000 | 240 | 54.62 | 31.23 | 15.79 | 107 | 0.57 | 0.29 | 3.44 | 240/240 | 240/240 |
| 90,000 | 240 | 62.89 | 35.99 | 18.13 | 127 | 0.57 | 0.29 | 3.53 | 240/240 | 240/240 |
| 100,000 | 240 | 70.87 | 40.61 | 20.34 | 148 | 0.57 | 0.29 | 3.65 | 240/240 | 240/240 |
| all | 4800 | 2.40 | 1.35 | 0.739 | 4.14 | 0.56 | 0.31 | 3.07 | 4792/4800 | 4800/4800 |

### E out-forests: HOPaC, HOPaC-local, KPR, HOPaC v0.4.0

| n | inst | KPR | HOPaC | HOPaC-local | HOPaC v0.4.0 | HOPaC/KPR | HOPaC-local/KPR | v0.4.0/HOPaC | HOPaC < KPR | HOPaC-local < KPR |
|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 100 | 240 | 0.035 | 0.022 | 0.014 | 0.063 | 0.63 | 0.40 | 2.90 | 237/240 | 240/240 |
| 200 | 240 | 0.080 | 0.048 | 0.029 | 0.130 | 0.60 | 0.37 | 2.72 | 240/240 | 240/240 |
| 300 | 240 | 0.128 | 0.076 | 0.048 | 0.197 | 0.59 | 0.38 | 2.60 | 240/240 | 240/240 |
| 400 | 240 | 0.176 | 0.106 | 0.068 | 0.261 | 0.60 | 0.39 | 2.45 | 239/240 | 240/240 |
| 500 | 240 | 0.231 | 0.141 | 0.089 | 0.330 | 0.61 | 0.39 | 2.34 | 239/240 | 240/240 |
| 600 | 240 | 0.274 | 0.169 | 0.107 | 0.406 | 0.62 | 0.39 | 2.40 | 240/240 | 240/240 |
| 700 | 240 | 0.325 | 0.202 | 0.127 | 0.466 | 0.62 | 0.39 | 2.30 | 240/240 | 240/240 |
| 800 | 240 | 0.383 | 0.236 | 0.150 | 0.554 | 0.62 | 0.39 | 2.35 | 240/240 | 240/240 |
| 900 | 240 | 0.405 | 0.252 | 0.158 | 0.627 | 0.62 | 0.39 | 2.49 | 239/240 | 240/240 |
| 1,000 | 240 | 0.490 | 0.304 | 0.190 | 0.729 | 0.62 | 0.39 | 2.39 | 235/240 | 240/240 |
| 10,000 | 240 | 5.77 | 3.63 | 2.23 | 8.50 | 0.63 | 0.39 | 2.34 | 240/240 | 240/240 |
| 20,000 | 240 | 12.13 | 7.69 | 4.67 | 19.03 | 0.63 | 0.39 | 2.47 | 240/240 | 240/240 |
| 30,000 | 240 | 18.97 | 12.05 | 7.36 | 31.63 | 0.64 | 0.39 | 2.63 | 240/240 | 240/240 |
| 40,000 | 240 | 25.83 | 16.51 | 9.82 | 45.23 | 0.64 | 0.38 | 2.74 | 240/240 | 240/240 |
| 50,000 | 240 | 33.18 | 21.34 | 12.72 | 59.51 | 0.64 | 0.38 | 2.79 | 239/240 | 240/240 |
| 60,000 | 240 | 40.73 | 26.35 | 15.64 | 76.68 | 0.65 | 0.38 | 2.91 | 240/240 | 240/240 |
| 70,000 | 240 | 48.27 | 31.35 | 18.16 | 91.51 | 0.65 | 0.38 | 2.92 | 240/240 | 240/240 |
| 80,000 | 240 | 56.46 | 36.73 | 21.12 | 110 | 0.65 | 0.37 | 2.98 | 240/240 | 240/240 |
| 90,000 | 240 | 63.19 | 41.14 | 23.72 | 128 | 0.65 | 0.38 | 3.12 | 239/240 | 240/240 |
| 100,000 | 240 | 73.26 | 47.77 | 27.26 | 151 | 0.65 | 0.37 | 3.17 | 240/240 | 240/240 |
| all | 4800 | 2.44 | 1.53 | 0.937 | 4.05 | 0.63 | 0.38 | 2.64 | 4787/4800 | 4800/4800 |

### B mixed forests (11 repetitions): HPaC, HPaC-PD, KPR, HPaC v0.4.0

| n | inst | KPR | HPaC | HPaC-PD | HPaC v0.4.0 | HPaC/KPR | HPaC-PD/KPR | v0.4.0/HPaC | HPaC < KPR | HPaC-PD < KPR |
|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 100 | 240 | 0.026 | 0.035 | 0.033 | 0.060 | 1.34 | 1.27 | 1.72 | 58/240 | 54/240 |
| 200 | 240 | 0.076 | 0.102 | 0.097 | 0.161 | 1.33 | 1.27 | 1.59 | 43/240 | 43/240 |
| 300 | 240 | 0.128 | 0.169 | 0.163 | 0.280 | 1.32 | 1.28 | 1.66 | 42/240 | 44/240 |
| 400 | 240 | 0.176 | 0.236 | 0.228 | 0.403 | 1.34 | 1.30 | 1.71 | 40/240 | 42/240 |
| 500 | 240 | 0.223 | 0.301 | 0.292 | 0.522 | 1.35 | 1.31 | 1.73 | 40/240 | 40/240 |
| 600 | 240 | 0.271 | 0.371 | 0.360 | 0.652 | 1.37 | 1.33 | 1.76 | 40/240 | 40/240 |
| 700 | 240 | 0.317 | 0.441 | 0.422 | 0.788 | 1.39 | 1.33 | 1.79 | 40/240 | 40/240 |
| 800 | 240 | 0.367 | 0.522 | 0.493 | 0.937 | 1.42 | 1.34 | 1.79 | 40/240 | 41/240 |
| 900 | 240 | 0.410 | 0.589 | 0.557 | 1.07 | 1.44 | 1.36 | 1.82 | 40/240 | 40/240 |
| 1,000 | 240 | 0.415 | 0.595 | 0.562 | 1.03 | 1.43 | 1.35 | 1.74 | 40/240 | 40/240 |
| all | 2400 | 0.187 | 0.257 | 0.246 | 0.445 | 1.37 | 1.31 | 1.73 | 423/2400 | 424/2400 |

### C mixed forests: HPaC, HPaC-PD, KPR, HPaC v0.4.0

| n | inst | KPR | HPaC | HPaC-PD | HPaC v0.4.0 | HPaC/KPR | HPaC-PD/KPR | v0.4.0/HPaC | HPaC < KPR | HPaC-PD < KPR |
|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 10,000 | 240 | 5.07 | 8.41 | 8.22 | 16.24 | 1.66 | 1.62 | 1.93 | 40/240 | 14/240 |
| 20,000 | 240 | 10.81 | 19.13 | 18.60 | 35.68 | 1.77 | 1.72 | 1.86 | 35/240 | 10/240 |
| 30,000 | 240 | 16.59 | 31.11 | 30.55 | 58.03 | 1.88 | 1.84 | 1.87 | 39/240 | 2/240 |
| 40,000 | 240 | 23.00 | 44.11 | 44.03 | 83.04 | 1.92 | 1.91 | 1.88 | 21/240 | 0/240 |
| 50,000 | 240 | 27.68 | 55.70 | 54.71 | 110 | 2.01 | 1.98 | 1.97 | 10/240 | 0/240 |
| 60,000 | 240 | 30.20 | 63.04 | 62.16 | 128 | 2.09 | 2.06 | 2.02 | 12/240 | 0/240 |
| 70,000 | 240 | 36.18 | 76.49 | 76.03 | 146 | 2.11 | 2.10 | 1.90 | 0/240 | 0/240 |
| 80,000 | 240 | 42.06 | 91.17 | 90.47 | 173 | 2.17 | 2.15 | 1.90 | 0/240 | 0/240 |
| 90,000 | 240 | 43.82 | 97.09 | 95.35 | 200 | 2.22 | 2.18 | 2.06 | 0/240 | 0/240 |
| 100,000 | 240 | 63.60 | 147 | 146 | 281 | 2.31 | 2.29 | 1.91 | 0/240 | 0/240 |
| all | 2400 | 24.38 | 48.84 | 48.13 | 94.29 | 2.00 | 1.97 | 1.93 | 157/2400 | 26/2400 |

### D paths

| n | inst | KPR | HPaC | HPaC-PD | HPaC v0.4.0 | HPaC/KPR | HPaC-PD/KPR | v0.4.0/HPaC | HPaC < KPR | HPaC-PD < KPR |
|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 100 | 60 | 0.040 | 0.045 | 0.047 | 0.074 | 1.12 | 1.17 | 1.65 | 3/60 | 3/60 |
| 200 | 60 | 0.077 | 0.098 | 0.092 | 0.148 | 1.27 | 1.20 | 1.52 | 1/60 | 1/60 |
| 500 | 60 | 0.204 | 0.272 | 0.262 | 0.396 | 1.33 | 1.28 | 1.46 | 0/60 | 0/60 |
| 1,000 | 60 | 0.418 | 0.571 | 0.522 | 0.817 | 1.36 | 1.25 | 1.43 | 0/60 | 0/60 |
| 2,000 | 60 | 0.821 | 1.20 | 1.05 | 1.75 | 1.46 | 1.28 | 1.45 | 0/60 | 0/60 |
| 5,000 | 60 | 2.15 | 3.20 | 2.80 | 4.60 | 1.49 | 1.30 | 1.44 | 0/60 | 0/60 |
| 10,000 | 60 | 4.53 | 6.87 | 6.00 | 9.50 | 1.52 | 1.33 | 1.38 | 0/60 | 0/60 |
| 20,000 | 60 | 9.35 | 15.14 | 13.14 | 20.44 | 1.62 | 1.41 | 1.35 | 0/60 | 0/60 |
| 50,000 | 60 | 24.18 | 47.31 | 40.73 | 59.58 | 1.96 | 1.68 | 1.26 | 0/60 | 0/60 |
| 100,000 | 60 | 48.57 | 104 | 87.86 | 142 | 2.15 | 1.81 | 1.37 | 0/60 | 0/60 |
| all | 600 | 1.37 | 2.05 | 1.86 | 2.93 | 1.50 | 1.36 | 1.43 | 4/600 | 4/600 |

### D binary trees

| n | inst | KPR | HPaC | HPaC-PD | HPaC v0.4.0 | HPaC/KPR | HPaC-PD/KPR | v0.4.0/HPaC | HPaC < KPR | HPaC-PD < KPR |
|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 100 | 60 | 0.047 | 0.064 | 0.063 | 0.105 | 1.35 | 1.34 | 1.66 | 2/60 | 2/60 |
| 200 | 60 | 0.099 | 0.146 | 0.139 | 0.229 | 1.48 | 1.41 | 1.56 | 0/60 | 0/60 |
| 500 | 60 | 0.269 | 0.391 | 0.377 | 0.619 | 1.45 | 1.40 | 1.58 | 0/60 | 0/60 |
| 1,000 | 60 | 0.552 | 0.849 | 0.816 | 1.31 | 1.54 | 1.48 | 1.55 | 0/60 | 0/60 |
| 2,000 | 60 | 1.13 | 1.80 | 1.69 | 2.76 | 1.60 | 1.50 | 1.53 | 0/60 | 0/60 |
| 5,000 | 60 | 2.89 | 4.76 | 4.32 | 7.17 | 1.65 | 1.49 | 1.51 | 0/60 | 0/60 |
| 10,000 | 60 | 5.97 | 10.13 | 9.00 | 14.80 | 1.70 | 1.51 | 1.46 | 0/60 | 0/60 |
| 20,000 | 60 | 12.48 | 22.46 | 20.07 | 31.48 | 1.80 | 1.61 | 1.40 | 0/60 | 0/60 |
| 50,000 | 60 | 32.20 | 67.00 | 60.06 | 92.31 | 2.08 | 1.87 | 1.38 | 0/60 | 0/60 |
| 100,000 | 60 | 66.86 | 164 | 148 | 220 | 2.45 | 2.22 | 1.35 | 0/60 | 0/60 |
| all | 600 | 1.80 | 3.03 | 2.82 | 4.54 | 1.68 | 1.56 | 1.49 | 2/600 | 2/600 |

### D stars (HPaC and HPaC v0.4.0 only up to n = 20,000)

| n | inst | KPR | HPaC | HPaC-PD | HPaC v0.4.0 | HPaC/KPR | HPaC-PD/KPR | v0.4.0/HPaC | HPaC < KPR | HPaC-PD < KPR |
|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 100 | 60 | 0.036 | 0.179 | 0.030 | 0.401 | 5.05 | 0.84 | 2.24 | 0/60 | 53/60 |
| 200 | 60 | 0.081 | 0.511 | 0.059 | 1.62 | 6.31 | 0.73 | 3.18 | 0/60 | 57/60 |
| 500 | 60 | 0.240 | 2.80 | 0.155 | 10.72 | 11.64 | 0.65 | 3.84 | 0/60 | 60/60 |
| 1,000 | 60 | 0.522 | 15.09 | 0.351 | 46.69 | 28.90 | 0.67 | 3.09 | 0/60 | 60/60 |
| 2,000 | 60 | 1.11 | 50.05 | 0.725 | 193 | 44.99 | 0.65 | 3.86 | 0/60 | 60/60 |
| 5,000 | 60 | 3.00 | 306 | 2.02 | 1252 | 102.00 | 0.67 | 4.09 | 0/60 | 60/60 |
| 10,000 | 60 | 6.47 | 1642 | 4.45 | 5246 | 253.61 | 0.69 | 3.20 | 0/60 | 60/60 |
| 20,000 | 60 | 13.81 | 5281 | 9.97 | 20630 | 382.43 | 0.72 | 3.91 | 0/60 | 60/60 |
| 50,000 | 60 | 37.55 | – | 30.48 | – | – | 0.81 | – | – | 60/60 |
| 100,000 | 60 | 81.03 | – | 71.10 | – | – | 0.88 | – | – | 57/60 |
| all | 600 | 1.78 | 29.10 | 1.30 | 98.04 | 38.44 | 0.73 | 3.37 | 0/480 | 587/600 |

On stars the new HPaC is 3.4× faster than v0.4.0 overall (5.3 s against 20.6 s at
n = 20,000), but both are quadratic. HPaC-PD needs 10 ms there.

## 9. Scaling beyond the official sizes

Random recursive trees: vertex v ≥ 1 gets a parent uniformly among 0, …, v − 1, profits
in [−1000, 1000], weights in [1, 100]
([`tools/generate_random_recursive_forest.py`](../tools/generate_random_recursive_forest.py),
seed 0). The in-tree (columns 2–4) and the out-tree (columns 5–7) share the same parents.
All algorithms run in the same process, median of 3 repetitions in random order, on one
P-core ([`tools/run_scaling_specialized.sh`](../tools/run_scaling_specialized.sh); raw data
[`results/raw_specialized/scaling.csv`](../results/raw_specialized/scaling.csv)). The runs
shared the machine with the last lanes of the campaign. (×) is the ratio to KPR on the
same instance. The layers are identical for all algorithms.

| n | KPR | HIPaC | HIPaC-local | KPR | HOPaC | HOPaC-local |
|---:|---:|---:|---:|---:|---:|---:|
| 10,000 | 4.72 ms | 2.89 ms (×0.61) | 1.63 ms (×0.35) | 7.86 ms | 3.78 ms (×0.48) | 2.62 ms (×0.33) |
| 100,000 | 56.2 ms | 38.0 ms (×0.68) | 19.5 ms (×0.35) | 94.3 ms | 47.9 ms (×0.51) | 29.4 ms (×0.31) |
| 1,000,000 | 720.2 ms | 627.4 ms (×0.87) | 274.2 ms (×0.38) | 1.66 s | 782.2 ms (×0.47) | 417.7 ms (×0.25) |
| 2,000,000 | 1.55 s | 1.43 s (×0.92) | 590.7 ms (×0.38) | 3.91 s | 1.76 s (×0.45) | 930.4 ms (×0.24) |

- Global HIPaC/HOPaC are memory-bound at large n: every step touches the global heap and
  the union-find in random order. HIPaC's advantage over KPR shrinks from 0.61× to 0.92×.
- The local versions keep a constant ratio of about 0.35× (in) and 0.25–0.33× (out). They
  scale better than both the global versions and KPR.

## References

- [DFL26] V. Dose, F. Furini, M. Locatelli. *Parametric maximum closure on precedence
  forests.* [arXiv:2606.22018](https://arxiv.org/abs/2606.22018), 2026.
- [KPR16] V. Kolmogorov, T. Pock, M. Rolinek. *Total variation on a tree.* SIAM Journal on
  Imaging Sciences 9(2):605–636, 2016.
  [doi:10.1137/15M1010257](https://doi.org/10.1137/15M1010257).
- [PX99] P. M. Pardalos, G. Xue. *Algorithms for a class of isotonic regression problems.*
  Algorithmica 23:211–222, 1999.
  [doi:10.1007/PL00009258](https://doi.org/10.1007/PL00009258).
- [Tho62] W. A. Thompson Jr. *The problem of negative estimates of variance components.*
  Annals of Mathematical Statistics 33:273–289, 1962.
  [doi:10.1214/aoms/1177704731](https://doi.org/10.1214/aoms/1177704731). §6: minimum
  violator algorithm for rooted trees.
- [Lee83] C.-I. C. Lee. *The min-max algorithm and isotonic regression.* Annals of
  Statistics 11:467–477, 1983.
  [doi:10.1214/aos/1176346153](https://doi.org/10.1214/aos/1176346153).
- [BC90] M. J. Best, N. Chakravarti. *Active set algorithms for isotonic regression; a
  unifying framework.* Mathematical Programming 47:425–439, 1990.
  [doi:10.1007/BF01580873](https://doi.org/10.1007/BF01580873). Total orders only.
- [Hor72] W. A. Horn. *Single-machine job sequencing with treelike precedence ordering and
  linear delay penalties.* SIAM Journal on Applied Mathematics 23:189–202, 1972.
  [doi:10.1137/0123021](https://doi.org/10.1137/0123021).
