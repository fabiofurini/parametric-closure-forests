// Static-priority Peel-and-Contract (static PaC) on a directed forest.
//
// Every arc e = (u,v) receives a priority alpha_e: the threshold of its tail u
// in the forest with e deleted. The priorities do not change while the
// algorithm contracts and peels (invariance of the cut thresholds), so they
// are computed once, in three passes, and the schedule then processes the arcs
// in decreasing order of alpha, contracting an arc whenever its priority is at
// least the best sink ratio and peeling the best sinks otherwise. See
// docs/STATIC_PAC.md for the derivation and the comparison with KPR.
//
//   pass 1   zeros t_v of the upward profiles (the KPR forward pass, with
//            meldable leftist heaps);
//   pass 2   persistent sparse segment tree over the distinct zeros, holding
//            the positive parts C_v of the subtree profiles;
//   pass 3   downward profiles H_v: H_u + C_v when the arc to the parent
//            leaves v, min{H_u, C_v} otherwise, whose crossing point is alpha.
//   schedule arcs sorted by alpha, heap of sinks keyed by p/w, union-find.
//
// Engineering choices:
//   - each component is rooted at the vertex from which the fewest arcs point
//     away, since for an arc that points to the root alpha is the zero t_v of
//     pass 1 and costs nothing;
//   - downward profiles are built only where a descendant uses them;
//   - fractions are stored unreduced, with a double approximation that
//     decides clear comparisons; all other comparisons are exact in 128 bits.
//
// O(n log n) time and space, exact integer arithmetic.
#include "parametric_closure/algorithms.hpp"
#include "parametric_closure/instance.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numeric>
#include <queue>
#include <stdexcept>
#include <vector>

namespace pcf {
namespace {
using I = std::int64_t;
using W = __int128;

struct Q { I num = 0, den = 1; double d = 0; };
inline Q mkq(I num, I den) {
    if (den < 0) { num = -num; den = -den; }
    return {num, den, (double)num / (double)den};
}
inline int cmpq(const Q& a, const Q& b) {
    const W l = (W)a.num * b.den, r = (W)b.num * a.den;
    return (l > r) - (l < r);
}
// Exact comparison; the double test only short-cuts clear cases.
inline int fcmp(const Q& a, const Q& b) {
    const double x = a.d, y = b.d;
    const double m = 1e-12 * std::max(std::fabs(x), std::fabs(y)) + 1e-300;
    if (x > y + m) return 1;
    if (y > x + m) return -1;
    return cmpq(a, b);
}

struct L {
    I a = 0, b = 0;
    L operator+(L y) const { return {a + y.a, b + y.b}; }
    L operator-(L y) const { return {a - y.a, b - y.b}; }
    bool zero() const { return a == 0 && b == 0; }
    int sign(const Q& t) const {
        const W z = (W)a * t.num + (W)b * t.den;
        return (z > 0) - (z < 0);
    }
    Q root() const {
        if (a <= 0) throw std::logic_error("nonpositive slope at a required zero");
        return mkq(-b, a);
    }
};

struct Forest {
    int n = 0;
    std::vector<int> parent, eid, order, nchild;
    std::vector<char> toward;  // 1 if the arc to the parent leaves v
    explicit Forest(const Instance& g) : n(g.n), parent(g.n, -1), eid(g.n, -1), nchild(g.n, 0), toward(g.n, 0) {
        const int m = (int)g.arcs.size();
        std::vector<int> deg(n + 1, 0), nb(2 * m), ne(2 * m);
        for (const Arc& a : g.arcs) { ++deg[a.tail + 1]; ++deg[a.head + 1]; }
        std::partial_sum(deg.begin(), deg.end(), deg.begin());
        std::vector<int> fill(deg.begin(), deg.end() - 1);
        for (int i = 0; i < m; ++i) {
            const Arc& a = g.arcs[i];
            nb[fill[a.tail]] = a.head; ne[fill[a.tail]++] = i;
            nb[fill[a.head]] = a.tail; ne[fill[a.head]++] = i;
        }
        // First BFS: count, for every candidate root, the arcs directed away from it.
        std::vector<char> seen(n, 0);
        std::vector<int> tmp, cnt(n, 0), best;
        tmp.reserve(n);
        for (int r = 0; r < n; ++r) {
            if (seen[r]) continue;
            seen[r] = 1;
            const std::size_t start = tmp.size();
            tmp.push_back(r);
            int away = 0;
            std::size_t h = start;
            while (h < tmp.size()) {
                const int u = tmp[h++];
                for (int j = deg[u]; j < deg[u + 1]; ++j) {
                    const int v = nb[j];
                    if (seen[v]) continue;
                    seen[v] = 1; parent[v] = u; eid[v] = ne[j];
                    if (g.arcs[ne[j]].tail == u) ++away;
                    tmp.push_back(v);
                }
            }
            cnt[r] = away;
            int b = r;
            for (std::size_t t = start + 1; t < tmp.size(); ++t) {
                const int v = tmp[t];
                cnt[v] = cnt[parent[v]] + (g.arcs[eid[v]].tail == v ? 1 : -1);
                if (cnt[v] < cnt[b]) b = v;
            }
            best.push_back(b);
        }
        // Second BFS from the chosen roots.
        std::fill(seen.begin(), seen.end(), 0);
        std::fill(parent.begin(), parent.end(), -1);
        std::fill(eid.begin(), eid.end(), -1);
        order.reserve(n);
        for (const int r : best) {
            seen[r] = 1;
            std::size_t h = order.size();
            order.push_back(r);
            while (h < order.size()) {
                const int u = order[h++];
                for (int j = deg[u]; j < deg[u + 1]; ++j) {
                    const int v = nb[j];
                    if (seen[v]) continue;
                    seen[v] = 1; parent[v] = u; eid[v] = ne[j];
                    toward[v] = g.arcs[ne[j]].tail == v;
                    ++nchild[u];
                    order.push_back(v);
                }
            }
        }
    }
};

// Pass 1: zeros of the upward profiles (KPR forward pass, meldable heaps).
class Ends {
    std::vector<int> lf, rt, rk;
    const std::vector<Q>& key;
    bool high;
public:
    Ends(const std::vector<Q>& k, bool h) : lf(k.size(), -1), rt(k.size(), -1), rk(k.size(), 1), key(k), high(h) {}
    int meld(int x, int y) {
        if (x < 0) return y;
        if (y < 0) return x;
        const int c = fcmp(key[x], key[y]);
        if ((high ? c < 0 : c > 0) || (c == 0 && x > y)) std::swap(x, y);
        rt[x] = meld(rt[x], y);
        const int rl = lf[x] < 0 ? 0 : rk[lf[x]], rr = rt[x] < 0 ? 0 : rk[rt[x]];
        if (rl < rr) std::swap(lf[x], rt[x]);
        rk[x] = 1 + std::min(rl, rr);
        return x;
    }
    int pop(int x) { return meld(lf[x], rt[x]); }
};

std::vector<Q> upward_zeros(const Instance& g, const Forest& f) {
    const int n = f.n;
    struct Msg { L left, right; int low = -1, high = -1; };
    std::vector<Msg> msg(n);
    std::vector<L> jump(n);
    std::vector<Q> z(n);
    std::vector<char> alive(n, 0);
    Ends lo(z, false), hi(z, true);
    for (auto it = f.order.rbegin(); it != f.order.rend(); ++it) {
        const int v = *it, p = f.parent[v];
        Msg& m = msg[v];
        const L un{g.weight[v], -g.profit[v]};
        m.left = m.left + un; m.right = m.right + un;
        const bool minus = p < 0 || f.toward[v];
        Ends& queue = minus ? hi : lo;
        int& end = minus ? m.high : m.low;
        L& side = minus ? m.right : m.left;
        while (end >= 0) {
            const int k = end;
            if (alive[k]) {
                const int s = side.sign(z[k]);
                if (minus ? s <= 0 : s >= 0) break;
                side = minus ? side - jump[k] : side + jump[k];
                alive[k] = 0;
            }
            end = queue.pop(k);
        }
        z[v] = side.root();
        if (p < 0) continue;
        jump[v] = minus ? L{} - side : side;
        side = L{};
        alive[v] = 1;
        Msg& out = msg[p];
        out.left = out.left + m.left;
        out.right = out.right + m.right;
        out.low = lo.meld(out.low, lo.meld(m.low, v));
        out.high = hi.meld(out.high, hi.meld(m.high, v));
    }
    return z;
}

// Passes 2-3: sparse persistent segment tree over the distinct zeros.
class Profiles {
    struct Node { L total; int left = 0, right = 0; };
    struct Entry { Q at; L sum; };
    std::vector<Node> tr;
    std::vector<Entry> aux;
    std::vector<int> anc;
    int levels = 1;
    std::vector<Q> grid;

    int newnode(const L& t, int l, int r) {
        tr.push_back({t, l, r});
        return (int)tr.size() - 1;
    }
    int leaf(const L& value, int stack = 0) { return !stack && value.zero() ? 0 : newnode(value, stack, 0); }
    int branch(int x, int y) {
        if (!x && !y) return 0;
        return newnode(tr[x].total + tr[y].total, x, y);
    }
    int up(int k, int j) const { return anc[(std::size_t)k * levels + j]; }
    int push(int prev, const Q& z, const L& delta) {
        const int id = (int)aux.size();
        aux.push_back({z, aux[prev].sum + delta});
        anc.push_back(prev);
        for (int j = 1; j < levels; ++j) anc.push_back(up(up(id, j - 1), j - 1));
        return id;
    }
    int prefix(int k, const L& d) const {
        auto after = [&](int h) { return (d + aux[h].sum).sign(aux[h].at) > 0; };
        if (!k || !after(k)) return k;
        for (int j = levels - 1; j >= 0; --j) {
            const int a = up(k, j);
            if (a && after(a)) k = a;
        }
        return up(k, 0);
    }
    int add(int x, int y, int l, int r) {
        if (!x || !y) return x ? x : y;
        const Node a = tr[x], b = tr[y];
        if (r - l == 1) return leaf(a.total + b.total, a.left);
        const int m = l + (r - l) / 2;
        const int left = add(a.left, b.left, l, m);
        const int right = add(a.right, b.right, m, r);
        return branch(left, right);
    }
    std::pair<int, int> split(int x, int l, int r, int i, L before, bool want_neg) {
        const Node a = tr[x];
        if (r - l == 1) return {want_neg ? leaf(L{} - before) : 0, leaf(before + a.total)};
        const int m = l + (r - l) / 2;
        if (i < m) {
            auto [s, t] = split(a.left, l, m, i, before, want_neg);
            return {want_neg ? branch(s, 0) : 0, branch(t, a.right)};
        }
        auto [s, t] = split(a.right, m, r, i, before + tr[a.left].total, want_neg);
        return {want_neg ? branch(a.left, s) : 0, branch(0, t)};
    }
    int cross(int x, int y, int l, int r, L d, Q& alpha) {
        const Node a = tr[x], b = tr[y];
        if (r - l == 1) {
            const L known = a.total - aux[a.left].sum;
            d = d + known - b.total;
            const int keep = prefix(a.left, d);
            d = d + aux[keep].sum;
            alpha = d.root();
            if (cmpq(alpha, grid[l]) == 0) return leaf(known - d);
            const int top = push(keep, alpha, L{} - d);
            return leaf(known + aux[top].sum, top);
        }
        const int m = l + (r - l) / 2;
        const L at = d + tr[a.left].total - tr[b.left].total;
        if (at.sign(grid[m]) > 0) return branch(cross(a.left, b.left, l, m, d, alpha), b.right);
        return branch(a.left, cross(a.right, b.right, m, r, at, alpha));
    }
    // Same descent as cross, without building the new function.
    Q search(int x, int y, int l, int r) const {
        L d{};
        while (r - l > 1) {
            const Node& a = tr[x];
            const Node& b = tr[y];
            const int m = l + (r - l) / 2;
            const L at = d + tr[a.left].total - tr[b.left].total;
            if (at.sign(grid[m]) > 0) { x = a.left; y = b.left; r = m; }
            else { x = a.right; y = b.right; d = at; l = m; }
        }
        const Node& a = tr[x];
        const Node& b = tr[y];
        const L known = a.total - aux[a.left].sum;
        d = d + known - b.total;
        const int keep = prefix(a.left, d);
        return (d + aux[keep].sum).root();
    }

public:
    std::vector<Q> solve(const Instance& g, const Forest& f, const std::vector<Q>& z) {
        const int n = f.n;
        // needH[v]: the downward profile of v is used below v.
        std::vector<char> needH(n, 0), need2(n, 0);
        for (auto it = f.order.rbegin(); it != f.order.rend(); ++it) {
            const int v = *it, p = f.parent[v];
            if (p >= 0 && (!f.toward[v] || needH[v])) needH[p] = 1;
        }
        // need2[v]: C_v is used, or the pass-2 sums below v feed a used C_u.
        for (const int v : f.order) {
            const int p = f.parent[v];
            const bool usedC = p < 0 ? needH[v] : (!f.toward[v] || needH[v]);
            need2[v] = usedC || (p >= 0 && need2[p]);
        }
        // The grid holds the distinct zeros of the vertices whose profiles
        // enter pass 2; no other vertex is ever split at.
        std::vector<int> idx;
        for (int v = 0; v < n; ++v) if (need2[v]) idx.push_back(v);
        std::sort(idx.begin(), idx.end(), [&](int a, int b) { return fcmp(z[a], z[b]) < 0; });
        std::vector<int> rank(n, 0);
        grid.reserve(idx.size());
        for (std::size_t t = 0; t < idx.size(); ++t) {
            const int v = idx[t];
            if (grid.empty() || cmpq(grid.back(), z[v]) != 0) grid.push_back(z[v]);
            rank[v] = (int)grid.size() - 1;
        }
        const int k = (int)grid.size();
        while ((std::size_t(1) << levels) < (std::size_t)n) ++levels;
        int depth = 1;
        while ((1 << depth) < k) ++depth;
        tr.reserve(idx.size() * (3 * depth + 6) + 1);
        tr.push_back(Node{});
        aux.reserve(idx.size() + 1);
        aux.push_back(Entry{});
        anc.reserve((idx.size() + 1) * levels);
        anc.assign(levels, 0);

        std::vector<int> partial(n, 0), positive(n, 0);
        std::vector<L> left(n);
        std::vector<Q> alpha(g.arcs.size());
        for (auto it = f.order.rbegin(); it != f.order.rend(); ++it) {
            const int v = *it, p = f.parent[v];
            if (!need2[v]) continue;
            const bool neg = p >= 0 && f.toward[v];
            left[v] = left[v] + L{g.weight[v], -g.profit[v]};
            auto [minus, plus] = split(partial[v], 0, k, rank[v], left[v], neg && need2[p]);
            positive[v] = plus;
            if (p >= 0 && need2[p]) {
                if (neg) left[p] = left[p] + left[v];
                partial[p] = add(partial[p], neg ? minus : plus, 0, k);
            }
        }
        std::vector<int> full(n, 0);
        for (const int v : f.order) {
            const int p = f.parent[v];
            if (p < 0) { if (needH[v]) full[v] = positive[v]; continue; }
            if (f.toward[v]) {
                alpha[f.eid[v]] = z[v];
                if (needH[v]) full[v] = add(full[p], positive[v], 0, k);
            } else if (needH[v]) {
                full[v] = cross(full[p], positive[v], 0, k, L{}, alpha[f.eid[v]]);
            } else {
                alpha[f.eid[v]] = search(full[p], positive[v], 0, k);
            }
        }
        return alpha;
    }
};

struct Lists {
    std::vector<int> head, tail, next;
    Lists(int n, int length) : head(n, -1), tail(n, -1), next(length, -1) {}
    void append(int u, int i) {
        if (head[u] < 0) head[u] = i; else next[tail[u]] = i;
        tail[u] = i;
    }
    void join(int u, int v) {
        if (head[v] < 0) return;
        append(u, head[v]);
        tail[u] = tail[v];
        head[v] = tail[v] = -1;
    }
};

ClosureLayerSequence schedule(const Instance& g, const std::vector<Q>& alpha) {
    const int n = g.n, m = (int)g.arcs.size();
    std::vector<int> parent(n), size(n, 1), stamp(n, 0), out(n, 0), ids(m);
    std::vector<char> alive(n, 1), active(m, 1);
    std::vector<I> p = g.profit, w = g.weight;
    Lists members(n, n), inc(n, m);
    std::iota(parent.begin(), parent.end(), 0);
    std::iota(ids.begin(), ids.end(), 0);
    {
        std::vector<std::pair<double, int>> key(m);
        for (int i = 0; i < m; ++i) key[i] = {-alpha[i].d, i};
        std::sort(key.begin(), key.end());
        for (int i = 0; i < m; ++i) ids[i] = key[i].second;
        auto exact = [&](int i, int j) { const int c = cmpq(alpha[i], alpha[j]); return c > 0 || (c == 0 && i < j); };
        for (int s0 = 0; s0 < m;) {
            int s1 = s0 + 1;
            while (s1 < m) {
                const double x = key[s1 - 1].first, y = key[s1].first;
                if (y - x > 1e-12 * std::max(std::fabs(x), std::fabs(y)) + 1e-300) break;
                ++s1;
            }
            if (s1 - s0 > 1) std::sort(ids.begin() + s0, ids.begin() + s1, exact);
            s0 = s1;
        }
    }
    for (int i = 0; i < n; ++i) members.append(i, i);
    for (int i = 0; i < m; ++i) { ++out[g.arcs[i].tail]; inc.append(g.arcs[i].head, i); }
    auto find = [&](int u) {
        while (parent[u] != u) { parent[u] = parent[parent[u]]; u = parent[u]; }
        return u;
    };
    struct Sink { Q key; int id, stamp; };
    auto worse = [](const Sink& a, const Sink& b) {
        const int c = fcmp(a.key, b.key);
        return c < 0 || (c == 0 && a.id > b.id);
    };
    std::priority_queue<Sink, std::vector<Sink>, decltype(worse)> sinks(worse);
    auto offer = [&](int u) { if (out[u] == 0) sinks.push({mkq(p[u], w[u]), u, stamp[u]}); };
    auto clean = [&]() {
        while (!sinks.empty()) {
            const Sink& t = sinks.top();
            if (alive[t.id] && stamp[t.id] == t.stamp && out[t.id] == 0) break;
            sinks.pop();
        }
    };
    for (int i = 0; i < n; ++i) offer(i);
    ClosureLayerSequence result;
    int next = 0, live = n;
    std::vector<int> batch;
    while (live > 0) {
        while (next < m && !active[ids[next]]) ++next;
        clean();
        if (sinks.empty()) throw std::logic_error("a nonempty forest must have a sink");
        const Q r = sinks.top().key;
        if (next < m && fcmp(alpha[ids[next]], r) >= 0) {
            const int e = ids[next++];
            active[e] = 0;
            int a = find(g.arcs[e].tail), b = find(g.arcs[e].head);
            if (size[a] < size[b]) std::swap(a, b);
            parent[b] = a; alive[b] = 0; ++stamp[a];
            size[a] += size[b]; p[a] += p[b]; w[a] += w[b];
            out[a] += out[b] - 1;
            members.join(a, b); inc.join(a, b);
            offer(a);
            --live;
        } else {
            batch.clear();
            while (!sinks.empty() && cmpq(sinks.top().key, r) == 0) {
                batch.push_back(sinks.top().id);
                sinks.pop();
                clean();
            }
            ClosureLayer layer;
            for (const int u : batch) {
                alive[u] = 0; --live;
                layer.profit += p[u]; layer.weight += w[u];
                for (int v = members.head[u]; v >= 0; v = members.next[v]) layer.nodes.push_back(v);
                for (int e = inc.head[u]; e >= 0; e = inc.next[e]) {
                    if (!active[e]) continue;
                    active[e] = 0;
                    const int a = find(g.arcs[e].tail);
                    if (--out[a] == 0) offer(a);
                }
            }
            std::sort(layer.nodes.begin(), layer.nodes.end());
            result.layers.push_back(std::move(layer));
        }
    }
    return result;
}
}  // namespace

ClosureLayerSequence compute_static_pac(const Instance& instance, std::vector<Ratio>* priorities) {
    validate_instance(instance, true);
    const Forest forest(instance);
    const std::vector<Q> zeros = upward_zeros(instance, forest);
    Profiles profiles;
    const std::vector<Q> alpha = profiles.solve(instance, forest, zeros);
    if (priorities) {
        priorities->clear();
        priorities->reserve(alpha.size());
        for (const Q& a : alpha) priorities->push_back(Ratio(a.num, a.den));
    }
    ClosureLayerSequence sequence = schedule(instance, alpha);
    canonicalize(sequence);
    return sequence;
}

}  // namespace pcf
