#include "parametric_closure/algorithms.hpp"

#include "internal/specialized_local.hpp"
#include "internal/specialized_pac.hpp"

namespace pcf {

// HOPaC: heap-based Peel-and-Contract for out-forests (every vertex has at most
// one predecessor), the dual of HIPaC. See internal/specialized_pac.hpp.
ClosureLayerSequence compute_hopac(const Instance& instance) {
    return internal::compute_specialized_pac<true>(instance);
}

// HOPaC with local selection: same contractions, chosen bottom-up with
// per-subtree heaps. See internal/specialized_local.hpp.
ClosureLayerSequence compute_hopac_local(const Instance& instance) {
    return internal::compute_specialized_local<true>(instance);
}

}  // namespace pcf
