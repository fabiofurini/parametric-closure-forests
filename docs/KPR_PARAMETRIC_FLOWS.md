# Parametric minimum cuts on mixed forests with KPR

This page shows how the KPR algorithm of [`KPR.md`](KPR.md) solves a more general problem:
**parametric minimum cut** (equivalently, parametric maximum flow) on a network whose arcs,
apart from those at the source and the sink, form a mixed forest with **finite
capacities**.

The link with the rest of the repository is simple:

- in the **closure** problem every arc $`(u,v)`$ is a hard precedence: if $`u`$ is in the
  closure, $`v`$ must be in it too;
- in the **flow** problem the arc has a capacity $`c_{uv}`$: the precedence may be broken,
  and breaking it costs $`c_{uv}`$.

Closure is the special case $`c_{uv}=+\infty`$. KPR handles finite capacities with no change
in complexity: $`O(n\log n)`$ time and $`O(n)`$ space. In fact finite weights are the case
treated in Sec. 4 of [KPR16]; infinite capacities are the limit case used in
[`KPR.md`](KPR.md).

**Status.** The C++ code of this repository (`src/kpr.cpp`) handles infinite capacities
only, because the instance format has no capacities. The general case below is checked by
an exact reference implementation in Python, [`tools/check_kpr_flows.py`](../tools/check_kpr_flows.py),
against brute force (see [Validation](#validation)).

## The problem

Let $`V`$ be a set of $`n`$ vertices and $`A`$ a set of arcs on $`V`$ whose underlying
undirected graph is a forest. Orientations are arbitrary, and both $`(u,v)`$ and $`(v,u)`$
may be present on the same edge. Every arc has a capacity $`c_{uv}\ge 0`$, possibly
$`+\infty`$. Every vertex has an integral profit $`p_v`$ and an integral weight $`w_v>0`$.

The network $`N(\lambda)`$ has a source $`s`$, a sink $`t`$, the arcs of $`A`$, an arc
$`(s,v)`$ of capacity $`\sigma_v(\lambda)`$ and an arc $`(v,t)`$ of capacity
$`\tau_v(\lambda)`$ for every vertex, with

```math
\sigma_v(\lambda) - \tau_v(\lambda) = p_v - \lambda\, w_v .
```

For example $`\sigma_v(\lambda)=\max(0,\, p_v-\lambda w_v)`$ and
$`\tau_v(\lambda)=\max(0,\, \lambda w_v-p_v)`$; or, when $`p_v\ge 0`$,
$`\sigma_v=p_v`$ and $`\tau_v(\lambda)=\lambda w_v`$.

For a source side $`S\subseteq V`$, the capacity of the cut is

```math
\mathrm{cap}_\lambda(S) = \sum_{v\in V} \sigma_v(\lambda) - \Phi_\lambda(S),
\qquad
\Phi_\lambda(S) = \sum_{v\in S} (p_v-\lambda w_v) - \sum_{(u,v)\in A:\ u\in S,\ v\notin S} c_{uv} .
```

So a minimum cut of $`N(\lambda)`$ is a set $`S`$ that maximizes $`\Phi_\lambda(S)`$: a
maximum closure in which every broken precedence $`(u,v)`$, with $`u\in S`$ and
$`v\notin S`$, costs $`c_{uv}`$. With all capacities infinite, $`\Phi_\lambda`$ is the
closure objective of [DFL26].

The goal is the whole parametric family: all values of $`\lambda`$ at which the minimum cut
changes, and the minimum cut between two consecutive values.

## Step 1. The convex problem (threshold theorem)

Consider

```math
\min_{x\in\mathbb{R}^V} \quad \sum_{v\in V}\left(\frac{1}{2}\, w_v x_v^2 - p_v x_v\right)
+ \sum_{(u,v)\in A} c_{uv}\, \max(0,\, x_u - x_v) .
```

For $`c_{uv}=+\infty`$ the last term is the hard constraint $`x_u\le x_v`$, and the problem
is the isotonic regression (IR) of [`KPR.md`](KPR.md). For finite $`c_{uv}`$, $`x_u>x_v`$ is
allowed and costs $`c_{uv}`$ per unit.

The objective is strictly convex ($`w_v>0`$), so it has a unique minimizer $`x^\star`$. For a
fixed $`\lambda`$, the binary problem of the threshold theorem ([H01]; Theorem 1 of [KPR16])
replaces each unary term by its derivative at $`\lambda`$ and keeps the pairwise terms:

```math
\min_{y\in\{0,1\}^V} \quad \sum_{v\in V}(w_v\lambda - p_v)\, y_v
+ \sum_{(u,v)\in A} c_{uv}\, \max(0,\, y_u - y_v) .
```

This is exactly $`\min_S -\Phi_\lambda(S)`$ with $`S=\lbrace v: y_v=1\rbrace`$. Hence:

> For every $`\lambda`$, $`S(\lambda)=\lbrace v : x^\star_v \ge \lambda\rbrace`$ is the source
> side of a minimum cut of $`N(\lambda)`$.

As in [GGT89], the minimum cuts are nested and change at most $`n`$ times: the breakpoints
of the family are the distinct values of $`x^\star`$, and between two consecutive values
the minimum cut does not change.

The value of each block is explicit. Let $`L`$ be a connected set of vertices with the same
value $`t`$ of $`x^\star`$. Then

```math
t = \frac{P(L) - c^{\downarrow}(L) + c^{\uparrow}(L)}{W(L)},
```

where $`P(L)`$ and $`W(L)`$ are the total profit and weight of $`L`$, $`c^{\downarrow}(L)`$
is the total capacity of the arcs leaving $`L`$ towards vertices with a smaller value, and
$`c^{\uparrow}(L)`$ is the total capacity of the arcs entering $`L`$ from vertices with a
larger value. These are the broken precedences: those leaving $`L`$ lower its threshold,
those entering $`L`$ raise it. With infinite capacities no precedence is broken and
$`t=P(L)/W(L)`$, the ratio of a closure layer.

## Step 2. The edge terms of KPR

[KPR16] minimize $`\sum_v f_v(x_v) + \sum f_{kq}(x_q-x_k)`$ on a tree rooted at any vertex,
with one term per edge between a child $`k`$ and its parent $`q`$, and

```math
f_{kq}(z) = \begin{cases} w^-_k\, z & z<0, \\ w^+_k\, z & z\ge 0, \end{cases}
\qquad w^-_k \le w^+_k .
```

With $`z=x_q-x_k`$, the arc $`(k,q)`$ costs $`c_{kq}\max(0,-z)`$ and the arc $`(q,k)`$
costs $`c_{qk}\max(0,z)`$. So

```math
w^-_k = -c_{kq}, \qquad w^+_k = c_{qk},
```

with capacity $`0`$ for a missing arc. With one infinite side this gives back the table of
[`KPR.md`](KPR.md), Step 2: arc $`(k,q)`$ is $`w^-=-\infty,\ w^+=0`$; arc $`(q,k)`$ is
$`w^-=0,\ w^+=+\infty`$.

## Step 3. The algorithm

Root every component. With $`C(k)`$ the children of $`k`$, the forward pass (leaves to
root) computes

```math
\hat m_k(z) = w_k z - p_k + \sum_{c\in C(k)} m_c(z)
```

```math
m_k(z) = \min\left(\max\left(\hat m_k(z),\, -c_{kq}\right),\, c_{qk}\right)
```

that is, $`\hat m_k`$ clipped to $`[-c_{kq},\, c_{qk}]`$. Each $`\hat m_k`$ is continuous,
piecewise linear, with slope at least $`w_k>0`$, so it crosses every level exactly once. Let

- $`\lambda^-_k`$ be the point where $`\hat m_k = -c_{kq}`$ ($`-\infty`$ if $`c_{kq}=+\infty`$);
- $`\lambda^+_k`$ be the point where $`\hat m_k = c_{qk}`$ ($`+\infty`$ if $`c_{qk}=+\infty`$).

The backward pass (root to leaves) sets

- $`x^\star_r`$ = the zero of $`\hat m_r`$ for every root $`r`$;
- $`x^\star_k = \min\left(\max\left(x^\star_q,\, \lambda^-_k\right),\, \lambda^+_k\right)`$
  for every other vertex.

The rule is easy to read. Vertex $`k`$ follows its parent, but only inside
$`[\lambda^-_k,\lambda^+_k]`$. Outside it, following the parent would cost more than
breaking the arc between them: there $`x^\star_k\ne x^\star_q`$ and the arc pays its
capacity. With $`c_{kq}=+\infty`$ and no arc $`(q,k)`$, this is
$`x^\star_k=\min(\ell_k,\, x^\star_q)`$ of [`KPR.md`](KPR.md), with $`\ell_k`$ the zero of
$`\hat m_k`$.

Finally, sort the values $`x^\star_v`$: the distinct values are the breakpoints, and
$`S(\lambda)=\lbrace v: x^\star_v\ge\lambda\rbrace`$.

## Step 4. Data structure, arithmetic and complexity

The representation of [`KPR.md`](KPR.md), Step 4 and Step 5 is unchanged: left and right
asymptotes, plus a multiset of breakpoints in two mergeable heaps (one by minimum, one by
maximum) with lazy deletion. Only the clip levels change.

- **Clip from above**, at level $`c_{qk}`$. Pop the right-most breakpoints while $`\hat m_k`$ is
  above $`c_{qk}`$ there. On the remaining right piece $`\hat m_k(z)=a^+z+b^+`$, so
  $`\lambda^+_k=(c_{qk}-b^+)/a^+`$. Insert the breakpoint
  $`(\lambda^+_k,\ -a^+,\ c_{qk}-b^+)`$: to its right the message is the constant $`c_{qk}`$.
- **Clip from below**, at level $`-c_{kq}`$. The same from the left.
- Both clips may now apply to the same vertex, when both arcs $`(k,q)`$ and $`(q,k)`$ exist.

Every clip inserts at most one breakpoint, so there are at most $`2n`$ breakpoints, each
inserted and removed once: $`O(n\log n)`$ time and $`O(n)`$ space, as for closure.

Arithmetic stays exact. On every piece, $`\hat m_k(z) = W(F)\,z - P(F) + K`$, where $`F`$
is a set of vertices and $`K`$ is a signed sum of capacities. With integral profits,
weights and capacities, every slope and intercept is an integer, and every breakpoint is a
ratio of integers. The 128-bit comparisons of `src/kpr.cpp` carry over, with capacities
added to the bounds on the sums of profits.

## What the C++ code would need

`compute_kpr` in [`src/kpr.cpp`](../src/kpr.cpp) already has the forward pass, the heaps
and the backward pass. Extending it to capacities means:

1. a capacity per arc in the instance format (infinite when absent, so that existing
   instances keep their meaning), and antiparallel arcs on the same edge;
2. clip levels $`-c_{kq}`$ and $`c_{qk}`$ instead of $`0`$, possibly both on one vertex;
3. the backward rule of Step 3 with both $`\lambda^-_k`$ and $`\lambda^+_k`$;
4. output: the breakpoints and nested cuts; the layer check of `KPR.md` (layer value
   $`=P/W`$) becomes the block formula of Step 1.

## Validation

[`tools/check_kpr_flows.py`](../tools/check_kpr_flows.py) is a self-contained reference
implementation with exact rational arithmetic (explicit piecewise-linear messages, no
heaps). On 400 random mixed trees with up to 7 vertices, random orientations, antiparallel
arcs, finite capacities from 0 to 6 and some infinite ones, it checks at 2,730 values of
$`\lambda`$ (every breakpoint, the midpoints between them, and one value beyond each end):

- that $`S(\lambda)=\lbrace v: x^\star_v\ge\lambda\rbrace`$ maximizes $`\Phi_\lambda`$, by
  enumeration of all $`2^n`$ sets;
- the block formula of Step 1 on every block.

No discrepancy was found.

## References

- [DFL26] V. Dose, F. Furini, M. Locatelli. *Parametric maximum closure on precedence
  forests.* [arXiv:2606.22018](https://arxiv.org/abs/2606.22018), 2026.
- [GGT89] G. Gallo, M. D. Grigoriadis, R. E. Tarjan. *A fast parametric maximum flow
  algorithm and applications.* SIAM Journal on Computing 18(1):30–55, 1989.
  [doi:10.1137/0218003](https://doi.org/10.1137/0218003).
- [H01] D. S. Hochbaum. *An efficient algorithm for image segmentation, Markov random
  fields and related problems.* Journal of the ACM 48(4):686–701, 2001.
  [doi:10.1145/502090.502093](https://doi.org/10.1145/502090.502093).
- [KPR16] V. Kolmogorov, T. Pock, M. Rolinek. *Total variation on a tree.* SIAM Journal on
  Imaging Sciences 9(2):605–636, 2016. [doi:10.1137/15M1010257](https://doi.org/10.1137/15M1010257).
