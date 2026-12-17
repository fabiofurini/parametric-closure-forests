# HIPaC and HOPaC: O(n log n) data structures (December 2026)

HIPaC (in-forests) and HOPaC (out-forests) are the heap-based Peel-and-Contract
algorithms of [DFL26] for the two orientations in which every vertex has at most one
successor (HIPaC) or at most one predecessor (HOPaC). Their greedy rule is that of Horn
and Sidney for 1|tree|Σw<sub>j</sub>C<sub>j</sub>. This page documents a rewrite of their
data structures, made after an audit of the code on 17 December 2026: what was wrong in
the v0.4.0 implementation, what changed, how it was checked, and how the new code compares
with the old one and with [KPR](KPR.md) on the official instances.

**The greedy rule is unchanged.** Same choices, same tie-breaking (smallest vertex), same
closure layers: the old and new codes return identical layer sequences on every instance
tested below. Only the representation of blocks and arcs changed. The v0.4.0 release
cited in the paper is not modified.

## 1. The problem in v0.4.0

HIPaC repeatedly takes the block of maximum ratio P/W. If the block has no live successor
it is peeled as a closure layer; otherwise it is contracted into the block of its
successor. HOPaC is the dual (minimum ratio, predecessor). In v0.4.0 every contraction of
a block u into a block v did two things whose cost is not bounded by the heap operations:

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

## 2. The new data structures

Shared implementation for both orientations:
[`src/internal/specialized_pac.hpp`](../src/internal/specialized_pac.hpp).

- **Members as linked lists.** Each block keeps the head and tail of a list of its
  vertices; a contraction concatenates two lists in O(1). The vertices of a layer are
  listed once, when the layer is peeled.
- **Blocks as union-find** (union by size, path compression). The root of each set stores
  the live representative of the block, or −1 once the block has been peeled.
- **No arc is rewritten.** A block with representative r is the subtree hanging from r,
  so its unique outgoing arc (HIPaC) or incoming arc (HOPaC) is the original arc of r.
  Every vertex keeps only that original neighbour. When a block is taken from the heap,
  its neighbour block is found with one `find`; if that block has been peeled, the block
  is final and is peeled, otherwise it is contracted into it.
- **Exact arithmetic.** Ratios are compared as 128-bit cross products of the integer
  totals (weights are positive), with no normalization.

Cost: n extractions, at most n − 1 contractions, at most 2n − 1 heap entries in total,
and O(n α(n)) for union-find. **O(n log n) time and O(n) space.**

## 3. Correctness checks

- The full `pcf_tests` suite: HIPaC and HOPaC against the enumeration oracle on 6,000
  in-forests and 6,000 out-forests with up to 11 vertices, and against HPaC and KPR on
  2,000 + 2,000 forests with up to 500 vertices.
- Old (v0.4.0) and new code on the 2,880 in- and out-forests of campaign E with seeds 0–2:
  identical layer sequences on every instance.
- The adversarial instances of Section 4 and the campaign of Section 5: identical layer
  sequences for the old code, the new code and KPR on every instance.

## 4. Adversarial instances

Generator: [`tools/generate_adversarial_specialized.py`](../tools/generate_adversarial_specialized.py)
(`path` and `leaves` families of Section 1, in-forest version for HIPaC and its dual
out-forest version for HOPaC). Driver:
[`tools/run_specialized_adversarial.sh`](../tools/run_specialized_adversarial.sh). Each
algorithm in its own process (so peak memory is per algorithm), median of 3 repetitions,
one core. Raw data: [`results/raw_specialized/adversarial.csv`](../results/raw_specialized/adversarial.csv).

| family | algorithm | n | v0.4.0 | new | KPR | v0.4.0 memory | new memory |
|---|---|---:|---:|---:|---:|---:|---:|
| path in | HIPaC | 1,000 | 0.82 ms | 0.23 ms | 0.18 ms | 6 MB | 4 MB |
| path in | HIPaC | 4,000 | 11 ms | 0.98 ms | 0.79 ms | 35 MB | 4 MB |
| path in | HIPaC | 16,000 | 162 ms | 4.27 ms | 3.39 ms | 496 MB | 6 MB |
| path in | HIPaC | 32,000 | 638 ms | 9.34 ms | 7.51 ms | 1964 MB | 9 MB |
| path out | HOPaC | 1,000 | 0.80 ms | 0.22 ms | 0.17 ms | 6 MB | 4 MB |
| path out | HOPaC | 4,000 | 11 ms | 0.96 ms | 0.80 ms | 35 MB | 5 MB |
| path out | HOPaC | 16,000 | 179 ms | 4.84 ms | 4.14 ms | 496 MB | 6 MB |
| path out | HOPaC | 32,000 | 644 ms | 9.70 ms | 7.43 ms | 1964 MB | 9 MB |
| leaves in | HIPaC | 1,000 | 18 ms | 0.20 ms | 0.24 ms | 5 MB | 4 MB |
| leaves in | HIPaC | 4,000 | 291 ms | 0.93 ms | 0.87 ms | 13 MB | 4 MB |
| leaves in | HIPaC | 16,000 | 5.9 s | 4.47 ms | 4.25 ms | 131 MB | 6 MB |
| leaves in | HIPaC | 32,000 | 26.7 s | 9.17 ms | 8.35 ms | 502 MB | 9 MB |
| leaves out | HOPaC | 1,000 | 19 ms | 0.21 ms | 0.29 ms | 5 MB | 4 MB |
| leaves out | HOPaC | 4,000 | 325 ms | 0.91 ms | 1.12 ms | 12 MB | 5 MB |
| leaves out | HOPaC | 16,000 | 5.8 s | 5.47 ms | 6.28 ms | 131 MB | 6 MB |
| leaves out | HOPaC | 32,000 | 25.6 s | 9.50 ms | 11 ms | 502 MB | 8 MB |

All sizes (1,000 to 32,000, doubling) are in the raw data; layer sequences are identical for the three codes on all 24 instances. From n = 16,000 to n = 32,000 the v0.4.0 time grows by about 4× (quadratic) and its memory on the path family reaches 2 GB; the new code grows by about 2× and stays within a few MB of KPR.

## 5. Campaign on the official instances

CAMPAIGN_SECTION

## References

- [DFL26] V. Dose, F. Furini, M. Locatelli. *Parametric maximum closure on precedence
  forests.* [arXiv:2606.22018](https://arxiv.org/abs/2606.22018), 2026.
- [KPR16] V. Kolmogorov, T. Pock, M. Rolinek. *Total variation on a tree.* SIAM Journal on
  Imaging Sciences 9(2):605–636, 2016.
  [doi:10.1137/15M1010257](https://doi.org/10.1137/15M1010257).
