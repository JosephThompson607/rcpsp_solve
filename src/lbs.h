//
// Created by Joseph Thompson on 2026-11-20.
//

#ifndef LBS_H
#define LBS_H
#include <vector>
#include "RCPSP.h"

struct CriticalPathInfo {
    int f_len = 0;          // critical path length (= precedence-only makespan bound)
    std::vector<int> heads;  // heads[i]: earliest start of i considering precedence only
    std::vector<int> p_heads; //Path only heads (Used for advanced tails calculation, otherwise heads = p_heads)
    std::vector<int> early_finish;
    std::vector<int> tails;  //longest path of successors (latest finish of i)
    std::vector<int> p_tails; //Path only tails
    std::vector<int> late_start;
    std::vector<int> late_finish;
    std::vector<int> path;   // one critical path, in precedence order
    std::vector<std::vector<int>> paths_for; //Critical path for each node (forward)
    std::vector<std::vector<int>> paths_back; //Critical path for each node (forward)
};


struct BasicBounds {
    CriticalPathInfo cp;
    int lb;
    std::string source_name;
};


// Critical path (CPM) with heads, tails and one critical path.
CriticalPathInfo critical_path_info(const RCPSP& p,const std::vector<int>& topo_sort, int ub = -1,  bool track_subpaths=false);
[[nodiscard]] CriticalPathInfo critical_path_info(const RCPSP& p, int ub=-1,  bool track_subpaths=false);
std::size_t idx(int i);
// Longest path through the precedence graph, weighted by durations.
[[nodiscard]] int critical_path_bound(const RCPSP& p);

//Resource capacity bounds
int capacity_bound(const RCPSP& p);
int capacity_bound(const RCPSP& p, const std::vector<int> & tasks);
// max over resources k of ceil( sum_i d_i * r_ik / R_k ).
[[nodiscard]] int resource_bound(const RCPSP& p);

// Critical sequence bound (Stinson, Davis & Khumawala style). Takes a critical path
// of length L and, for every task j off the path, adds the part of j's duration that
// cannot overlap the path: L + max_j max(0, d_j - sum of d_i over path tasks i that
// can run in parallel with j). "Can run in parallel" = not precedence-related and
// resource-compatible. Never worse than the critical path bound.
[[nodiscard]] int critical_sequence_bound(const RCPSP& p);
[[nodiscard]] int critical_sequence_bound(const RCPSP& p, const CriticalPathInfo& cp); // reuses a computed critical path
int path_lb3(const RCPSP &p, const CriticalPathInfo &cp, const std::vector<int> & path, const std::vector<int>& parallel_tasks, int base);

// All bounds at once (computes the critical path only once).
[[nodiscard]] BasicBounds compute_basic_lbs(const RCPSP& p);
BasicBounds compute_basic_lbs(const RCPSP &p, const CriticalPathInfo &cp);
int basic_lb(const RCPSP& p);
int basic_lb(const RCPSP &p, const CriticalPathInfo &cp);
void calc_pw(const RCPSP &rcpsp, std::vector<int>& weights, int i);
void calc_rpw(const RCPSP &rcpsp, std::vector<int>& weights, int i);

std::vector<int> correct_tails_pw(const RCPSP &rcpsp, CriticalPathInfo &tails,
                                  const std::vector<int> &new_parents,
                                  const std::vector<int> &topo_pos, std::vector<int> &pw) ;

std::vector<int> correct_heads_rpw(const RCPSP &rcpsp, CriticalPathInfo &cp,
                                   const std::vector<int> &new_children,
                                   const std::vector<int> &topo_pos, std::vector<int> &rpw);

std::vector<int> correct_tails_pw_cp(const RCPSP &rcpsp,
                                     CriticalPathInfo &cp,
                                     const std::vector<int> &new_parents, const std::vector<int> &topo_pos,
                                     std::vector<int> &pw,
                                     int ub = -1);

std::vector<int> correct_heads_rpw_cp(const RCPSP &rcpsp,
                                      CriticalPathInfo &cp,
                                      const std::vector<int> &new_children, const std::vector<int> &topo_pos,
                                      std::vector<int> &rpw);
#endif //LBS_H
