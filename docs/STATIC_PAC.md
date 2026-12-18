# Static PaC — Peel-and-Contract with static priorities

**Static PaC** (`--algorithm static_pac`, [`src/static_pac.cpp`](../src/static_pac.cpp),
function `compute_static_pac`) computes the same object as every other algorithm in this
repository: the complete sequence of closure layers of a parametric maximum-closure
instance on a directed forest, with exact rational thresholds. It makes the same
contractions and peels as PaC, but it computes the priority of every arc once, before
the schedule starts. No priority changes afterwards.

It was added in December 2026, after release v0.4.0. The invariance result on which it
rests (Part 1) belongs to a manuscript in preparation, still under review by its
authors. The implementation is checked independently of that proof (Part 2).

```bash
build/pcf_solve --instance instances/mixed_tree.pcf --algorithm static_pac
```

This page has three parts:
1. the algorithm;
2. the correctness checks;
3. the comparison with KPR ([`KPR.md`](KPR.md)): a paired campaign on the official
   instances and a scaling run up to $10^6$ vertices.

Notation follows the rest of the repository: vertex $v$ has integral profit $p_v$ and
integral weight $w_v>0$. An arc $(u,v)$ means $x_u\le x_v$: if $u$ is in the closure, so
is $v$. The threshold $\theta_v$ of $v$ is the ratio $P/W$ of the closure layer that
contains it.

---

## Part 1 — The algorithm

### Priorities

Deleting an arc $e=(u,v)$ splits its tree into two components. The **priority** of $e$
is

$$\alpha_e = \text{the threshold of } u \text{ in the forest without } e .$$

PaC alternates two moves: it peels the sinks of largest ratio $p/w$, or it contracts an
arc into a single vertex. The result on which static PaC rests says that the priority
of an arc does not change while PaC contracts and peels other parts of the forest. So
PaC contracts $e$ exactly when $\alpha_e$ reaches the current best sink ratio. The
priorities can therefore be computed once, on the input forest.

### Schedule

With all priorities known, the schedule needs only three structures:
- the arcs sorted by decreasing $\alpha_e$;
- a heap of the current sinks, keyed by $p/w$;
- union-find for the contracted vertices.

Let $r$ be the largest sink ratio. If the next arc has $\alpha_e\ge r$, it is
contracted. Otherwise all sinks of ratio $r$ are peeled as one layer. There are no key
updates and no visits to ancestors, unlike HPaC.

### Computing the priorities: three passes

Each component is rooted at a vertex chosen as described below. Then:

1. **Upward pass.** It computes, for every vertex $v$, the zero $t_v$ of the derivative
   of its subtree problem. This is the forward pass of KPR [KPR16], with meldable
   leftist heaps. For an arc that points from $v$ toward its parent, $\alpha_e=t_v$.
2. **Positive parts.** A persistent sparse segment tree over the distinct zeros keeps,
   for every vertex, the positive part $C_v$ of its subtree profile.
3. **Downward profiles.** The profile $H_v$ seen from above is $H_u + C_v$ when the
   arc between $v$ and its parent $u$ leaves $v$. Otherwise it is
   $\min\{H_u, C_v\}$, and the crossing point of the two functions is $\alpha_e$.
   Persistent stacks with pointers $1,2,4,\dots$ find that point in $O(\log n)$.

Time and memory are $O(n\log n)$. All arithmetic is exact, on 64-bit integers with
128-bit products.

### Engineering choices

- **Root choice.** Every component is rooted at the vertex from which the fewest arcs
  point away. Arcs that point to the root get their priority from pass 1 and cost
  nothing in passes 2 and 3. On an in-forest rooted at its sink, every arc does.
- **Lazy profiles.** A downward profile $H_v$ is built only if a descendant of $v$ uses
  it. The segment-tree grid holds only the zeros of the vertices that enter pass 2.
- **Fractions** are kept unreduced, together with a `double` value. The `double` value
  settles a comparison only when the two values differ by more than a relative
  $10^{-12}$. Otherwise the comparison is exact in 128 bits.
- **Sorting the arcs** uses the `double` key, then an exact sort inside each run of
  near-equal keys.

---

## Part 2 — Correctness checks

`pcf_tests` (CTest) runs the following checks on static PaC:
- **Small forests.** 400 forests with 1 to 14 vertices, random, in- and out-forests,
  half of them with relabeled vertices and shuffled arcs. Each is checked against the
  exhaustive enumeration oracle and against KPR.
- **Priorities, checked independently.** On the same 400 forests, and on 200 forests
  with many equal thresholds, every priority $\alpha_e$ is compared with the threshold of
  the tail of $e$ that KPR computes on the forest without $e$. This check does not use
  the invariance result.
- **Larger forests.** Random, in- and out-forests with 200, 1,000 and 3,000 vertices,
  relabeled and shuffled, and paths, binary trees and stars, all against KPR.
- **Sanitizers.** The whole suite passes under AddressSanitizer and
  UndefinedBehaviorSanitizer.

Before it entered the repository, this implementation was also checked against the
independent prototype of the research note. On 200,000 random forests with up to 200
vertices, relabeled and with mixed orientations, the 4,799,734 priorities were
identical and so were the layers.

Every timed run in Part 3 also checks the layer sequences: the paired campaign compares
the sequence hashes of the two algorithms, and the scaling tool compares the sequences
themselves.

---

## Part 3 — Comparison with KPR

In short:
- **KPR is faster on every mixed forest, path, binary tree, star and out-forest** of the
  official test beds. The geometric mean of the ratio, per size, goes from 1.5 to 3.7
  and grows with $n$.
- **On in-forests the two are level.** Static PaC is faster on 742 of the 1,440
  in-forest instances, with per-instance ratios from 0.62 to 1.99.
- **On the synthetic chains whose arcs all point the same way**, static PaC is about
  25% faster than KPR at every size up to $10^6$.

### Paired campaign on the official instances

Like KPR in [`KPR.md`](KPR.md), static PaC was timed **in the same `pcf_benchmark`
invocation** as KPR, on the same instances (`tools/run_static_pac_campaigns.sh`):

- **Instances:** the reduced official test beds of the KPR campaign: campaigns B, C, D
  and E, with every size, density, coefficient family and topology, on seeds 0–2 of 10.
  That makes 4,860 instances, each checked against the sha256 of the official manifests.
- **Algorithms:** static PaC and KPR.
- **Protocol** (as in the official campaigns): algorithm order randomized at every
  repetition; 11 repetitions in B, 3 elsewhere; median per instance; 300 s timeout and
  8 GB memory ceiling per run; Release build. Both times include the validation of the
  instance, which each algorithm performs itself.
- **Machine:** the one of [`KPR.md`](KPR.md): Intel Core i5-14500T, 16 GB,
  GCC 15.2.0 `-O3`, governor `powersave`. There were 6 lanes, each pinned to its own
  P-core.
- **Code:** commit `84aebd7` (the binary was verified to embed it). It ran on
  18 Dec 2026, 12:57–13:01 UTC. The environment snapshot is in
  `results/logs/static_pac_env_20261218_1257.log`.

**Outcome:** 40,680 timed runs, 0 failures, 0 timeouts. The sequence hashes of the two
algorithms are identical on every instance. The full table, per test bed and size, is
printed by `tools/analyze_static_pac_campaign.py` and saved in
[`results/processed/static_pac_vs_kpr.csv`](../results/processed/static_pac_vs_kpr.csv).
The table reports median times over the instances of each group. The ratio is static
PaC / KPR per instance, summarized by its geometric mean and its range.

| test bed | $n$ | inst. | static PaC | KPR | ratio (geo. mean) | range | static PaC faster |
|---|---:|---:|---:|---:|---:|---:|---:|
| B mixed forests | 1,000 | 72 | 0.64 ms | 0.36 ms | 1.62 | 1.11–2.26 | 0 |
| C mixed forests | 10,000 | 72 | 8.7 ms | 4.2 ms | 1.96 | 1.13–2.70 | 0 |
| C mixed forests | 100,000 | 72 | 120 ms | 54 ms | 2.23 | 1.23–3.13 | 0 |
| D paths | 100,000 | 18 | 140 ms | 39 ms | 3.69 | 3.49–4.01 | 0 |
| D binary trees | 100,000 | 18 | 157 ms | 51 ms | 3.15 | 2.91–3.65 | 0 |
| D stars | 100,000 | 18 | 188 ms | 63 ms | 2.61 | 1.94–3.10 | 0 |
| E in-forests | 1,000 | 72 | 0.35 ms | 0.39 ms | 0.95 | 0.67–1.45 | 45 |
| E in-forests | 10,000 | 72 | 4.0 ms | 4.0 ms | 0.96 | 0.64–1.41 | 37 |
| E in-forests | 100,000 | 72 | 60 ms | 55 ms | 1.06 | 0.67–1.63 | 27 |
| E out-forests | 1,000 | 72 | 0.76 ms | 0.39 ms | 1.78 | 1.14–2.32 | 0 |
| E out-forests | 100,000 | 72 | 128 ms | 54 ms | 2.27 | 1.47–2.80 | 0 |

Over all sizes, static PaC is faster on **742 of the 4,860 instances**, all of them
in-forests. On in-forests the geometric mean of the ratio stays between 0.94 and 1.06
for every $n$ from 200 to 100,000, and it reaches 1.18 at $n=100$. The specialized
HIPaC is faster than KPR on in-forests ([`HIPAC_HOPAC.md`](HIPAC_HOPAC.md)), so static
PaC is not the algorithm of choice there either.

### Scaling up to $10^6$ vertices

The tool `pcf_static_scaling` ([`tools/static_pac_scaling.cpp`](../tools/static_pac_scaling.cpp))
builds seven synthetic families of trees:
- `mixed`: random recursive tree, every arc oriented at random, random profits and weights;
- `star`: star, every arc oriented at random;
- `comb`: path with a tooth at every vertex, arcs oriented at random;
- `reverse`: path whose arcs all point toward one end;
- `deep`: path whose arcs all point toward the other end, a single layer;
- `pop`: as `deep`, with a second very negative vertex;
- `ties`: complete binary tree, every arc away from the root, all ratios equal.

For each family and size it runs the two algorithms alternately and checks that the
layer sequences coincide. Below are the minimum times over 5 repetitions, on one pinned
P-core (`taskset -c 0 build/pcf_static_scaling 5 10000 100000 1000000`, saved in
[`results/processed/static_pac_scaling.csv`](../results/processed/static_pac_scaling.csv)).

| family | $n=10^4$ | | | $n=10^5$ | | | $n=10^6$ | | |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| | static PaC | KPR | ratio | static PaC | KPR | ratio | static PaC | KPR | ratio |
| mixed | 8.8 ms | 4.2 ms | 2.08 | 148 ms | 48 ms | 3.08 | 2.51 s | 0.76 s | 3.31 |
| star | 7.6 ms | 3.8 ms | 2.02 | 137 ms | 49 ms | 2.80 | 2.14 s | 0.74 s | 2.91 |
| comb | 6.7 ms | 3.1 ms | 2.15 | 106 ms | 35 ms | 3.02 | 1.55 s | 0.43 s | 3.59 |
| reverse | 1.2 ms | 1.7 ms | **0.75** | 15 ms | 21 ms | **0.75** | 197 ms | 251 ms | **0.78** |
| deep | 1.8 ms | 1.3 ms | 1.39 | 21 ms | 15 ms | 1.38 | 253 ms | 177 ms | 1.43 |
| pop | 1.7 ms | 1.3 ms | 1.29 | 20 ms | 15 ms | 1.28 | 243 ms | 178 ms | 1.37 |
| ties | 2.1 ms | 1.3 ms | 1.58 | 24 ms | 15 ms | 1.64 | 305 ms | 170 ms | 1.80 |

### Where the time goes

The split below was measured with per-phase timers on `mixed`, $n=10^6$, in the
prototype from which this implementation derives. The validation of the instance is
the same in both algorithms.

| | static PaC | KPR |
|---|---:|---:|
| validation | 400 ms | 400 ms |
| upward pass (same as the KPR forward pass) | 530 ms | 384 ms |
| passes 2–3 (persistent profiles) | 1,340 ms | — |
| schedule / backward pass + sort + layers | 620 ms | 330 ms |

The upward pass plus the schedule already cost as much as all of KPR. The persistent
passes 2–3 cost more than all of KPR on their own: they allocate $\Theta(n\log n)$
tree nodes and most accesses miss the cache. Static PaC can therefore beat KPR only
where passes 2–3 vanish, that is, when almost every arc points toward the chosen root.
This happens in two cases:
- in-forests, rooted at their sink;
- paths whose arcs all point the same way (`reverse`).

There static PaC is the upward pass plus a schedule with no key updates, and it costs
about as much as KPR or less. On `deep` and `pop` the passes also vanish, but these
instances have one layer. KPR's backward pass then costs little, while the schedule
still contracts every arc.

Two attempts did not help: transparent huge pages for the node arena (slower on
`mixed`) and a full sort of the arcs with exact keys (replaced by the `double` key
described in Part 1).

---

**References.**
[KPR16] V. Kolmogorov, T. Pock, M. Rolinek, *Total variation on a tree*, SIAM J. Imaging
Sci. 9(2):605–636, 2016, [doi:10.1137/15M1010257](https://doi.org/10.1137/15M1010257).
