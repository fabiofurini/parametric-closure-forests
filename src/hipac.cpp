#include "parametric_closure/algorithms.hpp"

#include "internal/specialized_local.hpp"
#include "internal/specialized_pac.hpp"

namespace pcf {

// HIPaC: heap-based Peel-and-Contract for in-forests (every vertex has at most
// one successor). See internal/specialized_pac.hpp for the data structures.
ClosureLayerSequence compute_hipac(const Instance& instance) {
    return internal::compute_specialized_pac<false>(instance);
}

// HIPaC with local selection: same contractions, chosen bottom-up with
// per-subtree heaps. See internal/specialized_local.hpp.
ClosureLayerSequence compute_hipac_local(const Instance& instance) {
    return internal::compute_specialized_local<false>(instance);
}

}  // namespace pcf
