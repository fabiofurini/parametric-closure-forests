#include "parametric_closure/algorithms.hpp"

#include "internal/specialized_pac.hpp"

namespace pcf {

// HOPaC: heap-based Peel-and-Contract for out-forests (every vertex has at most
// one predecessor), the dual of HIPaC. See internal/specialized_pac.hpp.
ClosureLayerSequence compute_hopac(const Instance& instance) {
    return internal::compute_specialized_pac<true>(instance);
}

}  // namespace pcf
