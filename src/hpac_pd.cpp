#include "parametric_closure/algorithms.hpp"
#include "parametric_closure/instance.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <utility>
#include <vector>

// HPaC-PD: HPaC with a primal-dual local rule (December 2026).
//
// The closure layers are the level sets of the unique weighted isotonic
// regression theta of the ratios p/w on the forest (theta_x <= theta_y for
// every arc x -> y), listed by decreasing value. Two local facts hold on any
// contracted instance (the blocks are the vertices of a forest, see
// docs/HIPAC_HOPAC.md, "HPaC-PD"):
//   primal: let m be a block of maximum ratio. If m has no successor, theta is
//     r_m on m and m is (part of) the top layer; if m has exactly one
//     successor y, then theta_m = theta_y, so m and y can be contracted;
//   dual: let m be a block of minimum ratio. If m has no predecessor, m is
//     (part of) the bottom layer; if m has exactly one predecessor x, then
//     theta_m = theta_x.
// These are the rules of HIPaC and HOPaC applied to a mixed forest. They need
// no closure sums: two indexed heaps on the blocks (maximum and minimum ratio)
// and the block degrees are enough.
// When both rules are blocked (the maximum block has two or more successors
// and the minimum block two or more predecessors), one HPaC step is taken: the
// best of the wings (P(F_u) - P(F_v)) / (W(F_u) - W(F_v)) and of the final
// blocks, exactly as in hpac_bounded.cpp. The HPaC data (closure sums, wing
// and final heaps) are only kept while they are needed: they are rebuilt from
// scratch when a blocked state is met, maintained incrementally afterwards
// (both rules then also update them), and dropped again once the incremental
// work since the rebuild exceeds a multiple of the rebuild cost and a local
// rule applies. Every rebuild is thus paid for by earlier work.
// Every step is valid on the current instance, so the layers are those of
// HPaC; on stars (where HPaC visits Theta(n^2) ancestors) the local rules are
// never blocked and the run takes O(n log n).

namespace pcf {

namespace {

struct Key {
    std::int64_t p = 0;
    std::int64_t w = 1;
    double q = 0.0;
};

inline Key make_key(std::int64_t p, std::int64_t w) {
    return {p, w, static_cast<double>(p) / static_cast<double>(w)};
}

// Exact order of p/w (w > 0): doubles when they differ by more than 1e-12
// relative (relative error below 4 * 2^-53 for |p|, w <= 2^62), otherwise the
// 128-bit cross product.
inline int compare_keys(const Key& a, const Key& b) {
    if (a.q != b.q) {
        const double diff = a.q - b.q;
        const double tolerance = 1e-12 * (std::fabs(a.q) + std::fabs(b.q));
        if (diff > tolerance) return 1;
        if (-diff > tolerance) return -1;
    }
    const __int128 left = static_cast<__int128>(a.p) * b.w;
    const __int128 right = static_cast<__int128>(b.p) * a.w;
    return (left > right) - (left < right);
}

struct Node {
    bool alive = true;
    std::int64_t p = 0;
    std::int64_t w = 0;
    int first_out = -1;
    int first_in = -1;
    int out_degree = 0;
    int in_degree = 0;
    int first_original = -1;
    int last_original = -1;
};

struct Edge {
    int from = -1;
    int to = -1;
    int next_out = -1;
    int prev_out = -1;
    int next_in = -1;
    int prev_in = -1;
    bool alive = true;
};

struct Graph {
    std::vector<Node> g;
    std::vector<Edge> edges;

    void attach_out(int node, int e) {
        edges[e].from = node;
        edges[e].prev_out = -1;
        edges[e].next_out = g[node].first_out;
        if (g[node].first_out != -1) edges[g[node].first_out].prev_out = e;
        g[node].first_out = e;
        ++g[node].out_degree;
    }
    void attach_in(int node, int e) {
        edges[e].to = node;
        edges[e].prev_in = -1;
        edges[e].next_in = g[node].first_in;
        if (g[node].first_in != -1) edges[g[node].first_in].prev_in = e;
        g[node].first_in = e;
        ++g[node].in_degree;
    }
    void detach_out(int e) {
        const int node = edges[e].from;
        const int prev = edges[e].prev_out;
        const int next = edges[e].next_out;
        if (prev != -1) edges[prev].next_out = next;
        else g[node].first_out = next;
        if (next != -1) edges[next].prev_out = prev;
        edges[e].prev_out = edges[e].next_out = -1;
        --g[node].out_degree;
    }
    void detach_in(int e) {
        const int node = edges[e].to;
        const int prev = edges[e].prev_in;
        const int next = edges[e].next_in;
        if (prev != -1) edges[prev].next_in = next;
        else g[node].first_in = next;
        if (next != -1) edges[next].prev_in = prev;
        edges[e].prev_in = edges[e].next_in = -1;
        --g[node].in_degree;
    }
};

// Indexed 4-ary heap over ids 0..size-1 (blocks or arcs) with keys in an
// external array: maximum ratio first (Max) or minimum ratio first, ties by
// the smaller id. One entry per id, keys updated in place.
template <bool Max>
struct IndexedHeap {
    struct Item {
        double q;
        int id;
    };
    const std::vector<Key>* key = nullptr;
    std::vector<Item> heap;
    std::vector<int> position;

    // The double of each key is stored in the item, so most comparisons do
    // not touch the key array; close doubles fall back to the exact keys.
    bool first(const Item& a, const Item& b) const {
        if (a.q != b.q) {
            const double diff = a.q - b.q;
            const double tolerance = 1e-12 * (std::fabs(a.q) + std::fabs(b.q));
            if (diff > tolerance) return Max;
            if (-diff > tolerance) return !Max;
        }
        const int c = compare_keys((*key)[a.id], (*key)[b.id]);
        if (c != 0) return Max ? c > 0 : c < 0;
        return a.id < b.id;
    }
    void place(int i, const Item& item) {
        heap[i] = item;
        position[item.id] = i;
    }
    void sift_up(int i) {
        const Item item = heap[i];
        while (i > 0) {
            const int up = (i - 1) >> 2;
            if (!first(item, heap[up])) break;
            place(i, heap[up]);
            i = up;
        }
        place(i, item);
    }
    void sift_down(int i) {
        const Item item = heap[i];
        const int size = static_cast<int>(heap.size());
        while (true) {
            const int child = 4 * i + 1;
            if (child >= size) break;
            int best = child;
            const int stop = std::min(child + 4, size);
            for (int c = child + 1; c < stop; ++c) if (first(heap[c], heap[best])) best = c;
            if (!first(heap[best], item)) break;
            place(i, heap[best]);
            i = best;
        }
        place(i, item);
    }
    void reset(int universe) { heap.clear(); position.assign(universe, -1); }
    // Clears the heap and builds it from ids in O(|ids|).
    void build(const std::vector<int>& ids) {
        for (const Item& item : heap) position[item.id] = -1;
        heap.resize(ids.size());
        for (int i = 0; i < static_cast<int>(ids.size()); ++i) place(i, Item{(*key)[ids[i]].q, ids[i]});
        // (size - 2) / 4 truncates to 0 when the heap is empty: skip that case.
        if (heap.size() > 1)
            for (int i = (static_cast<int>(heap.size()) - 2) / 4; i >= 0; --i) sift_down(i);
    }
    bool empty() const { return heap.empty(); }
    bool contains(int v) const { return position[v] >= 0; }
    int top() const { return heap[0].id; }
    void insert(int v) {
        heap.push_back(Item{(*key)[v].q, v});
        position[v] = static_cast<int>(heap.size()) - 1;
        sift_up(position[v]);
    }
    // Call after (*key)[v] changed.
    void update(int v) {
        const int i = position[v];
        heap[i].q = (*key)[v].q;
        sift_up(i);
        sift_down(position[v]);
    }
    void remove(int v) {
        const int i = position[v];
        const Item last = heap.back();
        heap.pop_back();
        position[v] = -1;
        if (last.id == v) return;
        place(i, last);
        sift_up(i);
        sift_down(position[last.id]);
    }
};

}  // namespace

ClosureLayerSequence compute_hpac_pd(const Instance& instance) {
    validate_instance(instance);
    const int n = instance.n;
    const int m = static_cast<int>(instance.arcs.size());
    Graph graph;
    auto& g = graph.g;
    auto& edges = graph.edges;
    g.resize(n);
    edges.resize(m);
    std::vector<int> next_original(n, -1);
    std::vector<Key> key(n);
    for (int i = 0; i < n; ++i) {
        g[i].p = instance.profit[i];
        g[i].w = instance.weight[i];
        g[i].first_original = g[i].last_original = i;
        key[i] = make_key(g[i].p, g[i].w);
    }
    for (int e = 0; e < m; ++e) {
        graph.attach_out(instance.arcs[e].tail, e);
        graph.attach_in(instance.arcs[e].head, e);
    }

    std::vector<int> active_nodes(n), active_pos(n);
    for (int i = 0; i < n; ++i) active_nodes[i] = active_pos[i] = i;

    // Local mode: max_heap / min_heap hold every live block (by ratio).
    // Wing mode: closure sums, wing_heap (every live arc, by wing ratio) and
    // final_heap (every live block without successor). Only the structures of
    // the current mode are maintained.
    IndexedHeap<true> max_heap, final_heap, wing_heap;
    IndexedHeap<false> min_heap;
    std::vector<Key> wing_key(m);
    max_heap.key = min_heap.key = final_heap.key = &key;
    wing_heap.key = &wing_key;
    max_heap.reset(n);
    min_heap.reset(n);
    final_heap.reset(n);
    wing_heap.reset(m);
    max_heap.build(active_nodes);
    min_heap.build(active_nodes);
    bool wing_mode = false;
    std::int64_t work = 0, budget = 0;
    std::vector<std::int64_t> sum_p(n), sum_w(n);

    // Layers: top (taken in decreasing ratio) and bottom (increasing ratio).
    // layer_of[v] >= 0 is a top layer, layer_of[v] = -1 - b a bottom layer b.
    std::vector<int> layer_of(n, 0);
    std::vector<std::int64_t> top_p, top_w, bottom_p, bottom_w;
    const auto record = [&](int block, int code) {
        for (int x = g[block].first_original; x != -1; x = next_original[x]) layer_of[x] = code;
    };
    const auto remove_block = [&](int u) {
        const int pos = active_pos[u];
        const int last = active_nodes.back();
        active_nodes[pos] = last;
        active_pos[last] = pos;
        active_nodes.pop_back();
        g[u].alive = false;
        if (wing_mode) {
            if (final_heap.contains(u)) final_heap.remove(u);
        } else {
            max_heap.remove(u);
            min_heap.remove(u);
        }
    };
    const auto retire = [&](int e) {
        graph.detach_out(e);
        graph.detach_in(e);
        edges[e].alive = false;
        if (wing_mode && wing_heap.contains(e)) wing_heap.remove(e);
    };
    const auto absorb_members = [&](int keep, int gone) {
        g[keep].p += g[gone].p;
        g[keep].w += g[gone].w;
        next_original[g[gone].last_original] = g[keep].first_original;
        g[keep].first_original = g[gone].first_original;
        key[keep] = make_key(g[keep].p, g[keep].w);
    };

    // ---- wing mode helpers -------------------------------------------------
    // Recompute the wing key of a live arc and reposition it if it changed.
    const auto touch_edge = [&](int e) {
        ++work;
        const int u = edges[e].from, v = edges[e].to;
        const std::int64_t kp = sum_p[u] - sum_p[v], kw = sum_w[u] - sum_w[v];
        if (wing_heap.contains(e)) {
            if (wing_key[e].p == kp && wing_key[e].w == kw) return;
            wing_key[e] = make_key(kp, kw);
            wing_heap.update(e);
        } else {
            wing_key[e] = make_key(kp, kw);
            wing_heap.insert(e);
        }
    };
    const auto touch_node_edges = [&](int u) {
        for (int e = g[u].first_out; e != -1; e = edges[e].next_out) touch_edge(e);
        for (int e = g[u].first_in; e != -1; e = edges[e].next_in) touch_edge(e);
    };
    // Keep final_heap = live blocks without successor, with current keys.
    const auto refresh_final = [&](int u) {
        const bool final = g[u].alive && g[u].first_out == -1;
        if (final_heap.contains(u)) {
            if (final) final_heap.update(u);
            else final_heap.remove(u);
        } else if (final) {
            final_heap.insert(u);
        }
    };
    std::vector<int> mark(n, 0), stack, ancestors_a, ancestors_b, affected, preds, ids;
    int stamp = 1;
    const auto collect_ancestors = [&](int start, int s, std::vector<int>& out) {
        out.clear();
        stack.clear();
        stack.push_back(start);
        mark[start] = s;
        while (!stack.empty()) {
            const int u = stack.back();
            stack.pop_back();
            out.push_back(u);
            for (int e = g[u].first_in; e != -1; e = edges[e].next_in) {
                const int x = edges[e].from;
                if (mark[x] == s) continue;
                mark[x] = s;
                stack.push_back(x);
            }
        }
        work += static_cast<std::int64_t>(out.size());
    };
    std::vector<int> indegree(n, 0), order;
    const auto enter_wing_mode = [&]() {
        order.clear();
        for (int u : active_nodes) indegree[u] = g[u].in_degree;
        for (int u : active_nodes) if (indegree[u] == 0) order.push_back(u);
        for (std::size_t h = 0; h < order.size(); ++h)
            for (int e = g[order[h]].first_out; e != -1; e = edges[e].next_out)
                if (--indegree[edges[e].to] == 0) order.push_back(edges[e].to);
        for (auto it = order.rbegin(); it != order.rend(); ++it) {
            const int u = *it;
            sum_p[u] = g[u].p;
            sum_w[u] = g[u].w;
            for (int e = g[u].first_out; e != -1; e = edges[e].next_out) {
                sum_p[u] += sum_p[edges[e].to];
                sum_w[u] += sum_w[edges[e].to];
            }
        }
        ids.clear();
        for (int u : active_nodes) if (g[u].first_out == -1) ids.push_back(u);
        final_heap.build(ids);
        ids.clear();
        for (int u : active_nodes)
            for (int e = g[u].first_out; e != -1; e = edges[e].next_out) {
                wing_key[e] = make_key(sum_p[u] - sum_p[edges[e].to], sum_w[u] - sum_w[edges[e].to]);
                ids.push_back(e);
            }
        wing_heap.build(ids);
        max_heap.build({});
        min_heap.build({});
        wing_mode = true;
        work = 0;
        const std::int64_t k = static_cast<std::int64_t>(active_nodes.size()) + static_cast<std::int64_t>(ids.size());
        budget = 4 * k + 64;
    };
    // In wing mode, after `budget` units of work: rebuild the block heaps
    // (O(k)) and go back to local mode if a local rule applies.
    const auto maybe_leave_wing_mode = [&]() {
        if (work <= budget) return;
        max_heap.build(active_nodes);
        min_heap.build(active_nodes);
        const int top = max_heap.top(), bottom = min_heap.top();
        if (g[top].out_degree <= 1 || g[bottom].in_degree <= 1) {
            final_heap.build({});
            wing_heap.build({});
            wing_mode = false;
        } else {
            max_heap.build({});
            min_heap.build({});
            work = 0;
        }
    };

    // Peel the blocks in `finals` (no successor) as one top layer.
    std::vector<int> finals;
    const auto peel_top = [&]() {
        const int layer = static_cast<int>(top_p.size());
        std::int64_t lp = 0, lw = 0;
        for (int f : finals) {
            lp += g[f].p;
            lw += g[f].w;
            record(f, layer);
        }
        top_p.push_back(lp);
        top_w.push_back(lw);
        affected.clear();
        preds.clear();
        for (int f : finals) {
            if (wing_mode) {
                collect_ancestors(f, stamp++, ancestors_a);
                for (int x : ancestors_a) {
                    if (x == f) continue;
                    sum_p[x] -= sum_p[f];
                    sum_w[x] -= sum_w[f];
                    affected.push_back(x);
                }
            }
            while (g[f].first_in != -1) {
                const int e = g[f].first_in;
                preds.push_back(edges[e].from);
                retire(e);
            }
            remove_block(f);
        }
        if (wing_mode) {
            for (int x : affected) if (g[x].alive) touch_node_edges(x);
            for (int x : preds) refresh_final(x);
        }
    };
    // Peel a block without predecessors as the next bottom layer (local mode).
    const auto peel_bottom = [&](int b) {
        bottom_p.push_back(g[b].p);
        bottom_w.push_back(g[b].w);
        record(b, -static_cast<int>(bottom_p.size()));
        while (g[b].first_out != -1) retire(g[b].first_out);
        remove_block(b);
    };
    // Contract the arc e = (u -> v).
    const auto contract = [&](int e) {
        const int u = edges[e].from, v = edges[e].to;
        if (wing_mode) {
            // As in HPaC: v absorbs u; the ancestors of v that do not reach u
            // gain the wing F_u \ F_v.
            affected.clear();
            const int stamp_v = stamp++;
            collect_ancestors(v, stamp_v, ancestors_a);
            const int stamp_u = stamp++;
            collect_ancestors(u, stamp_u, ancestors_b);
            const std::int64_t dp = sum_p[u] - sum_p[v], dw = sum_w[u] - sum_w[v];
            for (int x : ancestors_a) {
                if (mark[x] == stamp_u) continue;
                sum_p[x] += dp;
                sum_w[x] += dw;
                affected.push_back(x);
            }
            retire(e);
            while (g[u].first_in != -1) {
                const int f = g[u].first_in;
                graph.detach_in(f);
                graph.attach_in(v, f);
                touch_edge(f);
            }
            while (g[u].first_out != -1) {
                const int f = g[u].first_out;
                graph.detach_out(f);
                graph.attach_out(v, f);
                touch_edge(f);
            }
            absorb_members(v, u);
            remove_block(u);
            refresh_final(v);
            for (int x : affected) touch_node_edges(x);
            return;
        }
        // Local mode, no closure sums: the merged block keeps the id of the
        // endpoint with more arcs, so every arc is moved O(log n) times.
        retire(e);
        int keep = v, gone = u;
        if (g[u].in_degree + g[u].out_degree > g[v].in_degree + g[v].out_degree) std::swap(keep, gone);
        while (g[gone].first_in != -1) {
            const int f = g[gone].first_in;
            graph.detach_in(f);
            graph.attach_in(keep, f);
        }
        while (g[gone].first_out != -1) {
            const int f = g[gone].first_out;
            graph.detach_out(f);
            graph.attach_out(keep, f);
        }
        absorb_members(keep, gone);
        remove_block(gone);
        max_heap.update(keep);
        min_heap.update(keep);
    };

    while (!active_nodes.empty()) {
        if (wing_mode) maybe_leave_wing_mode();
        if (!wing_mode) {
            const int top = max_heap.top();
            if (g[top].out_degree == 0) {
                finals.assign(1, top);
                peel_top();
                continue;
            }
            if (g[top].out_degree == 1) {
                contract(g[top].first_out);
                continue;
            }
            const int bottom = min_heap.top();
            if (g[bottom].in_degree == 0) {
                peel_bottom(bottom);
                continue;
            }
            if (g[bottom].in_degree == 1) {
                contract(g[bottom].first_in);
                continue;
            }
            enter_wing_mode();
        }
        // One HPaC step: the best final block against the best wing.
        if (final_heap.empty()) throw std::logic_error("HPaC-PD: no final block");
        const Key best_final = key[final_heap.top()];
        if (wing_heap.empty() || compare_keys(best_final, wing_key[wing_heap.top()]) > 0) {
            finals.clear();
            while (!final_heap.empty() && compare_keys(key[final_heap.top()], best_final) == 0) {
                const int f = final_heap.top();
                final_heap.remove(f);
                finals.push_back(f);
            }
            peel_top();
        } else {
            contract(wing_heap.top());
        }
    }

    // Final order: top layers, then bottom layers reversed; consecutive layers
    // with equal ratio are merged (canonical form).
    const int top_count = static_cast<int>(top_p.size());
    const int bottom_count = static_cast<int>(bottom_p.size());
    std::vector<int> target(top_count + bottom_count);
    ClosureLayerSequence sequence;
    auto append = [&](std::int64_t p, std::int64_t w) {
        if (!sequence.layers.empty()) {
            auto& last = sequence.layers.back();
            if (static_cast<__int128>(last.profit) * w == static_cast<__int128>(p) * last.weight) {
                last.profit += p;
                last.weight += w;
                return static_cast<int>(sequence.layers.size()) - 1;
            }
        }
        sequence.layers.emplace_back();
        sequence.layers.back().profit = p;
        sequence.layers.back().weight = w;
        return static_cast<int>(sequence.layers.size()) - 1;
    };
    for (int t = 0; t < top_count; ++t) target[t] = append(top_p[t], top_w[t]);
    for (int b = bottom_count - 1; b >= 0; --b) target[top_count + b] = append(bottom_p[b], bottom_w[b]);
    std::vector<int> count(sequence.layers.size(), 0);
    for (int v = 0; v < n; ++v) {
        const int code = layer_of[v];
        layer_of[v] = code >= 0 ? target[code] : target[top_count + (-code - 1)];
        ++count[layer_of[v]];
    }
    for (std::size_t l = 0; l < sequence.layers.size(); ++l) sequence.layers[l].nodes.reserve(count[l]);
    for (int v = 0; v < n; ++v) sequence.layers[layer_of[v]].nodes.push_back(v);
    return sequence;
}

}  // namespace pcf
