//
// Created by Joseph Thompson on 2026-11-20.
//

#ifndef LBS_H
#define LBS_H
#include <vector>
#include "RCPSP.h"

struct CriticalPathInfo {
    int f_len = 0;          // critical path length (= precedence-only makespan bound)
    std::vector<int> early_start;  // heads[i]: earliest start of i considering precedence only
    std::vector<int> early_finish;
    std::vector<int> tails;  //cumulative time of successors
    std::vector<int> late_start;
    std::vector<int> late_finish;
    std::vector<int> path;   // one critical path, in precedence order
};

struct LowerBounds {
    int critical_path = 0;
    int resource = 0;
    int critical_sequence = 0;
    int best = 0; // max of the above
};

// Critical path (CPM) with heads, tails and one critical path.
[[nodiscard]] CriticalPathInfo critical_path_info(const RCPSP& p, int ub);
std::size_t idx(int i);
// Longest path through the precedence graph, weighted by durations.
[[nodiscard]] int critical_path_bound(const RCPSP& p);

// max over resources k of ceil( sum_i d_i * r_ik / R_k ).
[[nodiscard]] int resource_bound(const RCPSP& p);

// Critical sequence bound (Stinson, Davis & Khumawala style). Takes a critical path
// of length L and, for every task j off the path, adds the part of j's duration that
// cannot overlap the path: L + max_j max(0, d_j - sum of d_i over path tasks i that
// can run in parallel with j). "Can run in parallel" = not precedence-related and
// resource-compatible. Never worse than the critical path bound.
[[nodiscard]] int critical_sequence_bound(const RCPSP& p);
[[nodiscard]] int critical_sequence_bound(const RCPSP& p, const CriticalPathInfo& cp); // reuses a computed critical path

// All bounds at once (computes the critical path only once).
[[nodiscard]] LowerBounds compute_lower_bounds(const RCPSP& p);
#endif //LBS_H
