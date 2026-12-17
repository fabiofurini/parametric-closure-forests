#pragma once

// Shared implementation of HIPaC (in-forests) and HOPaC (out-forests).
//
// Greedy rule (unchanged since v0.4.0). HIPaC repeatedly takes the block of
// maximum ratio P/W, ties broken by the smallest representative. If the block
// has no live successor it is peeled as a closure layer; otherwise it is
// contracted into the block of its unique successor. HOPaC is the dual: it
// takes the block of minimum ratio and contracts it into the block of its
// unique predecessor; its layers come out in increasing order.
//
// Data structures (December 2026). The v0.4.0 code copied the member vector of
// the absorbed block and rewrote the adjacency sets of all its neighbours at
// every contraction. Both can cost Theta(n^2) (a path contracted from one end;
// many leaves hanging from a path). Here:
//   - block members are linked lists, concatenated in O(1);
//   - blocks are a union-find structure (union by size, path compression); the
//     root stores the live representative of the block, or -1 once peeled;
//   - every vertex keeps only its original unique neighbour (successor for
//     HIPaC, predecessor for HOPaC). A block's neighbour block is resolved with
//     find() when the block is taken from the heap; no arc is ever rewritten.
// A block with representative r is the subtree hanging from r, so its unique
// outgoing (HIPaC) or incoming (HOPaC) arc is the original arc of r.
// Cost: n extractions, at most n - 1 contractions, at most 2n - 1 heap entries,
// O(n alpha(n)) for union-find: O(n log n) time and O(n) space.
// Ratios are compared exactly as 128-bit cross products (weights are > 0).

#include "parametric_closure/algorithms.hpp"
#include "parametric_closure/instance.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numeric>
#include <stdexcept>
#include <string>
#include <vector>

namespace pcf::internal {

template <bool OutForest>
ClosureLayerSequence compute_specialized_pac(const Instance& instance) {
    constexpr const char* name = OutForest ? "HOPaC" : "HIPaC";
    // validate_instance already checks that the graph is acyclic and that its
    // underlying graph is a forest; an in-forest (out-forest) is such a graph
    // in which every vertex has at most one successor (predecessor), checked
    // while reading the arcs. This is the same test as is_in_forest /
    // is_out_forest without repeating the DAG and forest checks.
    validate_instance(instance);
    const int n = instance.n;
    std::vector<int> neighbor(n, -1);
    for (const Arc& arc : instance.arcs) {
        const int from = OutForest ? arc.head : arc.tail;
        const int to = OutForest ? arc.tail : arc.head;
        if (neighbor[from] != -1)
            throw std::invalid_argument(OutForest ? "HOPaC requires an out-forest" : "HIPaC requires an in-forest");
        neighbor[from] = to;
    }

    std::vector<std::int64_t> profit(instance.profit.begin(), instance.profit.end());
    std::vector<std::int64_t> weight(instance.weight.begin(), instance.weight.end());
    std::vector<int> parent(n), size(n, 1), representative(n), layer_of_root(n, -1);
    std::iota(parent.begin(), parent.end(), 0);
    representative = parent;

    const auto find = [&](int x) {
        int root = x;
        while (parent[root] != root) root = parent[root];
        while (parent[x] != root) {
            const int up = parent[x];
            parent[x] = root;
            x = up;
        }
        return root;
    };

    // Indexed 4-ary heap with one item per live block (no stale entries). The
    // item stores the ratio as a double; two items whose doubles differ by
    // more than 1e-12 relative are ordered by the doubles, otherwise by the
    // exact 128-bit cross product and then by the block representative. With
    // |P|, W <= 2^62 the double of P/W has relative error below 4 * 2^-53, so
    // the order is exactly the order of the rational ratios (see
    // docs/HIPAC_HOPAC.md): the greedy choices are those of the exact rule.
    struct Item { double key; int node; };
    const auto key_of = [&](int v) { return static_cast<double>(profit[v]) / static_cast<double>(weight[v]); };
    const auto first_wins = [&](const Item& a, const Item& b) {
        if (a.key != b.key) {
            const double diff = a.key - b.key;
            const double tolerance = 1e-12 * (std::fabs(a.key) + std::fabs(b.key));
            if (diff > tolerance) return !OutForest;
            if (-diff > tolerance) return OutForest;
        }
        const __int128 left = static_cast<__int128>(profit[a.node]) * weight[b.node];
        const __int128 right = static_cast<__int128>(profit[b.node]) * weight[a.node];
        if (left != right) return OutForest ? left < right : left > right;
        return a.node < b.node;
    };
    std::vector<Item> heap(n);
    std::vector<int> position(n);
    int heap_size = n;
    const auto place = [&](int i, const Item& item) { heap[i] = item; position[item.node] = i; };
    const auto sift_up = [&](int i) {
        const Item item = heap[i];
        while (i > 0) {
            const int up = (i - 1) >> 2;
            if (!first_wins(item, heap[up])) break;
            place(i, heap[up]);
            i = up;
        }
        place(i, item);
    };
    const auto sift_down = [&](int i) {
        const Item item = heap[i];
        while (true) {
            const int child = 4 * i + 1;
            if (child >= heap_size) break;
            int best = child;
            const int stop = std::min(child + 4, heap_size);
            for (int c = child + 1; c < stop; ++c) if (first_wins(heap[c], heap[best])) best = c;
            if (!first_wins(heap[best], item)) break;
            place(i, heap[best]);
            i = best;
        }
        place(i, item);
    };
    for (int v = 0; v < n; ++v) place(v, Item{key_of(v), v});
    for (int i = (n - 2) / 4; i >= 0; --i) sift_down(i);

    // Layers in extraction order: decreasing ratio (HIPaC), increasing (HOPaC).
    // A peeled block records its layer at its union-find root; vertices are
    // assigned to layers at the end, in increasing order, so every layer comes
    // out sorted and the sequence is canonical without a further pass.
    std::vector<std::int64_t> layer_profit, layer_weight;
    while (heap_size > 0) {
        const int u = heap[0].node;
        --heap_size;
        if (heap_size > 0) {
            place(0, heap[heap_size]);
            sift_down(0);
        }
        const int other = neighbor[u] < 0 ? -1 : representative[find(neighbor[u])];
        if (other < 0) {
            const Ratio ratio{profit[u], weight[u]};
            const bool new_layer = layer_profit.empty() ||
                (OutForest ? compare(ratio, Ratio{layer_profit.back(), layer_weight.back()}) > 0
                           : compare(ratio, Ratio{layer_profit.back(), layer_weight.back()}) < 0);
            if (new_layer) {
                layer_profit.push_back(profit[u]);
                layer_weight.push_back(weight[u]);
            } else {
                layer_profit.back() += profit[u];
                layer_weight.back() += weight[u];
            }
            const int root = find(u);
            layer_of_root[root] = static_cast<int>(layer_profit.size()) - 1;
            representative[root] = -1;
        } else {
            if (other == u) throw std::logic_error(std::string(name) + ": neighbour lies in the same live block");
            profit[other] += profit[u];
            weight[other] += weight[u];
            int a = find(u), b = find(other);
            if (size[a] < size[b]) std::swap(a, b);
            parent[b] = a;
            size[a] += size[b];
            representative[a] = other;
            const int i = position[other];
            heap[i].key = key_of(other);
            sift_up(i);
            sift_down(position[other]);
        }
    }

    const int layer_count = static_cast<int>(layer_profit.size());
    std::vector<int> layer_of(n), count(layer_count, 0);
    for (int v = 0; v < n; ++v) {
        const int layer = layer_of_root[find(v)];
        layer_of[v] = OutForest ? layer_count - 1 - layer : layer;
        ++count[layer_of[v]];
    }
    ClosureLayerSequence sequence;
    sequence.layers.resize(layer_count);
    for (int l = 0; l < layer_count; ++l) {
        const int source = OutForest ? layer_count - 1 - l : l;
        auto& layer = sequence.layers[l];
        layer.profit = layer_profit[source];
        layer.weight = layer_weight[source];
        layer.nodes.reserve(count[l]);
    }
    for (int v = 0; v < n; ++v) sequence.layers[layer_of[v]].nodes.push_back(v);
    return sequence;
}

}  // namespace pcf::internal
