#!/usr/bin/env python3
"""Random recursive in-tree or out-tree for scaling tests.

Vertex v >= 1 gets a parent drawn uniformly from 0..v-1. In-tree: arc
v -> parent (every vertex has at most one successor, HIPaC); out-tree:
arc parent -> v (at most one predecessor, HOPaC). Profits uniform in
[-1000, 1000], weights uniform in [1, 100]. Arcs are written 1-indexed.

Usage: generate_random_recursive_forest.py <n> <in|out> <output.pcf> [seed]
"""
import random
import sys


def main():
    n, kind, out = int(sys.argv[1]), sys.argv[2], sys.argv[3]
    random.seed(int(sys.argv[4]) if len(sys.argv) > 4 else 0)
    parent = [-1] + [random.randrange(0, v) for v in range(1, n)]
    profit = [random.randint(-1000, 1000) for _ in range(n)]
    weight = [random.randint(1, 100) for _ in range(n)]
    with open(out, "w") as f:
        f.write(f"pcf 1\nn {n}\nprofits\n" + " ".join(map(str, profit)) + "\nweights\n"
                + " ".join(map(str, weight)) + f"\narcs {n - 1}\n")
        for v in range(1, n):
            a, b = (v, parent[v]) if kind == "in" else (parent[v], v)
            f.write(f"{a + 1} {b + 1}\n")


if __name__ == "__main__":
    main()
