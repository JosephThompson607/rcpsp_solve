//
// Created by Joseph Thompson on 2026-11-20.
//

#include "lbs.h"
// lower_bounds.cpp -- makespan lower bounds for the RCPSP

#include "./RCPSP.h"
#include <algorithm>
#include <cstddef>
#include <ranges>
#include <stdexcept>
#include <utility>
#include <cmath>

//Turns integer to size_t to avoid annoying warnings
std::size_t idx(int i) { return static_cast<std::size_t>(i); }

struct PredCount {
    std::vector<int> no_pred;
    std::vector<int> pred_counts;
};





// struct CriticalPathInfo {
//     int length = 0;          // critical path length (= precedence-only makespan bound)
//     std::vector<int> heads;  // heads[i]: earliest start of i considering precedence only
//     std::vector<int> tails;  // tails[i]: longest path from the *finish* of i to the project end
//     //           (excludes task_time[i]), so
//     //           heads[i] + task_time[i] + tails[i] = longest path through i
//     std::vector<int> path;   // one critical path, in precedence order
// };

//Critical Path tails (Need for comparisons)
int calc_tail(const RCPSP& p, const std::vector<float>& tails, int node) {
    float best = 0;
    for (int suc : p.dir_suc[node]) {
        best = std::max(best,  tails[suc]+ p.task_time[suc]);
    }
    return best;
}
//Critial path heads
int calc_head(const RCPSP& p, const std::vector<float>& heads, int node) {
    float best = 0;
    for (int pred : p.dir_pred[node]) {
        best = std::max(best, heads[pred] + p.task_time[pred]);
    }
    return best ;
}


CriticalPathInfo critical_path_info(const RCPSP& p, const int ub = -1) {
    //Calculates heads, tails, and critical path
    int N = p.N;
    std::vector<int> top_sort = get_topo_sort(p.dir_pred,p.dir_suc);
    CriticalPathInfo cp;
    cp.heads.assign(N, 0);//Earliest start time
    cp.early_finish.assign(N, 0);
    cp.tails.assign(N, 0.0);
    cp.f_len =0;
    std::vector<int> best_pred(N, -1);
    int last = -1;
    for (int node : top_sort) {
        const int finish = cp.heads[node] + p.task_time[node];
        cp.early_finish[node] = finish;
        if (cp.f_len <= finish) {
            last = node;
            cp.f_len = finish;
        }
        for (int suc : p.dir_suc[node]) {
            if (cp.heads[suc] <= finish) {
                cp.heads[suc] = finish;
               best_pred[suc] = node;
            }
        }
    }
    cp.late_finish.assign(N, 0);
    cp.late_start.assign(N, 0);
    int end = cp.f_len;
    if (ub != -1) {
        end = ub;
    }
    //Recovers critical path
    for (int v = last; v != -1; v = best_pred[v]) cp.path.push_back(v);
    std::reverse(cp.path.begin(), cp.path.end());
    //calculates tails
    for (int node : std::views::reverse(top_sort)) {
        cp.tails[node] = calc_tail(p, cp.tails , node);
        cp.late_finish[node] = end - cp.tails[node];
        cp.late_start[node] = cp.late_finish[node] - p.task_time[node];
    }
    return cp;
}





void calc_pw(const RCPSP &rcpsp, std::vector<int>& weights, int i) {
    weights[i] = rcpsp.task_time[i]; // Own weight
    //Iterates through the transitive closure matrix and adds to weights
    for (const auto &suc : rcpsp.suc[i]) {
        weights[i] += rcpsp.task_time[suc];
    }
}

void calc_rpw(const RCPSP &rcpsp, std::vector<int>& weights, int i) {
    weights[i] = rcpsp.task_time[i]; // Own weight
    //Iterates through the transitive closure matrix and adds to weights
    for (const auto &pred : rcpsp.pred[i]) {
        weights[i] += rcpsp.task_time[pred];
    }
}


//updates tails information for nodes upstream of an added edge
std::pair<std::vector<float>, std::vector<int>> correct_tails_pw(const RCPSP &rcpsp, std::vector<float> &tails,
                                                                const std::vector<int> &new_parents,
                                                                const std::vector<int> &topo_pos, std::vector<int> &pw) {
    std::vector<char> seen(rcpsp.N, 0);
    std::vector<int> todo;
    for (int s : new_parents) {
        if (!seen[s]) { seen[s] = 1; todo.push_back(s); }
        for (int p : rcpsp.pred[s])
            if (!seen[p]) { seen[p] = 1; todo.push_back(p); }
    }
    // tails depend on successors, so process later tasks first
    std::sort(todo.begin(), todo.end(),
              [&](int a, int b) { return topo_pos[a] > topo_pos[b]; });
    for (int t : todo) {

        calc_tail(rcpsp, tails, t);
        calc_pw(rcpsp, pw, t);
    }
    return {tails, pw};
}
//updates heads information for nodes downstream of an added edge
std::pair<std::vector<float>, std::vector<int>> correct_heads_rpw(const RCPSP &rcpsp, std::vector<float> &heads,
                                                              const std::vector<int> &new_children,
                                                              const std::vector<int> &topo_pos, std::vector<int> &rpw) {
    std::vector<char> seen(rcpsp.N, 0);
    std::vector<int> todo;
    for (int j : new_children) {
        if (!seen[j]) {
            seen[j] = 1; todo.push_back(j);
        }
        for (int s : rcpsp.suc[j]) if (!seen[s]) { seen[s] = 1;

            todo.push_back(s); }
    }
    std::sort(todo.begin(), todo.end(), [&](int a, int b){ return topo_pos[a] < topo_pos[b]; });
    for (const int t : todo) {
        calc_head(rcpsp, heads,t);
        calc_rpw(rcpsp, rpw, t);
    }
    return {heads, rpw};
}

int capacity_bound(const RCPSP & p) {
    double lb = 0;
    std::vector<double> demands(p.capacities.size(), 0);
    for (int i=0; i < p.resource_requests.size(); i++) {
        for (int idx = 0; idx < p.capacities.size(); idx++) {
                demands[idx] += (1.0 *p.task_time[i] * p.resource_requests[i][idx])/p.capacities[idx];
        }
    }
    lb = *std::max_element(demands.begin(), demands.end());
    return ceil(lb);
}

//Uses resource considerations to strengthen critical path lower bound
int critical_sequence_bound(const RCPSP &p, const CriticalPathInfo &cp) {
    std::vector<int> interval_lengths(p.N , 0); //best window lengths, -1 means that the task in on the critical path
    std::vector<int> seq_lengths(p.N, 0); //Current window length
    int cum_time = 0;
    //Step 1: construct window lengths for parallel tasks
    for (int task: cp.path) {
        int t_start = cum_time;
        int t_end = t_start + p.task_time[task];
        for (int j=0; j < p.resource_requests.size(); j++) {
            if (task == j) { //mark tasks in critical path
                interval_lengths[j] = -1;
                continue;
            }
            if ((interval_lengths[j]==-1)||(cp.heads[j] >= t_end)|| (cp.late_finish[j] <= t_start)) {
                //If not in tasks window, not interesting
                continue;
            }
            const bool related = p.t_close_mat[static_cast<std::size_t>(task) * p.N + j]
                  || p.t_close_mat[static_cast<std::size_t>(j) * p.N + task];

            if (p.incompat[task * p.N + j] ||related) {
                //Incompatible tasks, reset current window
                seq_lengths[j] = 0 ;
            }
            else {//Window is still going
                seq_lengths[j] += p.task_time[task];
                //Check
                interval_lengths[j] = std::max( interval_lengths[j], seq_lengths[j] );
            }
        }
        cum_time = t_end;
    }
    //Step 2 Check and see if window lengths for parallel tasks are long enough
    int lb3 = cp.f_len;
    for (int i=0; i < p.N; i++) {
        if (interval_lengths[i] ==-1) continue;
        lb3 = std::max(lb3, cp.f_len + std::max(0, p.task_time[i] - interval_lengths[i] ));
    }
    return lb3;

}


BasicBounds compute_basic_lbs(const RCPSP &p) {
    CriticalPathInfo cp = critical_path_info(p);
    int cap_bound = capacity_bound(p);
    int cs_bound = critical_sequence_bound(p, cp);
    std::string method = "cp";
    int lb = cp.f_len;
    if (cap_bound > cs_bound) {
        method = "capacity";
        lb = cap_bound;
    }
    else if (cs_bound> cp.f_len) {
        method = "critical_sequence";
        lb = cs_bound;
    }

    return BasicBounds{cp, lb, method};
}


int basic_lb(const RCPSP &p) {
    const BasicBounds lbs = compute_basic_lbs(p);
    return lbs.lb;
}