#pragma once

// HIPaC / HOPaC with local selection (December 2026).
//
// Same contraction rule as HIPaC (HOPaC): a block is contracted into the block
// of its unique successor (predecessor). Only the choice of WHICH block to
// contract differs. HIPaC takes the block of globally maximum ratio; here a
// block is contracted as soon as it has the maximum ratio among the blocks of
// its own subtree and a ratio strictly larger than the block it is contracted
// into. Both rules give the same closure layers: the layers are the level sets
// of the (unique) weighted isotonic regression of the ratios on the forest,
// and both rules only merge blocks that lie in the same level set (see
// docs/HIPAC_HOPAC.md, "Local selection"). This selection order is the one of
// Thompson (1962) and Pardalos and Xue (1999) for rooted trees.
//
// Vertices are processed children before parents. Every subtree keeps its
// open blocks in a pairing heap stored in flat arrays (meld O(1), extraction
// O(log n) amortized). At vertex v, the heaps of its children are melded, and
// the best open block is contracted into the block of v while it beats it.
// Blocks never contracted are never extracted: they are sorted once at the end.
// Time O(n log n), space O(n); most heaps are small, so the work stays local.
// Ratios are compared as doubles when they differ by more than 1e-12 relative,
// otherwise exactly (128-bit cross products), as in specialized_pac.hpp.

#include "parametric_closure/algorithms.hpp"
#include "parametric_closure/instance.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

namespace pcf::internal {

template <bool OutForest>
ClosureLayerSequence compute_specialized_local(const Instance& instance) {
    validate_instance(instance);
    const int n = instance.n;
    // up[v]: the unique successor (HIPaC) or predecessor (HOPaC) of v, i.e. the
    // parent of v when each tree is rooted at its vertex without such a neighbour.
    std::vector<int> up(n, -1), pending(n, 0);
    for (const Arc& arc : instance.arcs) {
        const int from = OutForest ? arc.head : arc.tail;
        const int to = OutForest ? arc.tail : arc.head;
        if (up[from] != -1)
            throw std::invalid_argument(OutForest ? "HOPaC requires an out-forest" : "HIPaC requires an in-forest");
        up[from] = to;
        ++pending[to];
    }

    std::vector<std::int64_t> profit(instance.profit.begin(), instance.profit.end());
    std::vector<std::int64_t> weight(instance.weight.begin(), instance.weight.end());
    std::vector<double> key(n);
    for (int v = 0; v < n; ++v) key[v] = static_cast<double>(profit[v]) / static_cast<double>(weight[v]);

    // Ratio order: +1 if a comes first (larger ratio for HIPaC, smaller for
    // HOPaC), -1 if b comes first, 0 if the ratios are equal.
    const auto order = [&](int a, int b) {
        if (key[a] != key[b]) {
            const double diff = key[a] - key[b];
            const double tolerance = 1e-12 * (std::fabs(key[a]) + std::fabs(key[b]));
            if (diff > tolerance) return OutForest ? -1 : 1;
            if (-diff > tolerance) return OutForest ? 1 : -1;
        }
        const __int128 left = static_cast<__int128>(profit[a]) * weight[b];
        const __int128 right = static_cast<__int128>(profit[b]) * weight[a];
        if (left == right) return 0;
        return (left > right) != OutForest ? 1 : -1;
    };
    const auto first_wins = [&](int a, int b) {
        const int c = order(a, b);
        return c != 0 ? c > 0 : a < b;
    };

    // Pairing heaps over block representatives.
    std::vector<int> child(n, -1), sibling(n, -1), heap_of(n, -1);
    const auto meld = [&](int a, int b) {
        if (a < 0) return b;
        if (b < 0) return a;
        if (first_wins(b, a)) std::swap(a, b);
        sibling[b] = child[a];
        child[a] = b;
        return a;
    };
    std::vector<int> pairs;
    const auto pop = [&](int root) {
        pairs.clear();
        int c = child[root];
        while (c >= 0) {
            const int d = sibling[c];
            if (d < 0) {
                sibling[c] = -1;
                pairs.push_back(c);
                break;
            }
            const int next = sibling[d];
            sibling[c] = sibling[d] = -1;
            pairs.push_back(meld(c, d));
            c = next;
        }
        int merged = -1;
        for (auto it = pairs.rbegin(); it != pairs.rend(); ++it) merged = meld(merged, *it);
        child[root] = -1;
        return merged;
    };

    // absorbed_by[b] = block that absorbed block b (-1 while b is a block).
    std::vector<int> absorbed_by(n, -1), queue;
    queue.reserve(n);
    for (int v = 0; v < n; ++v) if (pending[v] == 0) queue.push_back(v);
    std::vector<int> roots;
    for (std::size_t head = 0; head < queue.size(); ++head) {
        const int v = queue[head];
        int h = heap_of[v];
        while (h >= 0 && order(h, v) > 0) {
            const int c = h;
            h = pop(c);
            profit[v] += profit[c];
            weight[v] += weight[c];
            key[v] = static_cast<double>(profit[v]) / static_cast<double>(weight[v]);
            absorbed_by[c] = v;
        }
        h = meld(h, v);
        const int u = up[v];
        if (u < 0) {
            roots.push_back(h);
        } else {
            heap_of[u] = meld(heap_of[u], h);
            if (--pending[u] == 0) queue.push_back(u);
        }
    }
    if (static_cast<int>(queue.size()) != n) throw std::logic_error("specialized local PaC: not a forest");

    std::vector<int> blocks;
    for (int v = 0; v < n; ++v) if (absorbed_by[v] < 0) blocks.push_back(v);
    // Layers in decreasing ratio: HIPaC order is "first wins", HOPaC is reversed.
    std::sort(blocks.begin(), blocks.end(), [&](int a, int b) {
        const int c = order(a, b);
        return OutForest ? c < 0 : c > 0;
    });
    std::vector<int> layer_of_block(n, -1);
    ClosureLayerSequence sequence;
    for (std::size_t i = 0; i < blocks.size(); ++i) {
        const int b = blocks[i];
        if (i == 0 || order(blocks[i - 1], b) != 0) sequence.layers.emplace_back();
        auto& layer = sequence.layers.back();
        layer.profit += profit[b];
        layer.weight += weight[b];
        layer_of_block[b] = static_cast<int>(sequence.layers.size()) - 1;
    }
    // Resolve each vertex to its block with path compression on absorbed_by.
    std::vector<int> layer_of(n), count(sequence.layers.size(), 0);
    for (int v = 0; v < n; ++v) {
        int b = v;
        while (absorbed_by[b] >= 0) b = absorbed_by[b];
        for (int x = v; absorbed_by[x] >= 0;) {
            const int next = absorbed_by[x];
            if (next != b) absorbed_by[x] = b;
            x = next;
        }
        layer_of[v] = layer_of_block[b];
        ++count[layer_of[v]];
    }
    for (std::size_t l = 0; l < sequence.layers.size(); ++l) sequence.layers[l].nodes.reserve(count[l]);
    for (int v = 0; v < n; ++v) sequence.layers[layer_of[v]].nodes.push_back(v);
    return sequence;
}

}  // namespace pcf::internal
