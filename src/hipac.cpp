#include "parametric_closure/algorithms.hpp"

#include "internal/specialized_pac.hpp"

namespace pcf {

// HIPaC: heap-based Peel-and-Contract for in-forests (every vertex has at most
// one successor). See internal/specialized_pac.hpp for the data structures.
ClosureLayerSequence compute_hipac(const Instance& instance) {
    return internal::compute_specialized_pac<false>(instance);
}

}  // namespace pcf
