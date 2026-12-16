# KPR for parametric closure: derivation, and comparison with RaC

This note explains how the `kpr` algorithm (`src/kpr.cpp`) is obtained from published
results, and how it relates to our RaC algorithm. Notation follows [DFL26]: vertex $v$ has
integral profit $p_v$ and integral weight $w_v>0$; an arc $(u,v)$ means $x_u\le x_v$ (if $u$
is in the closure, so is $v$); for every $\lambda$ we want a maximum closure of
$\sum_{v\in S}(p_v-\lambda w_v)$, and the output is the sequence of closure layers with
their exact thresholds.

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
closure layer that contains $v$ [DFL26]. Consider the weighted $L_2$ isotonic regression

$$
\min_{x\in\mathbb R^V}\ \sum_v \Big(\tfrac12 w_v x_v^2 - p_v x_v\Big)
\quad\text{s.t.}\quad x_u\le x_v\ \ \forall (u,v)\in A. \tag{IR}
$$

Its objective is strictly convex ($w_v>0$), so it has a unique minimizer $x^\star$.

Hochbaum's threshold theorem [H01], stated as Theorem 1 in [KPR16], says the following.
Let $f_v$ be the unary terms of a separable convex problem with "monotone" pairwise terms.
For fixed $\lambda$, define the binary problem
$\min_y \sum_v f_v'(\lambda)\,y_v + (\text{pairwise terms on } y)$. Then its minimal
minimizer is $\{v : x^\star_v \ge \lambda\}$.

In (IR), $f_v'(\lambda)=w_v\lambda-p_v$ and the pairwise terms are the hard constraints
$y_u\le y_v$. The binary problem is therefore $\min_{S \text{ closed}} \sum_{v\in S}
(w_v\lambda - p_v)$, i.e. exactly our maximum closure at $\lambda$. Hence:

> $\{v: x^\star_v\ge\lambda\}$ is the minimal optimal closure for every $\lambda$, so
> $\theta_v = x^\star_v$ for every $v$, and the closure layers are the **level sets** of
> $x^\star$ (the value of a level set $L$ is $P(L)/W(L)$).

The implementation checks this last identity at run time: every level set's $P/W$ must
equal its computed value, otherwise it throws.

### Step 2. Our constraints are KPR edge terms with one infinite side

[KPR16] minimize $\sum_v f_v(x_v) + \sum_{(i,j)\in E} f_{ij}(x_j-x_i)$ on a tree whose edges
$E$ are oriented towards a root. In the convex case (their Sec. 4) the edge term is
$f_{ij}(z)=w^-_{ij}z$ for $z<0$ and $w^+_{ij}z$ for $z\ge0$, with $w^-_{ij}\le w^+_{ij}$.

Root each component of our forest at any vertex. For a child $c$ with parent $q$:

- for an arc $(c,q)$ ($x_c\le x_q$), take $w^-=-\infty$ and $w^+=0$;
- for an arc $(q,c)$ ($x_q\le x_c$), take $w^-=0$ and $w^+=+\infty$.

So orientations may be mixed freely: KPR allow different $w^-$ and $w^+$ on every edge.

### Step 3. KPR Algorithm 2, specialized

Algorithm 2 of [KPR16] passes **derivatives** of the dynamic-programming messages from the
leaves to the root, then fixes the variables from the root to the leaves. With
$g_k(z)=f_k'(z)=w_kz-p_k$, the forward pass computes, for every vertex $k$:

$$
\hat m_k(z) = g_k(z) + \sum_{c\ \text{child of}\ k} m_c(z),\qquad
m_k = \operatorname{clip}_{[w^-,w^+]}(\hat m_k).
$$

The backward pass then sets $x_k=\operatorname{clip}_{[\lambda^-_k,\lambda^+_k]}(x_{\text{parent}})$,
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
- **$\min(\hat m_k,0)$**: pop the right-most breakpoints while $\hat m_k$ is positive
  there. The zero then lies on the right-most remaining piece:
  $\ell_k=-b^+/a^+=P(F)/W(F)$. Insert one breakpoint $(\ell_k,-a^+,-b^+)$; to its right
  the message is now identically $0$.
- **$\max(\hat m_k,0)$**: the same from the left, inserting $(\ell_k,a^-,b^-)$.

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

## Part 2 — KPR and RaC

Marco's note of 16 Dec 2026 (in the private paper repository) made this comparison first.
What follows agrees with it and adds what the implementation and the measurements show.

### What they have in common

- **Same family of algorithms.** Both are dynamic programs on the tree over parametric,
  piecewise-linear functions of $\lambda$ attached to substructures. Both have a
  bottom-up phase that builds these functions and a top-down phase that recovers every
  threshold. Both handle mixed orientations and several components, and both are exact
  in integer and rational arithmetic.
- **Same quantities.** For a vertex $i$ and its subtree $T_i$, let
  $F^\sigma_i(\lambda)=\max\{\sum_{v\in T_i}(p_v-\lambda w_v)x_v : x \text{ closed},
  x_i=\sigma\}$ for $\sigma\in\{0,1\}$. RaC's cluster functions $f^\sigma_{\mathcal C}$
  with border $\{i\}$ are these $F^\sigma_i$, up to the contribution of $i$. KPR's message
  is their difference: $\hat m_i(\lambda) = -(F^1_i(\lambda)-F^0_i(\lambda))$.
  Marco verified this numerically on 600 random trees.
- **Same elementary operations.**
  - **Rake ↔ message sum.** Both add up the functions of the subtrees hanging from the
    same vertex.
  - **Compress1 ↔ clip.** Internalizing a vertex $c$ with border $\{c,q\}$ through the
    arc $(c,q)$ gives $f'^1-f'^0=\max\{0,F^1_c-F^0_c\}$, i.e. $m_c=\min(\hat m_c,0)$:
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

### What the measurements show

Paired campaign, 4,860 official instances, all algorithms in the same invocation
(`KPR_EXPERIMENT_2026-12-16/campaign` in the private paper repository):

| | RaC / KPR (time) |
|---|---|
| campaigns B, E, $n\le 1000$ | 5.4–6.6 |
| campaign C (mixed forests), $n=10^4\to10^5$ | 9.4 → 29.9 |
| campaign D (path, binary tree, star), $n$ up to $10^5$ | 7.4–19 |
| campaign E (in-/out-forests), $n=10^5$ | 23–27 |

In a separate test up to $n=10^6$, with one process per algorithm, RaC used about 9 times
the memory of KPR (2.2 GB against 0.25 GB). This is consistent with $O(n\log n)$ against
$O(n)$ space.
