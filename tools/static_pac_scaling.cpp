// Scaling comparison of static PaC and KPR on seven synthetic families of
// trees, up to millions of vertices (docs/STATIC_PAC.md, Part 3).
//
// Usage: pcf_static_scaling [repetitions] [sizes...]
//   defaults: 5 repetitions, sizes 10000 100000 1000000.
// For every family and size the two algorithms run alternately, the layer
// sequences are checked to coincide, and the minimum and median wall-clock
// times are printed as CSV (milliseconds, validation included in both).
#include "parametric_closure/pcf.hpp"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>
#include <vector>

namespace {
using I = std::int64_t;

// mixed   random recursive tree, each arc oriented at random, random p and w;
// star    star, each arc oriented at random;
// comb    path on n/2 vertices with a tooth at each, arcs oriented at random;
// reverse path, every arc (v, v-1), decreasing profits, unit weights;
// deep    path, every arc (v-1, v), increasing profits, a very negative last vertex;
// pop     as deep, with a second very negative vertex just before the last one;
// ties    complete binary tree, every arc away from the root, all ratios equal to 2.
pcf::Instance family(const std::string& kind, int n) {
    std::mt19937_64 rng(20261217 + n);
    pcf::Instance g;
    g.n = n;
    for (int v = 0; v < n; ++v) {
        I p = static_cast<I>(rng() % 2000001) - 1000000, w = 1 + static_cast<I>(rng() % 127);
        int a = 0;
        bool flip = static_cast<bool>(rng() % 2);
        if (kind == "mixed") a = v ? static_cast<int>(rng() % v) : 0;
        if (kind == "comb") a = v < n / 2 ? v - 1 : v - n / 2;
        if (kind == "star") a = 0;
        if (kind == "deep" || kind == "pop") {
            a = v - 1; flip = false; w = 1; p = v + 1;
            if (kind == "pop" && v == n - 2) p = -static_cast<I>(n) * n;
            if (v == n - 1) p = -4 * static_cast<I>(n) * n;
        }
        if (kind == "reverse") { a = v - 1; flip = true; w = 1; p = n - v; }
        if (kind == "ties") { a = (v - 1) / 2; w = (v % 3) + 1; p = 2 * w; }
        g.profit.push_back(p);
        g.weight.push_back(w);
        if (v > 0) g.arcs.push_back(flip ? pcf::Arc{v, a} : pcf::Arc{a, v});
    }
    return g;
}

bool same(const pcf::ClosureLayerSequence& x, const pcf::ClosureLayerSequence& y) {
    if (x.layers.size() != y.layers.size()) return false;
    for (std::size_t i = 0; i < x.layers.size(); ++i) {
        if (x.layers[i].nodes != y.layers[i].nodes) return false;
        if (pcf::compare(x.layers[i].ratio(), y.layers[i].ratio()) != 0) return false;
    }
    return true;
}

double median(std::vector<double> v) {
    std::sort(v.begin(), v.end());
    const std::size_t h = v.size() / 2;
    return v.size() % 2 ? v[h] : 0.5 * (v[h - 1] + v[h]);
}
}  // namespace

int main(int argc, char** argv) {
    const int reps = argc > 1 ? std::atoi(argv[1]) : 5;
    std::vector<int> sizes;
    for (int i = 2; i < argc; ++i) sizes.push_back(std::atoi(argv[i]));
    if (sizes.empty()) sizes = {10000, 100000, 1000000};
    std::printf("family,n,static_pac_min_ms,static_pac_median_ms,kpr_min_ms,kpr_median_ms,ratio_min,layers\n");
    for (const int n : sizes) {
        for (const std::string kind : {"mixed", "star", "comb", "reverse", "deep", "pop", "ties"}) {
            const pcf::Instance g = family(kind, n);
            std::vector<double> ts, tk;
            std::size_t layers = 0;
            for (int r = 0; r < reps; ++r) {
                for (int which = 0; which < 2; ++which) {
                    const bool first_static = (r % 2 == 0) == (which == 0);
                    const auto t0 = std::chrono::steady_clock::now();
                    const auto out = first_static ? pcf::compute_static_pac(g) : pcf::compute_kpr(g);
                    const auto t1 = std::chrono::steady_clock::now();
                    const double ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
                    (first_static ? ts : tk).push_back(ms);
                    if (r == 0 && which == 1) {
                        const auto other = first_static ? pcf::compute_kpr(g) : pcf::compute_static_pac(g);
                        if (!same(out, other)) { std::fprintf(stderr, "layers differ on %s %d\n", kind.c_str(), n); return 1; }
                        layers = out.layers.size();
                    }
                }
            }
            const double ms = *std::min_element(ts.begin(), ts.end()), mk = *std::min_element(tk.begin(), tk.end());
            std::printf("%s,%d,%.1f,%.1f,%.1f,%.1f,%.2f,%zu\n", kind.c_str(), n, ms, median(ts), mk, median(tk), ms / mk, layers);
            std::fflush(stdout);
        }
    }
    return 0;
}
