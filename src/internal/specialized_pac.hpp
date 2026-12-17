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
#include <cstdint>
#include <numeric>
#include <queue>
#include <stdexcept>
#include <string>
#include <vector>

namespace pcf::internal {

template <bool OutForest>
ClosureLayerSequence compute_specialized_pac(const Instance& instance) {
    constexpr const char* name = OutForest ? "HOPaC" : "HIPaC";
    validate_instance(instance);
    if (OutForest ? !is_out_forest(instance) : !is_in_forest(instance))
        throw std::invalid_argument(OutForest ? "HOPaC requires an out-forest" : "HIPaC requires an in-forest");

    const int n = instance.n;
    std::vector<int> neighbor(n, -1);
    for (const Arc& arc : instance.arcs) {
        if (OutForest) neighbor[arc.head] = arc.tail;
        else neighbor[arc.tail] = arc.head;
    }

    std::vector<std::int64_t> profit(instance.profit.begin(), instance.profit.end());
    std::vector<std::int64_t> weight(instance.weight.begin(), instance.weight.end());
    std::vector<int> first(n), last(n), next(n, -1), parent(n), size(n, 1), representative(n), version(n, 0);
    std::vector<char> alive(n, 1);
    std::iota(first.begin(), first.end(), 0);
    last = first;
    parent = first;
    representative = first;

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

    struct Entry { std::int64_t profit; std::int64_t weight; int node; int version; };
    // Returns true if lhs has lower priority than rhs (std::priority_queue convention).
    const auto lower_priority = [](const Entry& lhs, const Entry& rhs) {
        const __int128 left = static_cast<__int128>(lhs.profit) * rhs.weight;
        const __int128 right = static_cast<__int128>(rhs.profit) * lhs.weight;
        if (left != right) return OutForest ? left > right : left < right;
        return lhs.node > rhs.node;
    };
    std::vector<Entry> storage;
    storage.reserve(2 * static_cast<std::size_t>(n));
    std::priority_queue<Entry, std::vector<Entry>, decltype(lower_priority)> heap(lower_priority, std::move(storage));
    for (int v = 0; v < n; ++v) heap.push({profit[v], weight[v], v, 0});

    std::vector<ClosureLayer> layers;  // decreasing ratio (HIPaC) or increasing (HOPaC)
    for (int remaining = n; remaining > 0; --remaining) {
        Entry entry{};
        do {
            if (heap.empty()) throw std::runtime_error(std::string(name) + " heap became empty");
            entry = heap.top();
            heap.pop();
        } while (!alive[entry.node] || entry.version != version[entry.node]);
        const int u = entry.node;
        const int other = neighbor[u] < 0 ? -1 : representative[find(neighbor[u])];
        if (other < 0) {
            std::vector<int> nodes;
            for (int x = first[u]; x >= 0; x = next[x]) nodes.push_back(x);
            ClosureLayer layer = make_closure_layer(instance, std::move(nodes));
            const bool new_layer = layers.empty() ||
                (OutForest ? compare(layer.ratio(), layers.back().ratio()) > 0
                           : compare(layer.ratio(), layers.back().ratio()) < 0);
            if (new_layer) {
                layers.push_back(std::move(layer));
            } else {
                auto& previous = layers.back();
                previous.nodes.insert(previous.nodes.end(), layer.nodes.begin(), layer.nodes.end());
                previous.profit += layer.profit;
                previous.weight += layer.weight;
            }
            representative[find(u)] = -1;
        } else {
            if (other == u) throw std::logic_error(std::string(name) + ": neighbour lies in the same live block");
            next[last[other]] = first[u];
            last[other] = last[u];
            profit[other] += profit[u];
            weight[other] += weight[u];
            int a = find(u), b = find(other);
            if (size[a] < size[b]) std::swap(a, b);
            parent[b] = a;
            size[a] += size[b];
            representative[a] = other;
            ++version[other];
            heap.push({profit[other], weight[other], other, version[other]});
        }
        alive[u] = 0;
    }

    ClosureLayerSequence sequence;
    if (OutForest) sequence.layers.assign(layers.rbegin(), layers.rend());
    else sequence.layers = std::move(layers);
    canonicalize(sequence);
    return sequence;
}

}  // namespace pcf::internal
