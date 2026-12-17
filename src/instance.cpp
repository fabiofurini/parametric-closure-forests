#include "parametric_closure/instance.hpp"

#include "internal/work_graph.hpp"

#include <algorithm>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <limits>
#include <numeric>
#include <sstream>
#include <stdexcept>

namespace pcf {

bool is_dag(const Instance& instance) {
    // Kahn's algorithm on a compressed (CSR) adjacency: two flat arrays
    // instead of one vector per vertex.
    const int n = instance.n;
    std::vector<int> start(n + 1, 0), degree(n, 0), target(instance.arcs.size());
    for (const auto& arc : instance.arcs) {
        ++start[arc.tail + 1];
        ++degree[arc.head];
    }
    for (int v = 0; v < n; ++v) start[v + 1] += start[v];
    {
        std::vector<int> fill(start.begin(), start.end() - 1);
        for (const auto& arc : instance.arcs) target[fill[arc.tail]++] = arc.head;
    }
    std::vector<int> queue;
    queue.reserve(n);
    for (int v = 0; v < n; ++v) if (degree[v] == 0) queue.push_back(v);
    for (std::size_t head = 0; head < queue.size(); ++head) {
        const int u = queue[head];
        for (int i = start[u]; i < start[u + 1]; ++i) if (--degree[target[i]] == 0) queue.push_back(target[i]);
    }
    return static_cast<int>(queue.size()) == n;
}

bool is_forest(const Instance& instance) {
    std::vector<int> parent(instance.n);
    std::iota(parent.begin(), parent.end(), 0);
    auto find = [&](int v) {
        int root = v;
        while (parent[root] != root) root = parent[root];
        while (parent[v] != v) {
            const int next = parent[v];
            parent[v] = root;
            v = next;
        }
        return root;
    };
    for (const auto& arc : instance.arcs) {
        const int a = find(arc.tail);
        const int b = find(arc.head);
        if (a == b) return false;
        parent[a] = b;
    }
    return true;
}

bool is_in_forest(const Instance& instance) {
    if (!is_forest(instance) || !is_dag(instance)) return false;
    std::vector<int> degree(instance.n, 0);
    for (const auto& arc : instance.arcs) if (++degree[arc.tail] > 1) return false;
    return true;
}

bool is_out_forest(const Instance& instance) {
    if (!is_forest(instance) || !is_dag(instance)) return false;
    std::vector<int> degree(instance.n, 0);
    for (const auto& arc : instance.arcs) if (++degree[arc.head] > 1) return false;
    return true;
}

void validate_instance(const Instance& instance, bool require_forest) {
    if (instance.n <= 0 || static_cast<int>(instance.profit.size()) != instance.n ||
        static_cast<int>(instance.weight.size()) != instance.n) {
        throw std::invalid_argument("invalid parametric maximum-closure instance dimensions");
    }
    for (const auto weight : instance.weight) {
        if (weight <= 0) throw std::invalid_argument("all weights must be positive");
    }
    __int128 total_absolute_profit = 0;
    __int128 total_weight = 0;
    for (int v = 0; v < instance.n; ++v) {
        const auto profit = instance.profit[v];
        total_absolute_profit += profit < 0 ? -static_cast<__int128>(profit) : profit;
        total_weight += instance.weight[v];
    }
    const __int128 limit = static_cast<__int128>(std::numeric_limits<std::int64_t>::max()) / 4;
    if (total_absolute_profit > limit || total_weight > limit) {
        throw std::invalid_argument("instance coefficient totals exceed the exact arithmetic safety bound");
    }
    std::vector<std::uint64_t> keys;
    keys.reserve(instance.arcs.size());
    for (const auto& arc : instance.arcs) {
        if (arc.tail < 0 || arc.tail >= instance.n || arc.head < 0 || arc.head >= instance.n || arc.tail == arc.head) {
            throw std::invalid_argument("invalid closure arc endpoint");
        }
        keys.push_back((static_cast<std::uint64_t>(arc.tail) << 32) | static_cast<std::uint32_t>(arc.head));
    }
    std::sort(keys.begin(), keys.end());
    if (std::adjacent_find(keys.begin(), keys.end()) != keys.end()) throw std::invalid_argument("duplicate closure arc");
    if (!is_dag(instance)) throw std::invalid_argument("closure graph must be acyclic");
    if (require_forest && !is_forest(instance)) throw std::invalid_argument("algorithm requires an underlying forest");
}

ClosureLayer make_closure_layer(const Instance& instance, std::vector<int> nodes) {
    return build_closure_layer(instance, std::move(nodes));
}

void canonicalize(ClosureLayerSequence& sequence) {
    std::vector<ClosureLayer> merged;
    for (auto& layer : sequence.layers) {
        std::sort(layer.nodes.begin(), layer.nodes.end());
        if (!merged.empty() && compare(merged.back().ratio(), layer.ratio()) == 0) {
            auto& previous = merged.back();
            previous.nodes.insert(previous.nodes.end(), layer.nodes.begin(), layer.nodes.end());
            std::sort(previous.nodes.begin(), previous.nodes.end());
            previous.profit += layer.profit;
            previous.weight += layer.weight;
        } else {
            merged.push_back(std::move(layer));
        }
    }
    sequence.layers = std::move(merged);
}

Instance read_instance(const std::string& path) {
    std::ifstream input(path);
    if (!input) throw std::runtime_error("cannot open instance: " + path);
    std::string magic;
    int version = 0;
    if (!(input >> magic >> version) || magic != "pcf" || version != 1) {
        throw std::invalid_argument("expected 'pcf 1' header");
    }
    Instance instance;
    std::string field;
    if (!(input >> field >> instance.n) || field != "n") throw std::invalid_argument("expected n field");
    if (!(input >> field) || field != "profits") throw std::invalid_argument("expected profits field");
    instance.profit.resize(instance.n);
    for (auto& value : instance.profit) if (!(input >> value)) throw std::invalid_argument("invalid profit list");
    if (!(input >> field) || field != "weights") throw std::invalid_argument("expected weights field");
    instance.weight.resize(instance.n);
    for (auto& value : instance.weight) if (!(input >> value)) throw std::invalid_argument("invalid weight list");
    int m = 0;
    if (!(input >> field >> m) || field != "arcs" || m < 0) throw std::invalid_argument("expected arc count");
    instance.arcs.reserve(m);
    for (int e = 0; e < m; ++e) {
        int tail = 0;
        int head = 0;
        if (!(input >> tail >> head)) throw std::invalid_argument("invalid closure arc");
        instance.arcs.push_back({tail - 1, head - 1});
    }
    validate_instance(instance);
    return instance;
}

void write_sequence(std::ostream& out, const ClosureLayerSequence& sequence) {
    out << "layers " << sequence.layers.size() << '\n';
    for (std::size_t i = 0; i < sequence.layers.size(); ++i) {
        const auto& layer = sequence.layers[i];
        out << "layer " << (i + 1) << " ratio " << layer.profit << '/' << layer.weight << " nodes";
        for (const int v : layer.nodes) out << ' ' << (v + 1);
        out << '\n';
    }
}

}  // namespace pcf
