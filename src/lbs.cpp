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
#include <csignal>
#include <numeric>

//Turns integer to size_t to avoid annoying warnings
std::size_t idx(int i) { return static_cast<std::size_t>(i); }

struct PredCount {
    std::vector<int> no_pred;
    std::vector<int> pred_counts;
};

struct PWRPW {
    std::vector<int> pw;
    std::vector<int> rpw;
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
int calc_tail(const RCPSP& p, const std::vector<int> &tails, int node) {
    int best = 0;
    for (int suc : p.dir_suc[node]) {
        best = std::max(best,  tails[suc]+ p.task_time[suc]);
    }
    return best;
}
//Critial path heads, for a series of heads correction, nodes must be calculated with a topo order
int calc_head(const RCPSP& p, const std::vector<int>& heads, int node) {
    int best = 0;
    for (int pred : p.dir_pred[node]) {
        best = std::max(best, heads[pred] + p.task_time[pred]);
    }
    return best ;
}

int improve_head(const RCPSP& p, const CriticalPathInfo& cp, int task) {
    return std::max({cp.heads[task],
                     path_lb3(p, cp, cp.paths_for[task], p.pred[task], cp.p_heads[task]),
                     capacity_bound(p, p.pred[task])});
}
int improve_tail(const RCPSP& p, const CriticalPathInfo& cp, int task) {
    return std::max({cp.tails[task],
                     path_lb3(p, cp, cp.paths_back[task], p.suc[task], cp.p_tails[task]),
                     capacity_bound(p, p.suc[task])});
}



void improve_heads_tails(const RCPSP& p, CriticalPathInfo & cp, std::vector<int> topo_sort) {
    //Improves heads and tails by decomposing by subprojects (source -> i) and (i->sink)
    for (int i : topo_sort) {
        cp.heads[i] = improve_head(p, cp, i);
    }
    for (int i : topo_sort | std::views::reverse) {
        cp.tails[i] = improve_tail(p, cp, i);
    }
}


CriticalPathInfo critical_path_info(const RCPSP& p,const std::vector<int>& topo_sort, const int ub, const bool track_subpaths ) {
    int N = p.N;
    CriticalPathInfo cp;
    cp.heads.assign(N, 0);//Earliest start time
    cp.early_finish.assign(N, 0);
    cp.tails.assign(N, 0.0);
    cp.f_len =0;
    std::vector<int> best_pred(N, -1);
    if (track_subpaths) { //Subpaths are tracked for improved heads and tails
        cp.paths_for.assign(N, {});
        cp.paths_back.assign(N, {});
    }
    int last = -1;
    for (int node : topo_sort) {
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
                if (track_subpaths) {
                    //Successors critical path is this node's critical path plus the node
                    cp.paths_for[suc] = cp.paths_for[node];
                    cp.paths_for[suc].push_back(node);
                }

            }
        }
    }
    cp.late_finish.assign(N, 0);
    cp.late_start.assign(N, 0);
    int end = cp.f_len;
    //Allows for optional upper bound to tighten latest finish and start
    if (ub > end) {
        end = ub;
    }
    //Recovers critical path
    for (int v = last; v != -1; v = best_pred[v]) cp.path.push_back(v);
    std::reverse(cp.path.begin(), cp.path.end());
    //calculates tails
    for (int node : std::views::reverse(topo_sort)) {
        float old_tail = cp.tails[node];


        for (int suc : p.dir_suc[node]) {
            if (cp.tails[suc] + p.task_time[suc] > cp.tails[node]) {
                cp.tails[node] = cp.tails[suc] + p.task_time[suc];
                if (track_subpaths) {
                    //Save order as node -> ... -> sink
                    auto& pb = cp.paths_back[node];
                    pb.clear();
                    pb.push_back(suc);
                    pb.insert(pb.end(), cp.paths_back[suc].begin(), cp.paths_back[suc].end());
                }
            }
        }
        cp.late_finish[node] = end - cp.tails[node];
        cp.late_start[node] = cp.late_finish[node] - p.task_time[node];
    }

    if (track_subpaths) {
        cp.p_tails = cp.tails;
        cp.p_heads = cp.heads;
        // Use bounding arguments to raise the heads and tails (classical heads and tails saved to p_heads/tails
        improve_heads_tails(p, cp, topo_sort);
    }
    return cp;
}

CriticalPathInfo critical_path_info(const RCPSP& p, const int ub, const bool track_subpaths) {
    //Calculates heads, tails, and critical path
    int N = p.N;
    const std::vector<int> topo_sort = get_topo_sort(p.dir_pred,p.dir_suc);
    return critical_path_info(p, topo_sort, ub,  track_subpaths);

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
std::vector<int> correct_tails_pw(const RCPSP &rcpsp, CriticalPathInfo &cp,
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

        cp.tails[t] = calc_tail(rcpsp, cp.tails, t);
        calc_pw(rcpsp, pw, t);
    }
    return pw;
}
//updates heads information for nodes downstream of an added edge
std::vector<int> correct_heads_rpw(const RCPSP &rcpsp, CriticalPathInfo &cp,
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
        cp.heads[t] = calc_head(rcpsp, cp.heads,t);
        calc_rpw(rcpsp, rpw, t);
    }
    return rpw;
}


//updates tails information for nodes upstream of an added edge
std::vector<int> correct_tails_pw_cp(const RCPSP &rcpsp,
                                     CriticalPathInfo &cp,
                                     const std::vector<int> &new_parents, const std::vector<int> &topo_pos,
                                     std::vector<int> &pw,
                                     const int ub) {
    std::vector<char> seen(rcpsp.N, 0);
    std::vector<int> todo;
    int end = cp.f_len;
    if (ub > end) {
        end = ub;
    }

    for (int s : new_parents) {
        if (!seen[s]) { seen[s] = 1; todo.push_back(s); }
        for (int p : rcpsp.pred[s])
            if (!seen[p]) { seen[p] = 1; todo.push_back(p); }
    }
    // tails depend on successors, so process later tasks first
    std::sort(todo.begin(), todo.end(),
              [&](int a, int b) { return topo_pos[a] > topo_pos[b]; });
    for (int t : todo) {
        for (int suc : rcpsp.dir_suc[t]) {
            //Check if successor is longer than the current tail
            if (cp.p_tails[suc]+ rcpsp.task_time[suc] > cp.p_tails[t]) {
                //Update path lengths
                cp.p_tails[t] = cp.p_tails[suc] + rcpsp.task_time[suc];
                //Insert critical path of successor
                auto& pb = cp.paths_back[t];
                pb.clear();
                pb.push_back(suc);
                pb.insert(pb.end(), cp.paths_back[suc].begin(), cp.paths_back[suc].end());

            }
            cp.tails[t] = std::max(cp.tails[t], cp.tails[suc] + rcpsp.task_time[suc]);
        }
        cp.tails[t] = improve_tail(rcpsp, cp, t);
        cp.late_finish[t] = end - cp.tails[t];
        cp.late_start[t] = cp.late_finish[t] - rcpsp.task_time[t];

        calc_pw(rcpsp, pw, t);
    }
    return pw;
}
//updates heads information for nodes downstream of an added edge. Needs subpath tracking
std::vector<int> correct_heads_rpw_cp(const RCPSP &rcpsp,
                                      CriticalPathInfo &cp,
                                      const std::vector<int> &new_children, const std::vector<int> &topo_pos,
                                      std::vector<int> &rpw) {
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
        //Correct heads
        for (int pred : rcpsp.dir_pred[t]) {
            if(cp.p_heads[pred] + rcpsp.task_time[pred] > cp.p_heads[t]) {
                cp.p_heads[t] = cp.p_heads[pred] + rcpsp.task_time[pred];
                cp.paths_for[t] = cp.paths_for[pred];
                cp.paths_for[t].push_back(pred);

            }
            cp.heads[t] = std::max(cp.heads[t] , cp.heads[pred] + rcpsp.task_time[pred]);
        }
        cp.heads[t] = improve_head(rcpsp, cp, t);
        cp.early_finish[t] = cp.heads[t] + rcpsp.task_time[t];
        calc_rpw(rcpsp, rpw, t);
    }
    return rpw;
}

//Note, it could be wrong to take the ceiling if you are not careful with the set of tasks
int capacity_bound(const RCPSP & p, const std::vector<int> & tasks) {
    if (p.capacities.empty()) {
        return 0;
    }
    int lb = 0;
    //For each resource, calculate bpp bound
    for (int idx = 0; idx < p.capacities.size(); idx++) {
        const int capacity = p.capacities[idx];
        int demand =0;
        for (const int i:tasks) {
            demand += (p.task_time[i] * p.resource_requests[i][idx]);
        }
        int resource_lb = (demand + capacity - 1) / capacity;
        lb = std::max(lb, resource_lb);
    }
    return lb;
}

int capacity_bound(const RCPSP & p) {
    //Bound for All tasks
    std::vector<int> idx(p.N);
    std::iota(idx.begin(), idx.end(), 0);
    return capacity_bound(p, idx);
}



//Uses resource considerations to strengthen critical path lower bound
int critical_sequence_bound(const RCPSP &p, const CriticalPathInfo &cp) {
    std::vector<int> idx(p.N);
    std::iota(idx.begin(), idx.end(), 0);

    return path_lb3(p, cp, cp.path, idx, cp.f_len);

}

int path_lb3(const RCPSP &p, const CriticalPathInfo &cp, const std::vector<int> & path, const std::vector<int>& parallel_tasks, const int base ) {
    //No path implies now bound to improve
    if (path.empty()) {
        return 0;
    }
    std::vector<int> interval_lengths(p.N, 0); //best window lengths, -1 means that the task in on the critical path
    std::vector<int> seq_lengths(p.N, 0); //Current window length
    //This keeps the time windows synced. Start the time window at the first task
    int cum_time = cp.heads[path.front()];
    //Step 1: construct window lengths for parallel tasks
    for (const int task: path) {
        const int t_start = cum_time;
        const int t_end = t_start + p.task_time[task];
        for (const int j: parallel_tasks) {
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
    int lb3 = base;
    for (const int i: parallel_tasks) {
        if (interval_lengths[i] ==-1) continue;
        lb3 = std::max(lb3, base + std::max(0, p.task_time[i] - interval_lengths[i] ));
    }
    return lb3;

}

BasicBounds compute_basic_lbs(const RCPSP &p) {
    const CriticalPathInfo cp = critical_path_info(p);
    return compute_basic_lbs(p, cp);
}
BasicBounds compute_basic_lbs(const RCPSP &p, const CriticalPathInfo &cp) {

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

int basic_lb(const RCPSP &p, const CriticalPathInfo &cp) {
    const BasicBounds lbs = compute_basic_lbs(p, cp);
    return lbs.lb;
}

int basic_lb(const RCPSP &p) {
    const BasicBounds lbs = compute_basic_lbs(p);
    return lbs.lb;
}