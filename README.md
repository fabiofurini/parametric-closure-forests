# Parametric Closure on Forests — Source Code, Instances & Results

> **Private development branch `kpr`** (repository `parametric-closure-forests-private`,
> shared with the co-authors only). The public repository
> [`parametric-closure-forests`](https://github.com/fabiofurini/parametric-closure-forests)
> is unchanged at release v0.4.0, the version cited by the paper and by arXiv:2606.22018.
>
> **What this branch adds to v0.4.0** (December 2026, after the TALG desk reject, which
> pointed to Kolmogorov–Pock–Rolinek 2016):
>
> - **`kpr`**: the Kolmogorov–Pock–Rolinek tree dynamic program [KPR16] combined with
>   Hochbaum's threshold theorem [H01], specialized to parametric closure: any forest, $O(n\log n)$ time, $O(n)$ space, exact integer arithmetic.
>   Code in [`src/kpr.cpp`](src/kpr.cpp); how it works in
>   [KPR: the isotonic-regression route](#kpr-the-isotonic-regression-route); how it is
>   derived from [KPR16] and [H01], and how it compares with RaC, in
>   [`docs/KPR.md`](docs/KPR.md).
> - **Tests**: KPR is checked by `pcf_tests` against the enumeration oracle and against
>   PaC/HPaC on the same instances as every other algorithm
>   ([`docs/VALIDATION.md`](docs/VALIDATION.md)).
> - **Paired campaign**: [`tools/run_kpr_campaigns.sh`](tools/run_kpr_campaigns.sh) reruns
>   campaigns B, C, D and E of the paper on seeds 0–2 (4,860 official instances, verified
>   by sha256) with KPR in the same `pcf_benchmark` invocation as HPaC, RaC and
>   HIPaC/HOPaC, 6 lanes on 6 P-cores. Result (16 Dec 2026): 69,552 runs, 0 failures,
>   identical layer sequences on every instance, and **KPR is the fastest algorithm on
>   every instance**. At $n=10^5$, HPaC/KPR ≈ 3.5, RaC/KPR ≈ 24–30 and
>   HIPaC (or HOPaC)/KPR ≈ 1.8. The raw CSVs and the analysis are in the private paper
>   repository (`parametric-closure-forests-paper`, folder `KPR_EXPERIMENT_2026-12-16`);
>   rerunning the script writes them to `results/raw_kpr/` (not committed).
>
> **References**
>
> - [DFL26] V. Dose, F. Furini, M. Locatelli. *Parametric maximum closure on precedence
>   forests*. [arXiv:2606.22018](https://arxiv.org/abs/2606.22018), 2026 (desk-rejected by
>   ACM TALG, TALG-2026-0145, 16 Dec 2026).
> - [KPR16] V. Kolmogorov, T. Pock, M. Rolinek. *Total variation on a tree*. SIAM Journal
>   on Imaging Sciences 9(2):605–636, 2016.
>   [doi:10.1137/15M1010257](https://doi.org/10.1137/15M1010257),
>   [arXiv:1502.07770](https://arxiv.org/abs/1502.07770). Algorithm 2 and Sec. 4.2
>   (mergeable double-ended priority queues, $O(n\log n)$ on trees); Theorem 1 (due to
>   Hochbaum) links the thresholds to the continuous problem.
> - [H01] D. S. Hochbaum. *An efficient algorithm for image segmentation, Markov random
>   fields and related problems*. Journal of the ACM 48(4):686–701, 2001.
>   [doi:10.1145/502090.502093](https://doi.org/10.1145/502090.502093).
>
> Everything below is the v0.4.0 README, extended with KPR where relevant.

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
| `hpac` | **HPaC** | Heap-based Peel-and-Contract | $O(n^2\log n)$ worst case, $O(n\log n)$ typical |
| `dhpac` | **DHPaC** | Dual of `hpac` | as `hpac` |
| `hipac` | **HIPaC** | Heap-based In-tree Peel-and-Contract (in-forests only) | $O(n\log n)$ |
| `hopac` | **HOPaC** | Heap-based Out-tree Peel-and-Contract (out-forests only) | $O(n\log n)$ |
| `rac` | **RaC** | Rake-and-Compress / top-tree algorithm, any tree | $O(n\log n)$ |
| `kpr` | **KPR** | Kolmogorov–Pock–Rolinek (2016) tree dynamic program for weighted $L_2$ isotonic regression, specialized to closure; any forest, $O(n)$ space ([details](#kpr-the-isotonic-regression-route)) | $O(n\log n)$ |
| — | **FPHPF** | Fully parametric pseudoflow / HPF (Hochbaum group, v2 2025), third-party comparison baseline | $O(mn\log n)$ |

`PaC`'s two moves (peel the current best final vertices, contract an arc)
are the same pair as `RaC`'s own rake/compress, under a direct-scan or
lazy-heap schedule instead of balanced top-tree rounds. Every algorithm
returns the same object: the ordered sequence of closure layers with exact
rational thresholds, computed with exact integer/rational arithmetic
throughout — no floating point in any decision path.

### KPR: the isotonic-regression route

With strictly positive weights, the threshold $\theta_v$ at which vertex $v$
enters the optimal closure is the value of $v$ in the weighted $L_2$ isotonic
regression $\min \sum_v (w_v x_v^2/2 - p_v x_v)$ s.t. $x_u \le x_v$ for every arc
$(u,v)$, and the closure layers are its level sets (Hochbaum's threshold
theorem [H01]; Theorem 1 in Kolmogorov, Pock and Rolinek, *Total variation on
a tree*, SIAM J. Imaging Sci. 9(2):605–636, 2016,
[doi:10.1137/15M1010257](https://doi.org/10.1137/15M1010257) [KPR16]).
`kpr` implements their Algorithm 2 with the mergeable double-ended priority
queues of their Sec. 4.2, specialized to precedence arcs (edge terms with one
infinite side): one leaves-to-root pass on piecewise-linear derivative
messages and one root-to-leaves pass, $O(n\log n)$ time and $O(n)$ space on
any forest. Every message piece is $W(F)\,z - P(F)$ for a vertex set $F$, so
the implementation stores integer slopes and intercepts and rational
breakpoints and is exact, like every other algorithm here. The queues are
pairs of leftist heaps with lazy deletion. See [`src/kpr.cpp`](src/kpr.cpp).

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
build/pcf_solve --instance instances/mixed_tree.pcf --algorithm kpr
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

## Citation

See [`CITATION.cff`](CITATION.cff).
