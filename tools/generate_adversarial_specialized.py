#!/usr/bin/env python3
"""Adversarial in-/out-forests for the v0.4.0 HIPaC/HOPaC data structures.

Two families, each in an in-forest version (for HIPaC) and its dual
out-forest version (for HOPaC: arcs reversed, profits negated). All weights 1.

  path_in      path 0 -> 1 -> ... -> n-1, profits 2n, 2n-1, ..., n+1.
               The greedy contracts the growing block {0..i} into i+1 at every
               step: v0.4.0 copied 1 + 2 + ... + (n-1) member ids (Theta(n^2)).
  leaves_in    k = n/2 leaves of profit -10n point to v0; path v0 -> ... ->
               v_{k-1} with profits 2k, ..., k+1. Every contraction along the
               path rewrote the arcs of the same k leaves (Theta(n^2)).

Usage: generate_adversarial_specialized.py --output DIR --sizes 1000,2000,...
"""
import argparse
import pathlib


def write(path, profits, weights, arcs):
    with open(path, "w") as f:
        f.write("pcf 1\n")
        f.write(f"n {len(profits)}\n")
        f.write("profits " + " ".join(map(str, profits)) + "\n")
        f.write("weights " + " ".join(map(str, weights)) + "\n")
        f.write(f"arcs {len(arcs)}\n")
        for u, v in arcs:
            f.write(f"{u + 1} {v + 1}\n")  # the .pcf format is 1-indexed


def path_in(n):
    return [2 * n - i for i in range(n)], [(i, i + 1) for i in range(n - 1)]


def leaves_in(n):
    k = n // 2
    profits = [2 * k - i for i in range(k)] + [-10 * n] * (n - k)
    arcs = [(i, i + 1) for i in range(k - 1)] + [(k + j, 0) for j in range(n - k)]
    return profits, arcs


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--output", required=True)
    parser.add_argument("--sizes", required=True)
    args = parser.parse_args()
    out = pathlib.Path(args.output)
    out.mkdir(parents=True, exist_ok=True)
    for n in map(int, args.sizes.split(",")):
        for name, build in (("path", path_in), ("leaves", leaves_in)):
            profits, arcs = build(n)
            weights = [1] * n
            write(out / f"{name}_in_n{n}.pcf", profits, weights, arcs)
            write(out / f"{name}_out_n{n}.pcf", [-p for p in profits], weights, [(v, u) for u, v in arcs])


if __name__ == "__main__":
    main()
