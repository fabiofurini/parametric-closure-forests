# KPR — an algorithm from the literature

**KPR** (`--algorithm kpr`, [`src/kpr.cpp`](../src/kpr.cpp)) computes the same object as
every other algorithm in this repository: the complete sequence of closure layers of a
parametric maximum-closure instance on a directed forest, with exact rational thresholds.
It is **not** an algorithm of our paper [DFL26]. It follows from two published results:

- Hochbaum's threshold theorem [H01], stated as Theorem 1 in [KPR16]. It identifies the
  vertex thresholds with the solution of a weighted $L_2$ isotonic regression.
- The tree dynamic program of Kolmogorov, Pock and Rolinek [KPR16] (Algorithm 2 and
  Sec. 4.2). It solves that regression on a tree in $O(n\log n)$ time.

Here it is specialized to precedence arcs with any orientation and implemented in exact
integer arithmetic, in $O(n\log n)$ time and $O(n)$ space. It was added in December 2026,
after release v0.4.0, which is the version cited by [DFL26] and does not contain KPR.

```bash
build/pcf_solve --instance instances/mixed_tree.pcf --algorithm kpr
```

This page has three parts:
1. how the algorithm follows from [H01] and [KPR16];
2. its similarities with and differences from our algorithms (RaC and the
   Peel-and-Contract family);
3. the results of a paired campaign on the official instances.

Notation follows [DFL26]: vertex $v$ has integral profit $p_v$ and integral weight
$w_v>0$. An arc $(u,v)$ means $x_u\le x_v$: if $u$ is in the closure, so is $v$.

**References.**
[DFL26] V. Dose, F. Furini, M. Locatelli, *Parametric maximum closure on precedence
forests*, [arXiv:2606.22018](https://arxiv.org/abs/2606.22018), 2026.
[KPR16] V. Kolmogorov, T. Pock, M. Rolinek, *Total variation on a tree*, SIAM J. Imaging
Sci. 9(2):605–636, 2016, [doi:10.1137/15M1010257](https://doi.org/10.1137/15M1010257),
[arXiv:1502.07770](https://arxiv.org/abs/1502.07770).
[H01] D. S. Hochbaum, *An efficient algorithm for image segmentation, Markov random fields
and related problems*, J. ACM 48(4):686–701, 2001,
[doi:10.1145/502090.502093](https://doi.org/10.1145/502090.502093).
[MR89] G. L. Miller, J. H. Reif, *Parallel tree contraction, part 1: fundamentals*,
Advances in Computing Research 5:47–72, 1989.

---

## Part 1 — From the results of [H01] and [KPR16] to the algorithm

### Step 1. Thresholds are the solution of a convex problem (threshold theorem)

For every vertex $v$ let $\theta_v$ be the threshold of $v$, i.e. the ratio $P/W$ of the
closure layer that contains $v$ [DFL26]. Consider the weighted $L_2$ isotonic regression, which we call (IR):

```math
\begin{aligned}
\min_{x\in\mathbb{R}^V} \quad & \sum_{v\in V} \left(\frac{1}{2}\, w_v x_v^2 - p_v x_v\right) \\
\text{s.t.} \quad & x_u \le x_v \qquad \forall\, (u,v)\in A.
\end{aligned}
```

Its objective is strictly convex ($w_v>0$), so it has a unique minimizer $x^\star$.

Hochbaum's threshold theorem [H01], stated as Theorem 1 in [KPR16], says the following.
Let $f_v$ be the unary terms of a separable convex problem with "monotone" pairwise terms.
For fixed $\lambda$, define the binary problem
$\min_y \sum_v f_v'(\lambda)\,y_v + (\text{pairwise terms on } y)$. Then its minimal
minimizer is $\lbrace v : x^\star_v \ge \lambda\rbrace$.

In (IR), $f_v'(\lambda)=w_v\lambda-p_v$ and the pairwise terms are the hard constraints
$y_u\le y_v$. The binary problem is therefore $\min_{S \text{ closed}} \sum_{v\in S} (w_v\lambda - p_v)$,
i.e. exactly our maximum closure at $\lambda$. Hence:

> $\lbrace v: x^\star_v\ge\lambda\rbrace$ is the minimal optimal closure for every $\lambda$, so
> $\theta_v = x^\star_v$ for every $v$, and the closure layers are the **level sets** of
> $`x^\star`$ (the value of a level set $`L`$ is $`P(L)/W(L)`$).

The implementation checks this last identity at run time: every level set's $P/W$ must
equal its computed value, otherwise it throws.

### Step 2. Our constraints are KPR edge terms with one infinite side

[KPR16] minimize $\sum_v f_v(x_v) + \sum_{(i,j)\in E} f_{ij}(x_j-x_i)$ on a tree whose edges
$E$ are oriented towards a root. In the convex case (their Sec. 4) the edge term is
$`f_{ij}(z)=w^-_{ij}z`$ for $`z<0`$ and $`w^+_{ij}z`$ for $`z\ge0`$, with $`w^-_{ij}\le w^+_{ij}`$.

Root each component of our forest at any vertex. For a child $c$ with parent $q$:

- for an arc $(c,q)$ ($x_c\le x_q$), take $w^-=-\infty$ and $w^+=0$;
- for an arc $(q,c)$ ($x_q\le x_c$), take $w^-=0$ and $w^+=+\infty$.

So orientations may be mixed freely: KPR allow different $w^-$ and $w^+$ on every edge.

### Step 3. KPR Algorithm 2, specialized

Algorithm 2 of [KPR16] passes **derivatives** of the dynamic-programming messages from the
leaves to the root, then fixes the variables from the root to the leaves. With
$g_k(z)=f_k'(z)=w_kz-p_k$, the forward pass computes, for every vertex $k$:

```math
\hat{m}_k(z) = g_k(z) + \sum_{c \in C(k)} m_c(z)
```

```math
m_k(z) = \min\left( \max\left( \hat{m}_k(z),\, w^- \right),\, w^+ \right)
```

Here $C(k)$ is the set of children of $k$, and $m_k$ is $\hat m_k$ clipped to the interval
$[w^-,w^+]$ of the edge between $k$ and its parent.

The backward pass then sets $`x_k=\min(\max(x_{\text{parent}},\lambda^-_k),\lambda^+_k)`$, i.e. $`x_{\text{parent}}`$ clipped to $`[\lambda^-_k,\lambda^+_k]`$,
where $\lambda^\pm_k$ are the points where $\hat m_k$ crosses $w^\pm$.

With our edge terms, one side of the clip is infinite and the other is $0$. Let $\ell_k$ be
the unique zero of $\hat m_k$: it is unique because $\hat m_k$ is continuous with slope at
least $w_k>0$ everywhere. Algorithm 2 then becomes:

| arc between $k$ and its parent $q$ | message to $q$ | backward step |
|---|---|---|
| $(k,q)$, i.e. $x_k\le x_q$ | $m_k=\min(\hat m_k,0)$ | $\theta_k=\min(\ell_k,\theta_q)$ |
| $(q,k)$, i.e. $x_q\le x_k$ | $m_k=\max(\hat m_k,0)$ | $\theta_k=\max(\ell_k,\theta_q)$ |
| $k$ is a root | — | $\theta_k=\ell_k$ |

Section 4 of [KPR16] is stated for finite weights, so we do not rely on it for the
infinite side. This specialization is checked directly. Let $\hat M_k(z)$ be the optimal
value of the subtree of $k$ with $x_k=z$. For an arc $(k,q)$ the message is
$M_k(z)=\min_{x_k\le z}\hat M_k(x_k)$, a convex function. Its derivative is
$\min(\hat m_k(z),0)$, and its minimizer is $x_k=\min(\ell_k,z)$. The arc $(q,k)$ is
symmetric, with $\max$.

### Step 4. Exact integer representation

On every linear piece, $\hat m_k(z)=W(F)\,z-P(F)$. Here $F$ is the set of vertices of the
subtree of $k$ whose optimal value equals $x_k$ on that piece: the derivative of the
subtree value is $\sum_{v\in F}(w_vz-p_v)$. So **every slope and every intercept is an
integer**. A message is stored as:

- its left asymptote $(a^-,b^-)$ and its right asymptote $(a^+,b^+)$, i.e.
  $h(z)=a^\pm z+b^\pm$ for $z\to\pm\infty$;
- a multiset of breakpoints $(\lambda,\delta a,\delta b)$: the jumps of slope and
  intercept at a rational $\lambda$.

The operations are then:

- **Sum** (adding the children and $g_k$): add the asymptotes and take the union of the
  breakpoints.
- **Clip from above**, $m_k=\min(\hat m_k,0)$: pop the right-most breakpoints while $\hat m_k$ is positive
  there. The zero then lies on the right-most remaining piece:
  $\ell_k=-b^+/a^+=P(F)/W(F)$. Insert one breakpoint $(\ell_k,-a^+,-b^+)$; to its right
  the message is now identically $0$.
- **Clip from below**, $m_k=\max(\hat m_k,0)$: the same from the left, inserting $(\ell_k,a^-,b^-)$.

Each $\ell_k$ is thus a ratio $P(F)/W(F)$ of 64-bit integers. Every sign test
$a\lambda+b$ is a product of 64-bit integers compared in 128-bit arithmetic. There is no
floating point anywhere, as in the rest of the repository.

### Step 5. Data structure and complexity (KPR Sec. 4.2)

The breakpoint multiset must support three things: finding and removing the smallest and
the largest element, inserting, and **melding** two multisets (at a vertex with several
children). [KPR16] suggest two Fibonacci heaps. We use a pair of leftist heaps (one by
minimum $\lambda$, one by maximum) over the same breakpoints, with lazy deletion. Meld,
insert and delete each take $O(\log n)$.

Every non-root vertex inserts exactly one breakpoint, and every breakpoint is removed at
most once from each heap. So the forward pass costs $O(n\log n)$ and the backward pass
$O(n)$. Sorting the $\theta_v$ and grouping equal values into layers costs another
$O(n\log n)$. Memory is $O(n)$: two heap nodes per breakpoint, $O(1)$ words per vertex.
The messages are destroyed as they are melded upwards, and only $\ell_k$ is kept.

### Validation

`pcf_tests` checks `kpr` exactly like every other algorithm:

- against the enumeration oracle on every directed forest with at most 4 vertices (over a
  coefficient grid), on 10,000 random forests and on 12,000 in- and out-forests;
- for exact equality of the whole sequence with PaC or HPaC on random and structured
  forests.

The paired campaign (`tools/run_kpr_campaigns.sh`) ran 4,860 official instances. It found
identical sequences for all algorithms on every instance.

---

## Part 2 — Similarities with and differences from our algorithms

## 2a. KPR and RaC

This comparison was first made in a note by M. Locatelli (16 Dec 2026). What follows
agrees with it and adds what the implementation and the measurements show.

### What they have in common

- **Same family of algorithms.** Both are dynamic programs on the tree over parametric,
  piecewise-linear functions of $\lambda$ attached to substructures. Both have a
  bottom-up phase that builds these functions and a top-down phase that recovers every
  threshold. Both handle mixed orientations and several components, and both are exact
  in integer and rational arithmetic.
- **Same quantities.** For a vertex $i$ and its subtree $T_i$, let
  $F^\sigma_i(\lambda)=\max\lbrace\sum_{v\in T_i}(p_v-\lambda w_v)x_v : x \text{ closed}, x_i=\sigma\rbrace$
  for $\sigma\in\lbrace 0,1\rbrace$. RaC's cluster functions $f^\sigma_{\mathcal C}$
  with border $\lbrace i\rbrace$ are these $F^\sigma_i$, up to the contribution of $i$. KPR's message
  is their difference: $\hat m_i(\lambda) = -(F^1_i(\lambda)-F^0_i(\lambda))$.
  M. Locatelli verified this numerically on 600 random trees.
- **Same elementary operations.**
  - **Rake ↔ message sum.** Both add up the functions of the subtrees hanging from the
    same vertex.
  - **Compress1 ↔ clip.** Internalizing a vertex $c$ with border $\lbrace c,q\rbrace$ through the
    arc $(c,q)$ gives $\tilde f^1-\tilde f^0=\max(0,F^1_c-F^0_c)$ for the new cluster functions $\tilde f^\sigma$, i.e. $m_c=\min(\hat m_c,0)$:
    exactly the specialized clip of Step 3. The arc $(q,c)$ is symmetric.
- **Same bounds:** $O(n\log n)$ time on any forest.

### Where they differ

| | KPR | RaC |
|---|---|---|
| Order of evaluation | one sequential pass, leaves → root, on a rooted tree | balanced rake-and-compress contraction [MR89]: $O(\log n)$ rounds, each on an independent set of leaves and degree-2 vertices (after a degree-≤3 expansion) |
| Operations | sum and clip only | Rake, Compress1 and **Compress2** (joining two 2-clusters at a degree-2 vertex), which has no counterpart in KPR's Algorithm 2 |
| What is stored | one function per subtree (the difference $F^1-F^0$) | 2 or 4 functions per cluster, one per state of its border |
| Representation | implicit: asymptotes plus a breakpoint multiset in mergeable heaps; a clip touches only the breakpoints it removes | explicit upper envelopes of lines $P-\lambda W$; sum and max rebuild them in time linear in their size |
| Where $O(n\log n)$ comes from | the data structure: each breakpoint is inserted and removed once, at $O(\log n)$ each | the balance of the contraction, with Huffman-like merging and a Kraft-inequality argument for the rakes |
| Threshold recovery | $O(1)$ per vertex: $\theta_k=\min$ or $\max(\ell_k,\theta_{\text{parent}})$ | per vertex, reconstruct the fixed-state envelopes from the cluster hierarchy and scan for the sign change; $O(n\log n)$ in total |
| Memory | $O(n)$: messages are destroyed when melded | $O(n\log n)$: every cluster function must be kept for the top-down phase |

### Why RaC needs balance and KPR does not

The two algorithms compute the same functions, but they pay for them differently.

RaC keeps every function **explicitly**: each sum or max rebuilds a list of lines in time
linear in its length. With the rooted, leaves-to-root order of KPR and explicit lists, a
path would cost $\Theta(n^2)$, because the same long list is rewritten at every vertex.
Compress2 and the balanced rounds of [MR89] are exactly what makes RaC $O(n\log n)$: every
line takes part in $O(\log n)$ rewrites, Huffman-style.

KPR never rewrites a function. A clip only removes breakpoints from one end and inserts
one new breakpoint, and the asymptotes absorb all the rest. Children are melded in
$O(\log n)$. So the plain rooted order is already $O(n\log n)$, it needs no balancing, and
it needs no stored hierarchy for the top-down phase: the zero $\ell_k$ of each message is
all the backward pass needs.

In short, **RaC is KPR's dynamic program reorganized on a balanced Miller–Reif
contraction, with explicit envelopes in place of mergeable heaps**. Balance and Compress2
compensate for the missing data structure. The type of analysis in RaC (balanced
contraction, Huffman-like merging, Kraft argument) is interesting in itself. The result,
however, is the one [KPR16] already gives, and KPR achieves it with less memory.

## 2b. KPR and the Peel-and-Contract family (PaC, DPaC, HPaC, HIPaC, HOPaC)

### What they have in common

- **The same blocks.** On every piece of KPR's message, $\hat m_k(z)=W(F)z-P(F)$, where
  $F$ is a set of vertices that the optimum keeps at one common value: a block whose value
  is the ratio $P(F)/W(F)$. These are exactly the aggregated vertices that
  Peel-and-Contract builds by contracting arcs. The final level sets of KPR are the
  closure layers that PaC peels.
- **The same certificates.** Both compute ratios $P/W$ of vertex sets and compare them
  exactly. Both are purely combinatorial, with no flow and no linear programming, and
  both produce the same output on every instance.
- **On in- and out-forests**, HIPaC and HOPaC merge the vertex of maximum ratio into its
  unique successor, as in Horn's and Sidney's algorithms for $1|\text{tree}|\sum w_jC_j$.
  KPR performs the same merges, because a clip merges the blocks of a subtree that are
  violated at its root. It does so in the order fixed by the tree rather than by
  decreasing ratio.

### Where they differ

| | KPR | Peel-and-Contract family |
|---|---|---|
| Principle | dynamic programming on functions of $\lambda$ (all $\lambda$ at once per subtree) | greedy aggregation driven by ratios: contract an arc or peel a layer, one step at a time |
| Order | fixed by the tree: leaves → root, then back | global: at every step the candidate of maximum (PaC, HPaC) or minimum (DPaC, DHPaC) ratio in the whole graph |
| Structural basis | threshold theorem [H01] and convex messages | decomposition of closed sets and contraction/removal criteria of [DFL26] (Prop. 2.6–2.9, 2.11–2.13) |
| Output | thresholds $\theta_v$, sorted at the end | layers produced directly in decreasing (or increasing) ratio order |
| Time | $O(n\log n)$ on any forest | PaC/DPaC $O(n^2)$; HPaC/DHPaC $O(n^2\log n)$ worst case (high-degree vertices, e.g. stars); HIPaC/HOPaC $O(n\log n)$ on in-/out-forests only |
| Space | $O(n)$ | $O(n)$ |

The structural results of [DFL26], and the fact that the layers come out one at a time in
order, are not given by KPR. For example, PaC can stop after the first layers, while KPR
must finish its forward pass. Their time bounds, however, are matched or improved by KPR
on every class of forests.

---

## Part 3 — Computational results

### We reran the tests

The official campaigns of [DFL26] were run in August 2026 on a different machine. To
compare KPR fairly, we did not reuse those timings. **We reran the tests**, timing KPR
together with the algorithms it is compared with, in the **same `pcf_benchmark`
invocation** and on the same instances (`tools/run_kpr_campaigns.sh`):

- **Instances:** the official test beds of campaigns B, C, D and E
  ([`EXPERIMENTAL_PROTOCOL.md`](EXPERIMENTAL_PROTOCOL.md)). Every size, density,
  coefficient family and topology is included, on seeds 0–2 of 10: 4,860 instances, each
  regenerated and checked against the sha256 of the official manifests.
- **Algorithms:**
  - B, C, D (mixed forests, paths, binary trees, stars): KPR, HPaC, RaC.
  - E (in- and out-forests): KPR, HPaC, RaC, and the specialized HIPaC or HOPaC.
  - As in the official campaign, on stars HPaC runs only up to $n=20{,}000$ (its
    quadratic trend is established there); RaC and KPR run on all sizes.
- **Protocol** (as in the official campaigns): algorithm order randomized at every
  repetition; 11 repetitions in B, 3 elsewhere; median per instance; 300 s timeout and
  8 GB memory ceiling per run; Release build.

### Machine

| | |
|---|---|
| CPU | Intel Core i5-14500T (14 cores: 6 P-cores up to 4.8 GHz + 8 E-cores; 24 MB L3) |
| Memory | 16 GB |
| OS / compiler | Ubuntu Linux, kernel 7.0.0; GCC 15.2.0, `-O3` (CMake Release) |
| CPU governor | `powersave` (no root access to change it) |
| Parallelism | 6 independent lanes, each pinned with `taskset` to its own P-core (one hardware thread per core); every run is single-threaded |
| Code | KPR as of commit `5004750` (binary verified to embed it); run on 16 Dec 2026, 13:23–14:04 UTC (about 40 minutes of wall time) |

The full environment snapshot is in `results/logs/kpr_env_20261216_1323.log`.

### Outcome

- **69,552 timed runs**, 0 failures, 0 timeouts.
- **Identical layer sequences**, i.e. partition and exact thresholds, for all algorithms
  on every instance.
- **KPR was the fastest algorithm on every one of the 4,860 instances**, and its lead
  grows with $n$.

Summary at the largest size of each campaign:

| campaign | $n$ | KPR | HPaC | RaC | HIPaC / HOPaC |
|---|---:|---:|---:|---:|---:|
| C mixed forests | 100,000 | 67 ms | 232 ms (×3.5) | 2.0 s (×29.9) | |
| D path | 100,000 | 60 ms | 169 ms (×2.8) | 1.2 s (×19.3) | |
| D binary tree | 100,000 | 77 ms | 268 ms (×3.5) | 0.75 s (×9.8) | |
| D star | 20,000 | 12.6 ms | 28.4 s (×2252) | 120 ms (×9.5) | |
| D star | 100,000 | 67 ms | — | 0.61 s (×9.0) | |
| E in-forests | 100,000 | 67 ms | 279 ms (×4.1) | 1.85 s (×27.5) | HIPaC 122 ms (×1.8) |
| E out-forests | 100,000 | 76 ms | 275 ms (×3.6) | 1.79 s (×23.4) | HOPaC 142 ms (×1.9) |

> **Update (December 2026).** The HIPaC, HOPaC and HPaC figures on this page are those of
> the v0.4.0 implementations. They have since been rewritten, with the same greedy choices.
> HIPaC and HOPaC are now faster than KPR, and HPaC-PD is faster than KPR on stars. See
> [`HIPAC_HOPAC.md`](HIPAC_HOPAC.md).

### How it goes as $n$ grows

In every table:
- **time** is the geometric mean, over the instances of that size, of the median time per
  instance;
- **×KPR** is the geometric mean of the per-instance ratio to KPR;
- **inst.** is the number of instances.

#### B — mixed forests

| $n$ | inst. | KPR | HPaC | ×KPR | RaC | ×KPR |
|---:|---:|---:|---:|---:|---:|---:|
| 100 | 72 | 40 µs | 73 µs | 1.8 | 248 µs | 6.1 |
| 200 | 72 | 93 µs | 174 µs | 1.9 | 571 µs | 6.2 |
| 300 | 72 | 164 µs | 324 µs | 2.0 | 1.0 ms | 6.2 |
| 400 | 72 | 215 µs | 435 µs | 2.0 | 1.3 ms | 6.2 |
| 500 | 72 | 271 µs | 568 µs | 2.1 | 1.7 ms | 6.3 |
| 600 | 72 | 323 µs | 696 µs | 2.2 | 2.1 ms | 6.5 |
| 700 | 72 | 371 µs | 782 µs | 2.1 | 2.4 ms | 6.4 |
| 800 | 72 | 419 µs | 918 µs | 2.2 | 2.7 ms | 6.5 |
| 900 | 72 | 484 µs | 1.1 ms | 2.2 | 3.2 ms | 6.5 |
| 1,000 | 72 | 439 µs | 974 µs | 2.2 | 2.9 ms | 6.6 |

#### C — mixed forests, large

| $n$ | inst. | KPR | HPaC | ×KPR | RaC | ×KPR |
|---:|---:|---:|---:|---:|---:|---:|
| 10,000 | 72 | 5.1 ms | 13.2 ms | 2.6 | 47.9 ms | 9.4 |
| 20,000 | 72 | 12.0 ms | 33.4 ms | 2.8 | 141 ms | 11.8 |
| 30,000 | 72 | 18.9 ms | 54.9 ms | 2.9 | 273 ms | 14.4 |
| 40,000 | 72 | 26.3 ms | 81.0 ms | 3.1 | 443 ms | 16.8 |
| 50,000 | 72 | 31.1 ms | 99.3 ms | 3.2 | 596 ms | 19.2 |
| 60,000 | 72 | 33.4 ms | 107 ms | 3.2 | 720 ms | 21.5 |
| 70,000 | 72 | 39.6 ms | 127 ms | 3.2 | 946 ms | 23.9 |
| 80,000 | 72 | 45.9 ms | 151 ms | 3.3 | 1.2 s | 25.9 |
| 90,000 | 72 | 52.5 ms | 174 ms | 3.3 | 1.5 s | 27.9 |
| 100,000 | 72 | 67.0 ms | 232 ms | 3.5 | 2.0 s | 29.9 |

#### D — paths (mixed orientation)

| $n$ | inst. | KPR | HPaC | ×KPR | RaC | ×KPR |
|---:|---:|---:|---:|---:|---:|---:|
| 100 | 18 | 61 µs | 108 µs | 1.8 | 617 µs | 10.1 |
| 200 | 18 | 118 µs | 218 µs | 1.8 | 1.3 ms | 11.3 |
| 500 | 18 | 318 µs | 595 µs | 1.9 | 3.9 ms | 12.4 |
| 1,000 | 18 | 553 µs | 1.1 ms | 2.0 | 7.5 ms | 13.5 |
| 2,000 | 18 | 1.1 ms | 2.2 ms | 2.0 | 15.6 ms | 14.4 |
| 5,000 | 18 | 2.8 ms | 5.8 ms | 2.1 | 45.2 ms | 16.2 |
| 10,000 | 18 | 5.6 ms | 11.9 ms | 2.1 | 93.9 ms | 16.9 |
| 20,000 | 18 | 11.3 ms | 25.2 ms | 2.2 | 200 ms | 17.7 |
| 50,000 | 18 | 29.6 ms | 73.3 ms | 2.5 | 553 ms | 18.7 |
| 100,000 | 18 | 60.4 ms | 169 ms | 2.8 | 1.2 s | 19.3 |

#### D — balanced binary trees (mixed orientation)

| $n$ | inst. | KPR | HPaC | ×KPR | RaC | ×KPR |
|---:|---:|---:|---:|---:|---:|---:|
| 100 | 18 | 72 µs | 156 µs | 2.2 | 535 µs | 7.4 |
| 200 | 18 | 139 µs | 325 µs | 2.3 | 1.1 ms | 7.9 |
| 500 | 18 | 347 µs | 857 µs | 2.5 | 2.9 ms | 8.4 |
| 1,000 | 18 | 826 µs | 1.9 ms | 2.4 | 7.5 ms | 9.0 |
| 2,000 | 18 | 1.4 ms | 3.5 ms | 2.5 | 12.6 ms | 9.1 |
| 5,000 | 18 | 3.5 ms | 9.2 ms | 2.6 | 32.8 ms | 9.3 |
| 10,000 | 18 | 6.9 ms | 18.8 ms | 2.7 | 67.2 ms | 9.7 |
| 20,000 | 18 | 14.8 ms | 42.6 ms | 2.9 | 147 ms | 9.9 |
| 50,000 | 18 | 38.7 ms | 125 ms | 3.2 | 372 ms | 9.6 |
| 100,000 | 18 | 76.6 ms | 268 ms | 3.5 | 753 ms | 9.8 |

#### D — stars (mixed orientation)

| $n$ | inst. | KPR | HPaC | ×KPR | RaC | ×KPR |
|---:|---:|---:|---:|---:|---:|---:|
| 100 | 18 | 62 µs | 651 µs | 10.5 | 487 µs | 7.8 |
| 200 | 18 | 99 µs | 2.1 ms | 20.9 | 845 µs | 8.5 |
| 500 | 18 | 248 µs | 13.4 ms | 53.9 | 2.2 ms | 8.9 |
| 1,000 | 18 | 601 µs | 69.2 ms | 115.1 | 5.7 ms | 9.4 |
| 2,000 | 18 | 1.0 ms | 242 ms | 240.6 | 9.7 ms | 9.6 |
| 5,000 | 18 | 2.6 ms | 1.5 s | 573.1 | 25.3 ms | 9.6 |
| 10,000 | 18 | 7.1 ms | 8.1 s | 1141.5 | 68.5 ms | 9.7 |
| 20,000 | 18 | 12.6 ms | 28.4 s | 2252.5 | 120 ms | 9.5 |
| 50,000 | 18 | 30.9 ms | — | — | 289 ms | 9.3 |
| 100,000 | 18 | 67.4 ms | — | — | 609 ms | 9.0 |

#### E — in-forests

| $n$ | inst. | KPR | HIPaC | ×KPR | HPaC | ×KPR | RaC | ×KPR |
|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 100 | 72 | 44 µs | 62 µs | 1.4 | 82 µs | 1.9 | 262 µs | 5.9 |
| 200 | 72 | 91 µs | 124 µs | 1.4 | 179 µs | 2.0 | 535 µs | 5.9 |
| 300 | 72 | 139 µs | 187 µs | 1.3 | 287 µs | 2.1 | 818 µs | 5.9 |
| 400 | 72 | 183 µs | 247 µs | 1.3 | 402 µs | 2.2 | 1.1 ms | 5.9 |
| 500 | 72 | 228 µs | 304 µs | 1.3 | 508 µs | 2.2 | 1.4 ms | 6.0 |
| 600 | 72 | 275 µs | 367 µs | 1.3 | 622 µs | 2.3 | 1.7 ms | 6.1 |
| 700 | 72 | 319 µs | 421 µs | 1.3 | 750 µs | 2.4 | 1.9 ms | 6.0 |
| 800 | 72 | 333 µs | 440 µs | 1.3 | 782 µs | 2.4 | 2.0 ms | 6.1 |
| 900 | 72 | 296 µs | 393 µs | 1.3 | 710 µs | 2.4 | 1.8 ms | 6.2 |
| 1,000 | 72 | 458 µs | 601 µs | 1.3 | 1.1 ms | 2.4 | 2.8 ms | 6.2 |
| 10,000 | 72 | 4.9 ms | 6.6 ms | 1.3 | 14.5 ms | 3.0 | 41.4 ms | 8.4 |
| 20,000 | 72 | 10.3 ms | 14.3 ms | 1.4 | 33.3 ms | 3.2 | 111 ms | 10.7 |
| 30,000 | 72 | 16.2 ms | 23.1 ms | 1.4 | 51.4 ms | 3.2 | 209 ms | 12.9 |
| 40,000 | 72 | 22.0 ms | 33.1 ms | 1.5 | 76.4 ms | 3.5 | 338 ms | 15.3 |
| 50,000 | 72 | 28.1 ms | 44.0 ms | 1.6 | 99.7 ms | 3.5 | 494 ms | 17.6 |
| 60,000 | 72 | 34.8 ms | 56.0 ms | 1.6 | 125 ms | 3.6 | 682 ms | 19.6 |
| 70,000 | 72 | 40.8 ms | 68.7 ms | 1.7 | 151 ms | 3.7 | 893 ms | 21.9 |
| 80,000 | 72 | 45.3 ms | 77.2 ms | 1.7 | 175 ms | 3.9 | 1.1 s | 23.9 |
| 90,000 | 72 | 44.7 ms | 74.1 ms | 1.7 | 169 ms | 3.8 | 1.2 s | 26.4 |
| 100,000 | 72 | 67.4 ms | 122 ms | 1.8 | 279 ms | 4.1 | 1.9 s | 27.5 |

#### E — out-forests

| $n$ | inst. | KPR | HOPaC | ×KPR | HPaC | ×KPR | RaC | ×KPR |
|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 100 | 72 | 44 µs | 68 µs | 1.5 | 82 µs | 1.9 | 249 µs | 5.6 |
| 200 | 72 | 92 µs | 138 µs | 1.5 | 183 µs | 2.0 | 511 µs | 5.5 |
| 300 | 72 | 143 µs | 211 µs | 1.5 | 287 µs | 2.0 | 785 µs | 5.5 |
| 400 | 72 | 193 µs | 282 µs | 1.5 | 400 µs | 2.1 | 1.0 ms | 5.4 |
| 500 | 72 | 240 µs | 347 µs | 1.4 | 509 µs | 2.1 | 1.3 ms | 5.5 |
| 600 | 72 | 292 µs | 420 µs | 1.4 | 641 µs | 2.2 | 1.6 ms | 5.6 |
| 700 | 72 | 341 µs | 489 µs | 1.4 | 742 µs | 2.2 | 1.9 ms | 5.4 |
| 800 | 72 | 360 µs | 515 µs | 1.4 | 808 µs | 2.2 | 1.9 ms | 5.4 |
| 900 | 72 | 356 µs | 508 µs | 1.4 | 810 µs | 2.3 | 2.0 ms | 5.5 |
| 1,000 | 72 | 497 µs | 706 µs | 1.4 | 1.1 ms | 2.3 | 2.7 ms | 5.5 |
| 10,000 | 72 | 5.3 ms | 7.7 ms | 1.4 | 14.5 ms | 2.7 | 39.7 ms | 7.4 |
| 20,000 | 72 | 11.3 ms | 16.7 ms | 1.5 | 32.5 ms | 2.9 | 106 ms | 9.4 |
| 30,000 | 72 | 17.7 ms | 27.1 ms | 1.5 | 53.0 ms | 3.0 | 202 ms | 11.4 |
| 40,000 | 72 | 24.3 ms | 38.7 ms | 1.6 | 73.9 ms | 3.0 | 325 ms | 13.4 |
| 50,000 | 72 | 31.3 ms | 52.2 ms | 1.7 | 98.3 ms | 3.1 | 476 ms | 15.2 |
| 60,000 | 72 | 38.6 ms | 65.6 ms | 1.7 | 123 ms | 3.2 | 659 ms | 17.1 |
| 70,000 | 72 | 45.8 ms | 79.9 ms | 1.7 | 148 ms | 3.2 | 864 ms | 18.9 |
| 80,000 | 72 | 51.3 ms | 91.7 ms | 1.8 | 171 ms | 3.3 | 1.1 s | 20.5 |
| 90,000 | 72 | 52.0 ms | 89.7 ms | 1.7 | 171 ms | 3.3 | 1.2 s | 22.4 |
| 100,000 | 72 | 76.3 ms | 142 ms | 1.9 | 275 ms | 3.6 | 1.8 s | 23.4 |

### Reading

- **Against HPaC**, the fastest of our general algorithms, KPR is about 2× faster on small
  forests and 3–4× faster at $n=10^5$ on random, path and binary forests. On stars HPaC
  meets its $O(n^2\log n)$ worst case, and the gap reaches three orders of magnitude at
  $n=20{,}000$.
- **Against RaC**, the other $O(n\log n)$ algorithm for any forest, KPR is 6× faster on
  small instances and 10–30× faster at $n=10^5$. RaC's explicit envelopes cost a large
  constant (see Part 2a).
- **Against HIPaC and HOPaC**, the specialized $O(n\log n)$ algorithms on in- and
  out-forests, KPR is 1.3–1.9× faster than their v0.4.0 implementations. The gap came from
  those implementations; the December 2026 ones are faster than KPR (see
  [`HIPAC_HOPAC.md`](HIPAC_HOPAC.md)).
- **Memory** is not separated by algorithm in this campaign, because all algorithms run in
  one process. In a [separate test](../results/raw_kpr/single_process_test/) up to
  $n=10^6$ with one process per algorithm, peak memory was 0.25 GB for KPR, 0.34 GB for
  HPaC and 2.2 GB for RaC.

Raw data: [`results/raw_kpr/`](../results/raw_kpr/) (one row per instance, algorithm and
repetition). Summary: [`results/raw_kpr/summary.txt`](../results/raw_kpr/summary.txt),
produced by `tools/analyze_kpr_campaign.py`. Driver: `tools/run_kpr_campaigns.sh`; machine
snapshot: [`results/logs/kpr_env_20261216_1323.log`](../results/logs/kpr_env_20261216_1323.log).
Single-process test up to $n=10^6$:
[`results/raw_kpr/single_process_test/`](../results/raw_kpr/single_process_test/).

## Part 4 — Beyond closure: parametric minimum cuts on mixed forests

If every arc $`(u,v)`$ has a finite capacity $`c_{uv}`$ instead of being a hard precedence,
the problem becomes a parametric minimum cut (parametric maximum flow): a precedence may be
broken, at cost $`c_{uv}`$. KPR solves this case too, in $`O(n\log n)`$ time and $`O(n)`$
space: the only change is that each message is clipped to $`[-c_{kq},\, c_{qk}]`$ instead
of at $`0`$. Derivation, algorithm and an exact check against brute force:
[**Parametric minimum cuts on mixed forests with KPR**](KPR_PARAMETRIC_FLOWS.md).
