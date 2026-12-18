#pragma once

#include "parametric_closure/model.hpp"

#include <cstdint>

namespace pcf {

struct RaCStats {
    std::uint64_t clusters = 0;
    std::uint64_t joins = 0;
    std::uint64_t internalizations = 0;
    std::uint64_t envelope_sum_calls = 0;
    std::uint64_t envelope_max_calls = 0;
    std::uint64_t hull_calls = 0;
    std::uint64_t lines_scanned = 0;
    std::uint64_t line_comparisons = 0;
    std::uint64_t rational_comparisons = 0;
    std::uint64_t pieces_stored = 0;
    std::uint64_t topdown_events = 0;
    std::uint64_t topdown_scans = 0;
    std::uint64_t expanded_vertices = 0;
    std::uint64_t expanded_edges = 0;
    std::uint64_t rounds = 0;
    std::uint64_t max_cluster_depth = 0;
    std::uint64_t estimated_bytes = 0;
};

ClosureLayerSequence compute_pac(const Instance& instance);
ClosureLayerSequence compute_dpac(const Instance& instance);
// Official HPaC (since 2026-08-31, plan V3 decision #4): heap-based PaC
// whose lazy-deletion heaps are periodically rebuilt once they grow past a
// constant factor of the live candidate count, so memory stays O(n).
// Implemented in src/hpac_bounded.cpp.
ClosureLayerSequence compute_hpac(const Instance& instance);
// Internal reference: the original push-only lazy-deletion implementation.
// Heap size is bounded only by the number of touch operations — Θ(n²)
// entries on high-degree hubs (stars). See src/hpac.cpp.
ClosureLayerSequence compute_hpac_lazy(const Instance& instance);
// HPaC variant with an eager (erase-then-insert) update-in-place priority
// structure instead of a lazy-deletion heap: memory is always O(n), never
// O(number of touch operations). See src/hpac_eager.cpp.
ClosureLayerSequence compute_hpac_eager(const Instance& instance);
// Alias of compute_hpac, kept so existing callers and scripts keep working.
ClosureLayerSequence compute_hpac_bounded(const Instance& instance);
ClosureLayerSequence compute_hipac(const Instance& instance);
// HPaC with the primal-dual local rule: HIPaC/HOPaC steps on the global
// maximum/minimum block when they apply, one HPaC step otherwise, closure
// sums kept only while needed. Same layers as HPaC. See src/hpac_pd.cpp.
ClosureLayerSequence compute_hpac_pd(const Instance& instance);
// Dual heap-based PaC for a general directed forest; same bounded-rebuild
// heap policy as the official HPaC.
ClosureLayerSequence compute_dhpac(const Instance& instance);
// Specialized dual heap algorithm for out-forests, called HOPaC in the manuscript.
ClosureLayerSequence compute_hopac(const Instance& instance);
// HIPaC / HOPaC with local (bottom-up, per-subtree heap) selection of the
// same contractions. See src/internal/specialized_local.hpp.
ClosureLayerSequence compute_hipac_local(const Instance& instance);
ClosureLayerSequence compute_hopac_local(const Instance& instance);
ClosureLayerSequence compute_rac(const Instance& instance, RaCStats* stats = nullptr);
// Kolmogorov-Pock-Rolinek (2016) tree dynamic program for weighted L2
// isotonic regression, specialized to parametric closure: any forest,
// O(n log n) time, O(n) space, exact integer arithmetic. See src/kpr.cpp.
ClosureLayerSequence compute_kpr(const Instance& instance);
// Static-priority Peel-and-Contract: every arc gets, once, the threshold of
// its tail in the forest without that arc, and the schedule contracts and
// peels in that order. Any forest, O(n log n) time and space, exact integer
// arithmetic. If priorities is not null it receives alpha_e for every arc, in
// the order of instance.arcs. See src/static_pac.cpp and docs/STATIC_PAC.md.
ClosureLayerSequence compute_static_pac(const Instance& instance, std::vector<Ratio>* priorities = nullptr);

}  // namespace pcf
