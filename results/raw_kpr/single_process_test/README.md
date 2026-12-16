# KPR, HPaC and RaC up to n = 10^6, one process per algorithm (16 Dec 2026)

A first test, run before the paired campaign of [`docs/KPR.md`](../../../docs/KPR.md)
(Part 3). It is **not** the official protocol of the paper. Its purpose is to reach
n = 10^6 and to measure memory: each algorithm runs in its own process, so the peak RSS
is per algorithm (it includes reading the instance). In the paired campaign all
algorithms share one process and memory cannot be separated.

- Instances: one seed (0) per configuration, n = 10^3, 10^4, 10^5, 10^6. Random mixed
  forests with `tools/generate_random_instances.py` (rho = 1.0; coefficient families
  independent-signed, near-ties, exact-ties), paths, binary trees and stars with
  `tools/generate_structured_instances.py` (independent-signed).
- Runs: median of 3 repetitions (1 at n = 10^6), timeout 600 s per call, Release build,
  same machine as the paired campaign (Intel i5-14500T, 16 GB). The binary embeds commit
  `eca21ff`.
- Correctness: the layer sequences of KPR, HPaC and RaC agree on every instance.
- Files: [`results.csv`](results.csv) (raw `pcf_benchmark` rows), [`run.sh`](run.sh)
  (driver), [`failures.txt`](failures.txt) (the two HPaC timeouts on stars).

| instance | layers | KPR ms | HPaC ms | RaC ms | HPaC/KPR | RaC/KPR | peak RSS MB KPR/HPaC/RaC |
|---|---:|---:|---:|---:|---:|---:|---|
| random n=10^4 independent-signed | 4997 | 5.5 | 22.5 | 51.5 | 4.1 | 9.4 | 6/8/32 |
| random n=10^5 independent-signed | 48153 | 59.9 | 338.6 | 715.4 | 5.7 | 11.9 | 31/43/245 |
| random n=10^6 independent-signed | 395182 | 1035.7 | 9526.5 | 9887.7 | 9.2 | 9.5 | 253/341/2213 |
| random n=10^6 near-ties | 6332 | 917.4 | 9377.3 | 8188.2 | 10.2 | 8.9 | 208/337/2213 |
| random n=10^6 exact-ties | 125633 | 964.0 | 7131.7 | 8788.8 | 7.4 | 9.1 | 214/335/2213 |
| path n=10^6 | 410056 | 540.9 | 1837.7 | 10162.1 | 3.4 | 18.8 | 243/243/2378 |
| binary n=10^6 | 400401 | 611.8 | 3187.7 | 6603.7 | 5.2 | 10.8 | 240/325/2221 |
| star n=10^4 | 4882 | 5.5 | 5626.7 | 48.0 | 1030 | 8.8 | 6/8/33 |
| star n=10^5 | 47181 | 56.8 | > 600 s (timeout) | 563.2 | — | 9.9 | 29/—/227 |
| star n=10^6 | 356199 | 786.2 | > 600 s (timeout) | 7353.4 | — | 9.4 | 249/—/2178 |

**Reading.** KPR is the fastest algorithm on every instance. Against HPaC it is 3–10×
faster on random, path and binary forests, and the gap grows with n; on stars HPaC meets
its O(n² log n) worst case. KPR is about 10× faster than RaC everywhere and uses about
1/9 of RaC's memory.
