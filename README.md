# Parametric Closure on Forests — Source Code, Instances & Results

[![C++ validation](https://github.com/fabiofurini/parametric-closure-forests/actions/workflows/ci.yml/badge.svg)](https://github.com/fabiofurini/parametric-closure-forests/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)

C++ implementation, benchmark infrastructure, reproducible instances and
raw/processed results for:

> **"Parametric maximum closure on precedence forests"**
> Valerio Dose, Fabio Furini, Marco Locatelli
> [arXiv:2606.22018](https://arxiv.org/abs/2606.22018)

Code, instance generators, benchmark instances and results all live in
this one repository.

**→ [Browse the computational report](docs/report/)** — every table, plot and
observation of the experimental study, as navigable pages (the same content as
[`report/computational_report.pdf`](report/computational_report.pdf)).

The notation follows the manuscript: each vertex has integral profit
$p_i$, strictly positive integral weight $w_i$, and affine contribution
$p_i-\lambda w_i$. A directed arc `(u,v)` means `x_u <= x_v`.

<p align="center">
  <img src="docs/images/closure_layers_example.png" alt="Optimal parametric closure on a 7-vertex example" width="520">
</p>

Each node shows $p_i \mid w_i$, with the small number beside it the vertex
index. For $\lambda$ above 2 the optimal closed set is empty; as $\lambda$
falls past each breakpoint $\lambda_1=2$, $\lambda_2=\tfrac23$,
$\lambda_3=\tfrac12$, one more closure layer becomes worth including, and
the optimal solution only ever grows: $\mathcal M_1=\{1,5\}$, then
$\mathcal M_2=\mathcal M_1\cup\{2,4,7\}$, then
$\mathcal M_3=\mathcal M_2\cup\{3,6\}=\mathcal I$. Every algorithm in this
repository computes this whole nested sequence — all breakpoints and all
closure layers — in one call, rather than solving the plain (non-parametric)
closure problem separately at each $\lambda$.

---

## Algorithms

| Flag | Name | Description | Complexity |
|---|---|---|---|
| `pac` | **PaC** | Peel-and-Contract — direct-scan reference algorithm, arbitrary forest orientation | $O(n^2)$ |
| `dpac` | **DPaC** | Dual of `pac` (increasing ratio order) | $O(n^2)$ |
| `hpac` | **HPaC** | Heap-based Peel-and-Contract; constants reduced in December 2026, see [`docs/HIPAC_HOPAC.md`](docs/HIPAC_HOPAC.md) | $O(n^2\log n)$ worst case, $O(n\log n)$ typical |
| `hpac_pd` | **HPaC-PD** | HPaC with the primal-dual local rule (December 2026): HIPaC/HOPaC steps on the extreme blocks when they apply, HPaC steps otherwise; $O(n\log n)$ on stars, see [`docs/HIPAC_HOPAC.md`](docs/HIPAC_HOPAC.md) | as `hpac` |
| `dhpac` | **DHPaC** | Dual of `hpac` | as `hpac` |
| `hipac` | **HIPaC** | Heap-based In-tree Peel-and-Contract (in-forests only); data structures rewritten in December 2026, see [`docs/HIPAC_HOPAC.md`](docs/HIPAC_HOPAC.md) | $O(n\log n)$ |
| `hipac_local` | **HIPaC-local** | HIPaC's contractions selected bottom-up with per-subtree heaps (Pardalos–Xue order), December 2026 | $O(n\log n)$ |
| `hopac` | **HOPaC** | Heap-based Out-tree Peel-and-Contract (out-forests only); data structures rewritten in December 2026, see [`docs/HIPAC_HOPAC.md`](docs/HIPAC_HOPAC.md) | $O(n\log n)$ |
| `hopac_local` | **HOPaC-local** | Dual of `hipac_local` | $O(n\log n)$ |
| `rac` | **RaC** | Rake-and-Compress / top-tree algorithm, any tree | $O(n\log n)$ |
| `static_pac` | **Static PaC** | Peel-and-Contract with static priorities (December 2026): every arc's priority computed once in three passes, then one sorted arc list, a sink heap and union-find; any forest, see [`docs/STATIC_PAC.md`](docs/STATIC_PAC.md) | $O(n\log n)$ |
| — | **FPHPF** | Fully parametric pseudoflow / HPF (Hochbaum group, v2 2025), third-party comparison baseline | $O(mn\log n)$ |

`PaC`'s two moves (peel the current best final vertices, contract an arc)
are the same pair as `RaC`'s own rake/compress, under a direct-scan or
lazy-heap schedule instead of balanced top-tree rounds. Every algorithm
returns the same object: the ordered sequence of closure layers with exact
rational thresholds, computed with exact integer/rational arithmetic. Every
decision is exact. The December 2026 codes (`hipac`, `hopac`, their `_local`
versions, `hpac`, `hpac_pd`) first compare two ratios as doubles, but they
trust the doubles only when these differ beyond their proven rounding error;
otherwise they use the exact 128-bit comparison.

### HPaC's heap policy (why space is genuinely O(n))

`hpac` (and its dual `dhpac`) keep their candidate heaps within a constant
factor of the live candidate count by a periodic full rebuild that drops
stale lazy-deletion entries. This is what makes the implementation's space
bound match the algorithm's $O(n)$ space theorem on *every* input,
including high-degree hubs: a push-only lazy-deletion heap (kept as
`hpac_lazy`, internal reference) re-pushes one entry per incident edge at
every hub touch and grows to $\Theta(n^2)$ entries on the `star-mixed`
family — measured RSS grows ×100 for n ×10, exhausting an 8 GB ceiling by
`n=20000`. The rebuild policy is also measured *faster* than the lazy heap
(~2× on large random forests, ~4× on stars), with bit-identical output on
every instance tested. `hpac_eager` (an update-in-place `std::set`
variant, also $O(n)$ space) and `hpac_bounded` (an alias of `hpac`) remain
available; all variants are covered by every exhaustive-oracle and
differential-testing check in `pcf_tests`.

### The comparison with parametric pseudoflow

The external baseline is Hochbaum's **fully parametric** HPF solver
(`pseudoflow-parametric-cut-v2`, May 2025, downloaded by
`third_party/fphpf/fetch.sh` from the authors' repository — its source is not
redistributed here): given the
instance and a parameter range only, it locates every breakpoint by itself,
so it solves exactly the problem the algorithms above solve and can be raced
against them with no information passing from one side to the other
(`tools/race_fphpf.py`). Both sides are timed on the same instance in the
same session -- the solver's own internal solve timer, input parsing
excluded, against `hpac`'s in-process time -- as medians of 11 repetitions.
From the solver's output only the *partition* into closure layers is taken;
every breakpoint is then recomputed exactly as P(I_r)/W(I_r), so none of its
floating-point values enters the comparison. Disagreements are reported per
instance and never silently accepted: from n = 10^4 on the solver's fixed
`TOL = 1E-7` merges consecutive layers closer than about 2e-7 (see
`third_party/fphpf/UPSTREAM_README.md`). Correctness of the algorithms in
this repository is established independently of any external solver
(`docs/VALIDATION.md`: exhaustive enumeration oracle plus cross-algorithm
differential agreement).

---

## Quick start

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure

build/pcf_solve --instance instances/mixed_tree.pcf --algorithm rac
```

**Input format** (`.pcf`, one-based vertex ids — full
grammar in [`docs/INSTANCE_FORMAT.md`](docs/INSTANCE_FORMAT.md)):

```text
pcf 1
n 4
profits 10 3 8 -2
weights 2 1 4 1
arcs 3
1 2
3 2
4 3
```

---

## Repository structure

```text
include/, src/     C++ library, CLI solver (pcf_solve) and benchmark runner (pcf_benchmark)
tests/             CTest suite (pcf_tests) — exhaustive oracle + differential checks
tools/             instance generators, benchmark runner, FPHPF converter and race driver,
                   aggregation/reporting/packaging pipeline (Python + shell)
third_party/fphpf/ fetch script + 2-line printf patch for the upstream fully-parametric HPF (source not redistributed)
instances/         committed small fixtures + manifests; bulk archives are
                   generated, not committed (see docs/REPRODUCIBILITY.md)
results/           raw and processed campaign data, LaTeX table fragments
report/            standalone technical report: the full computational study,
                   with the by-density and by-family breakdowns the manuscript
                   has no room for
docs/              full documentation — see below
```

For the full module-by-module breakdown, see
[`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md).

---

## Documentation

Each topic has its own page:

| Page | Covers |
|---|---|
| [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md) | Code layout, algorithm signatures, data model, executables, analysis pipeline |
| [`docs/VALIDATION.md`](docs/VALIDATION.md) | The two independent correctness layers (exhaustive enumeration oracle, cross-algorithm differential testing), sanitizers, CI |
| [`docs/INSTANCE_FORMAT.md`](docs/INSTANCE_FORMAT.md) | The `.pcf` file grammar |
| [`docs/INSTANCE_GENERATION.md`](docs/INSTANCE_GENERATION.md) | The six topology families and six affine-coefficient families, and how each is built |
| [`docs/EXPERIMENTAL_PROTOCOL.md`](docs/EXPERIMENTAL_PROTOCOL.md) | Measurement protocol, statistics, and the official campaign design (A–E, G) |
| [`docs/RAC_SPECIFICATION.md`](docs/RAC_SPECIFICATION.md) | `RaC`'s implementation contract, frozen against the manuscript |
| [`docs/RAC_AUDIT.md`](docs/RAC_AUDIT.md) | Line-by-line audit of the ported `RaC` source against that contract |
| [`docs/STATIC_PAC.md`](docs/STATIC_PAC.md) | Static PaC (December 2026): the algorithm, its checks, and the comparison with KPR on the official instances and up to $10^6$ vertices |
| [`docs/HIPAC_HOPAC.md`](docs/HIPAC_HOPAC.md) | The December 2026 implementations of HIPaC/HOPaC (and their local versions), HPaC and HPaC-PD: what was slow in v0.4.0, what changed, the checks, and the campaign on the official instances against v0.4.0 and KPR |
| [`docs/REPRODUCIBILITY.md`](docs/REPRODUCIBILITY.md) | Regenerating instances, rebuilding tables, the clean-clone independence checklist, release contents |
| [`docs/report/`](docs/report/) | The full computational report, one page per section: results, tables, plots and the reading of each figure |

---

## Instances, data & reproducibility

Instances and results live in this same repository, alongside the code:

- `instances/manifests/*.json` — deterministic identifier, topology
  classification, coefficient bounds and SHA-256 checksum for every
  instance, so any regenerated or downloaded archive can be verified
  byte-for-byte (`docs/REPRODUCIBILITY.md`).
- `results/raw/*.csv` — one immutable row per (instance, algorithm,
  repetition), produced by `pcf_benchmark`.
- `results/processed/` and `results/tables/*.tex` — aggregated medians/IQRs
  and the exact LaTeX table fragments used in the manuscript and the
  technical report; regenerated from raw data by `tools/build_report.sh`,
  never hand-typed.

Bulk instance archives (up to $n=100\,000$) and the matching raw/processed
results are attached to
[**GitHub releases**](https://github.com/fabiofurini/parametric-closure-forests/releases)
rather than committed to git history. See
[`docs/REPRODUCIBILITY.md`](docs/REPRODUCIBILITY.md) for the exact
regeneration commands, the full campaign pipeline
(`tools/run_official_campaigns.sh`, `tools/race_fphpf.py`,
`tools/build_report.sh`, `tools/package_release.sh`), and the release
contents.

---

## An algorithm from the literature: KPR

The repository also contains **KPR** (`--algorithm kpr`), which is not an algorithm of
the paper. It is the tree dynamic program of Kolmogorov, Pock and Rolinek, *Total
variation on a tree* (SIAM J. Imaging Sci. 9(2):605–636, 2016,
[doi:10.1137/15M1010257](https://doi.org/10.1137/15M1010257)), combined with Hochbaum's
threshold theorem (J. ACM 48(4):686–701, 2001,
[doi:10.1145/502090.502093](https://doi.org/10.1145/502090.502093)), and specialized here
to parametric closure. It handles any forest in $O(n\log n)$ time and $O(n)$ space, with
exact arithmetic, and it is fastest on every instance of a paired run on the official
campaigns. It was added after release
[v0.4.0](https://github.com/fabiofurini/parametric-closure-forests/tree/v0.4.0), the
version cited by the paper.

**→ [`docs/KPR.md`](docs/KPR.md)**: how it is derived, its similarities with and
differences from our algorithms, and the results.

---

## Citation

See [`CITATION.cff`](CITATION.cff).
