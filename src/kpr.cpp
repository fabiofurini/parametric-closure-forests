// KPR: the O(n log n) tree dynamic program of Kolmogorov, Pock and Rolinek,
// specialized to parametric maximum closure on a directed forest.
//
// References
//   [KPR16] V. Kolmogorov, T. Pock, M. Rolinek. Total variation on a tree.
//           SIAM J. Imaging Sci. 9(2):605-636, 2016. doi:10.1137/15M1010257,
//           arXiv:1502.07770. Algorithm 2; data structure of Sec. 4.2.
//   [H01]   D. S. Hochbaum. An efficient algorithm for image segmentation,
//           Markov random fields and related problems. J. ACM 48(4):686-701,
//           2001. doi:10.1145/502090.502093. (Threshold theorem = KPR16 Thm 1.)
//   [DFL26] V. Dose, F. Furini, M. Locatelli. Parametric maximum closure on
//           precedence forests. arXiv:2606.22018, 2026. (Problem, notation and
//           closure layers as used throughout this repository.)
//
// Reduction (KPR Theorem 1, due to Hochbaum). With strictly positive weights
// the vertex thresholds theta_v -- the largest lambda at which v belongs to
// the minimal optimal closure -- are the unique solution of the weighted L2
// isotonic regression
//
//     min  sum_v (w_v x_v^2 / 2 - p_v x_v)   s.t.  x_u <= x_v  for every arc (u,v),
//
// and the closure layers are its level sets. KPR solve this convex problem on
// a tree (edge terms with asymmetric weights; a precedence arc is the limit
// case with one infinite side) by message passing on derivatives:
//
//   forward (leaves -> root):
//     mhat_k(z) = (w_k z - p_k) + sum over children c of m_c(z)
//     l_k       = the unique zero of mhat_k (strictly increasing)
//     m_k(z)    = min(mhat_k(z), 0)  if the arc is (k, parent)   [x_k <= x_parent]
//                 max(mhat_k(z), 0)  if the arc is (parent, k)   [x_parent <= x_k]
//   backward (root -> leaves):
//     theta_root = l_root
//     theta_k    = min(l_k, theta_parent)  for arc (k, parent)
//                  max(l_k, theta_parent)  for arc (parent, k)
//
// Representation. Every message is a continuous non-decreasing piecewise
// linear function. On each piece it equals W(F) z - P(F) for the set F of
// subtree vertices tied to the subtree root there, so every slope and
// intercept is an integer: a message is stored as its left asymptote
// (a_lo, b_lo), its right asymptote (a_hi, b_hi), and a multiset of
// breakpoints (lambda, da, db), the integer jumps of slope and intercept at a
// rational lambda. Arithmetic is exact (64-bit data, 128-bit comparisons).
//
// Data structure (KPR Sec. 4.2). The breakpoint multiset is a double-ended
// priority queue that supports melding: here a pair of leftist heaps (one
// ordered by min lambda, one by max lambda) over the same breakpoints, with
// lazy deletion. Each non-root vertex inserts exactly one breakpoint and each
// breakpoint is removed at most once from each heap, so the forward pass costs
// O(n log n); the backward pass is O(n) and the final sort of the thresholds
// O(n log n). Memory is O(n): two heap nodes per breakpoint plus O(1) words
// per vertex.

#include "parametric_closure/algorithms.hpp"
#include "parametric_closure/instance.hpp"

#include <algorithm>
#include <cstdint>
#include <numeric>
#include <stdexcept>
#include <utility>
#include <vector>

namespace pcf {
namespace {

struct Breakpoint {
    Ratio lambda;
    std::int64_t da = 0;  // jump of the slope when crossing lambda from left to right
    std::int64_t db = 0;  // jump of the intercept (continuity: da * lambda + db == 0)
};

// Leftist heap over breakpoint ids, one node per (heap, breakpoint).
// `less(a, b)` is true when a must come out before b.
template <class Less>
class LeftistPool {
public:
    LeftistPool(std::size_t capacity, Less less) : less_(less) {
        left_.reserve(capacity);
        right_.reserve(capacity);
        rank_.reserve(capacity);
    }

    // Creates a singleton heap for breakpoint `id` (ids are assigned densely).
    int make(int id) {
        if (static_cast<std::size_t>(id) != left_.size()) throw std::logic_error("KPR: non-dense breakpoint id");
        left_.push_back(-1);
        right_.push_back(-1);
        rank_.push_back(1);
        return id;
    }

    int meld(int a, int b) {
        if (a < 0) return b;
        if (b < 0) return a;
        // Iterative meld along the right spines (depth O(log n)).
        spine_.clear();
        int root = -1;
        int* attach = &root;
        while (a >= 0 && b >= 0) {
            if (less_(b, a)) std::swap(a, b);
            *attach = a;
            spine_.push_back(a);
            attach = &right_[a];
            a = right_[a];
        }
        *attach = (a >= 0) ? a : b;
        for (auto it = spine_.rbegin(); it != spine_.rend(); ++it) {
            const int v = *it;
            const int l = left_[v];
            const int r = right_[v];
            const int rank_l = l >= 0 ? rank_[l] : 0;
            const int rank_r = r >= 0 ? rank_[r] : 0;
            if (rank_l < rank_r) std::swap(left_[v], right_[v]);
            rank_[v] = 1 + std::min(rank_l, rank_r);
        }
        return root;
    }

    int pop(int root) { return meld(left_[root], right_[root]); }

private:
    Less less_;
    std::vector<int> left_;
    std::vector<int> right_;
    std::vector<int> rank_;
    std::vector<int> spine_;
};

// sign(a * lambda + b) for lambda = num/den, den > 0.
int sign_at(std::int64_t a, std::int64_t b, const Ratio& lambda) {
    const __int128 value = static_cast<__int128>(a) * lambda.num + static_cast<__int128>(b) * lambda.den;
    return (value > 0) - (value < 0);
}

struct Message {
    std::int64_t a_lo = 0, b_lo = 0;  // h(z) = a_lo z + b_lo for z -> -infinity
    std::int64_t a_hi = 0, b_hi = 0;  // h(z) = a_hi z + b_hi for z -> +infinity
    int min_root = -1;                // heap of breakpoints by increasing lambda
    int max_root = -1;                // heap of breakpoints by decreasing lambda
};

}  // namespace

ClosureLayerSequence compute_kpr(const Instance& instance) {
    validate_instance(instance);
    const int n = instance.n;
    ClosureLayerSequence sequence;
    if (n == 0) return sequence;

    // Undirected adjacency in CSR form; `toward` records the arc direction.
    std::vector<int> degree(n + 1, 0);
    for (const Arc& arc : instance.arcs) { ++degree[arc.tail + 1]; ++degree[arc.head + 1]; }
    std::partial_sum(degree.begin(), degree.end(), degree.begin());
    std::vector<int> neighbor(2 * instance.arcs.size());
    std::vector<char> is_tail(2 * instance.arcs.size());  // true if this vertex is the arc's tail
    {
        std::vector<int> fill(degree.begin(), degree.end() - 1);
        for (const Arc& arc : instance.arcs) {
            neighbor[fill[arc.tail]] = arc.head; is_tail[fill[arc.tail]++] = 1;
            neighbor[fill[arc.head]] = arc.tail; is_tail[fill[arc.head]++] = 0;
        }
    }

    // BFS order of every component; parent and orientation of the parent edge.
    std::vector<int> order;
    order.reserve(n);
    std::vector<int> parent(n, -1);
    std::vector<char> below_parent(n, 0);  // 1: arc (k, parent), i.e. x_k <= x_parent
    std::vector<char> seen(n, 0);
    for (int root = 0; root < n; ++root) {
        if (seen[root]) continue;
        seen[root] = 1;
        std::size_t head = order.size();
        order.push_back(root);
        while (head < order.size()) {
            const int v = order[head++];
            for (int e = degree[v]; e < degree[v + 1]; ++e) {
                const int u = neighbor[e];
                if (seen[u]) continue;
                seen[u] = 1;
                parent[u] = v;
                below_parent[u] = is_tail[e] ? 0 : 1;  // v is tail => arc (v,u) => x_v <= x_u
                order.push_back(u);
            }
        }
    }

    std::vector<Breakpoint> points;
    points.reserve(n);
    const auto by_min = [&points](int a, int b) {
        const int c = compare(points[a].lambda, points[b].lambda);
        return c != 0 ? c < 0 : a < b;
    };
    const auto by_max = [&points](int a, int b) {
        const int c = compare(points[a].lambda, points[b].lambda);
        return c != 0 ? c > 0 : a < b;
    };
    LeftistPool<decltype(by_min)> min_heap(n, by_min);
    LeftistPool<decltype(by_max)> max_heap(n, by_max);
    std::vector<char> alive;
    alive.reserve(n);

    std::vector<Message> message(n);
    std::vector<Ratio> zero(n);  // l_k

    const auto clean_min = [&](Message& m) {
        while (m.min_root >= 0 && !alive[m.min_root]) m.min_root = min_heap.pop(m.min_root);
    };
    const auto clean_max = [&](Message& m) {
        while (m.max_root >= 0 && !alive[m.max_root]) m.max_root = max_heap.pop(m.max_root);
    };

    // Forward pass, leaves to root.
    for (auto it = order.rbegin(); it != order.rend(); ++it) {
        const int k = *it;
        Message& m = message[k];  // children have already been summed into m
        m.a_lo += instance.weight[k]; m.b_lo -= instance.profit[k];
        m.a_hi += instance.weight[k]; m.b_hi -= instance.profit[k];

        const bool clip_above = parent[k] >= 0 && below_parent[k];  // m_k = min(mhat_k, 0)
        if (parent[k] < 0 || clip_above) {
            // Peel breakpoints from the right while mhat_k > 0 at them: the zero
            // lies on the rightmost remaining piece (a_hi, b_hi).
            for (;;) {
                clean_max(m);
                if (m.max_root < 0) break;
                const Breakpoint& top = points[m.max_root];
                if (sign_at(m.a_hi, m.b_hi, top.lambda) <= 0) break;
                alive[m.max_root] = 0;
                m.a_hi -= top.da; m.b_hi -= top.db;
                m.max_root = max_heap.pop(m.max_root);
            }
            if (m.a_hi <= 0) throw std::logic_error("KPR: non-increasing message");
            zero[k] = Ratio(-m.b_hi, m.a_hi);
            if (clip_above) {
                // New breakpoint at the zero; to its right the message is 0.
                const int id = static_cast<int>(points.size());
                points.push_back({zero[k], -m.a_hi, -m.b_hi});
                alive.push_back(1);
                m.min_root = min_heap.meld(m.min_root, min_heap.make(id));
                m.max_root = max_heap.meld(m.max_root, max_heap.make(id));
                m.a_hi = 0; m.b_hi = 0;
            }
        } else {
            // m_k = max(mhat_k, 0): peel from the left while mhat_k < 0 there.
            for (;;) {
                clean_min(m);
                if (m.min_root < 0) break;
                const Breakpoint& top = points[m.min_root];
                if (sign_at(m.a_lo, m.b_lo, top.lambda) >= 0) break;
                alive[m.min_root] = 0;
                m.a_lo += top.da; m.b_lo += top.db;
                m.min_root = min_heap.pop(m.min_root);
            }
            if (m.a_lo <= 0) throw std::logic_error("KPR: non-increasing message");
            zero[k] = Ratio(-m.b_lo, m.a_lo);
            const int id = static_cast<int>(points.size());
            points.push_back({zero[k], m.a_lo, m.b_lo});
            alive.push_back(1);
            m.min_root = min_heap.meld(m.min_root, min_heap.make(id));
            m.max_root = max_heap.meld(m.max_root, max_heap.make(id));
            m.a_lo = 0; m.b_lo = 0;
        }

        if (parent[k] >= 0) {
            Message& up = message[parent[k]];
            up.a_lo += m.a_lo; up.b_lo += m.b_lo;
            up.a_hi += m.a_hi; up.b_hi += m.b_hi;
            up.min_root = min_heap.meld(up.min_root, m.min_root);
            up.max_root = max_heap.meld(up.max_root, m.max_root);
            m = Message{};
        }
    }

    // Backward pass, root to leaves.
    std::vector<Ratio> theta(n);
    for (const int k : order) {
        if (parent[k] < 0) { theta[k] = zero[k]; continue; }
        const Ratio& up = theta[parent[k]];
        const int c = compare(zero[k], up);
        if (below_parent[k]) theta[k] = c <= 0 ? zero[k] : up;  // min
        else theta[k] = c >= 0 ? zero[k] : up;                  // max
    }

    // Closure layers: level sets of theta in decreasing order.
    std::vector<int> by_theta(n);
    std::iota(by_theta.begin(), by_theta.end(), 0);
    std::sort(by_theta.begin(), by_theta.end(), [&theta](int a, int b) {
        const int c = compare(theta[a], theta[b]);
        return c != 0 ? c > 0 : a < b;
    });
    for (std::size_t begin = 0; begin < by_theta.size();) {
        std::size_t end = begin + 1;
        while (end < by_theta.size() && compare(theta[by_theta[end]], theta[by_theta[begin]]) == 0) ++end;
        std::vector<int> nodes(by_theta.begin() + static_cast<std::ptrdiff_t>(begin),
                               by_theta.begin() + static_cast<std::ptrdiff_t>(end));
        ClosureLayer layer = make_closure_layer(instance, std::move(nodes));
        if (compare(layer.ratio(), theta[by_theta[begin]]) != 0)
            throw std::logic_error("KPR: level-set ratio differs from its threshold");
        sequence.layers.push_back(std::move(layer));
        begin = end;
    }
    canonicalize(sequence);
    return sequence;
}

}  // namespace pcf
