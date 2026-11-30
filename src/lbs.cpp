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


//Turns integer to size_t to avoid annoying warnings
std::size_t idx(int i) { return static_cast<std::size_t>(i); }

void validate(const RCPSP& p) {
    if (p.N < 0) throw std::invalid_argument("N is negative");
    const auto n = idx(p.N);
    if (p.task_time.size() != n || p.resource_requests.size() != n)
        throw std::invalid_argument("task_time / resource_requests size does not match N");
    for (const auto& row : p.resource_requests)
        if (row.size() != p.capacities.size())
            throw std::invalid_argument("a resource_requests row does not match capacities.size()");
    for (const auto& [u, v] : p.precs)
        if (u < 0 || u >= p.N || v < 0 || v >= p.N)
            throw std::invalid_argument("precedence pair out of range");
}
struct PredCount {
    std::vector<int> no_pred;
    std::vector<int> pred_counts;
};


PredCount get_pred_counts(const std::vector<std::vector<int>>& dir_preds) {
    std::vector<int> no_pred;
    std::vector<int> pred_counts(dir_preds.size(), 0);
    no_pred.reserve(dir_preds.size());

    for (int i=0; i < dir_preds.size(); i++) {

        if (dir_preds[i].empty()) {
            no_pred.push_back(i);
        }
        else {
            pred_counts[i] = dir_preds[i].size();
        }


    }
    return PredCount{no_pred, pred_counts};
}
std::vector<int>get_topo_sort(const std::vector<std::vector<int>>& dir_preds, const std::vector<std::vector<int>>& dir_sucs) {
    std::vector<int> topo_sort;
    topo_sort.reserve(dir_preds.size());
    PredCount preds = get_pred_counts(dir_preds);
    while (!preds.no_pred.empty()) {
        int task = preds.no_pred.back();
        preds.no_pred.pop_back();
        topo_sort.push_back(task);
        for (const int suc: dir_sucs[task]) {
            preds.pred_counts[suc]--;
            if (preds.pred_counts[suc] == 0) {
                preds.no_pred.push_back(suc);
            }
        }
    }
    if (topo_sort.size() != dir_preds.size()) throw std::invalid_argument("precedence graph contains a cycle");
    return topo_sort;

}


// struct CriticalPathInfo {
//     int length = 0;          // critical path length (= precedence-only makespan bound)
//     std::vector<int> heads;  // heads[i]: earliest start of i considering precedence only
//     std::vector<int> tails;  // tails[i]: longest path from the *finish* of i to the project end
//     //           (excludes task_time[i]), so
//     //           heads[i] + task_time[i] + tails[i] = longest path through i
//     std::vector<int> path;   // one critical path, in precedence order
// };


int calc_tail(const RCPSP& p, const std::vector<float>& tails, int node) {
    float best = 0;
    for (int suc : p.dir_suc[node]) {
        best = std::max(best,  tails[suc]+ p.task_time[suc]);
    }
    return best;
}
int calc_head(const RCPSP& p, const std::vector<float>& heads, int node) {
    float best = 0;
    for (int pred : p.dir_pred[node]) {
        best = std::max(best, heads[pred] + p.task_time[pred]);
    }
    return best ;
}
CriticalPathInfo critical_path_info(const RCPSP& p, int ub = -1) {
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
