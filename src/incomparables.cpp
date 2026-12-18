//
// Created by Joseph Thompson on 2026-10-26.
//

#include "incomparables.h"
#include <pybind11/pybind11.h>
#include <pybind11/numpy.h>
#include <pybind11/stl.h>
#include <vector>
#include <string>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <utility>
#include <ranges>
#include "RCPSP.h"
#include <limits>

#include "lbs.h"
#include "Schedule.h"
#include <functional>
#include <iostream>


namespace py = pybind11;
// void check_t_time_increase(
//     const RCPSP& rcpsp,
//     int i,
//     int j,
//     std::vector<bool>& increasables,
//     const std::vector<double>* heads,
//     const std::vector<double>* tails,
//     int ub
// ) {
//     if (!increasables[i] && !increasables[j])
//         return;
//
//     if (
//         (!rcpsp.is_pred(i, j) && !rcpsp.is_pred(j, i)) ||
//         rcpsp.is_dir_pred(i, j) ||
//         rcpsp.is_dir_pred(j, i)
//     ) {
//         if (rcpsp.get_tt(i) + rcpsp.get_tt(j) > rcpsp.C)
//             return;
//
//         if (heads && tails && ub) {
//             double p_i = static_cast<double>(rcpsp.get_tt(i)) / rcpsp.C;
//             double p_j = static_cast<double>(rcpsp.get_tt(j)) / rcpsp.C;
//
//             double latest_i = ub - std::ceil((*tails)[i] + p_i);
//             double latest_j = ub - std::ceil((*tails)[j] + p_j);
//             double earliest_i = std::ceil((*heads)[i] + p_i);
//             double earliest_j = std::ceil((*heads)[j] + p_j);
//
//             if (latest_i < earliest_j || latest_j < earliest_i)
//                 return;
//         }
//
//         increasables[i] = false;
//         increasables[j] = false;
//     }
// }



//Chains are dead where enforcing a precedence constraint raises the LB above the UB
bool chain_is_dead(
    const RCPSP& rcpsp,
    int ub,
    const std::vector<double>& heads,
    const std::vector<double>& tails,
    int first,
    int second
) {
    constexpr double EPS = 1e-9;
     double  p = static_cast<double>(rcpsp.get_tt(first) + rcpsp.get_tt(second));



    double total = heads[first] + p + tails[second];



    return std::ceil(total - EPS) >= ub;
}
// true if i must finish no later than j starts (edge i -> j is forced).
// If i finished after j started: makespan > heads[j] + tails[i], and makespans are integers.
bool forced_before(const std::vector<double>& heads, const std::vector<double>& tails,
                   int ub, int i, int j) {
    constexpr double EPS = 1e-9;
    return std::floor(heads[j] + tails[i] + EPS) + 1 >= ub;
}

// Paper's step 3: assume i does NOT precede j. Returns true if that is impossible (so add i -> j).
// topo = topological order of p, computed once outside the pair loop.
bool not_before_is_dead(const RCPSP& p, const std::vector<int>& topo, int ub,
                        const std::vector<double>& heads, const std::vector<double>& tails,
                        int i, int j) {
    constexpr double EPS = 1e-9;
    const double d_i = p.task_time[i], d_j = p.task_time[j];

    double h_i = heads[i], t_j = tails[j];
    if (p.incompat[static_cast<std::size_t>(i) * p.N + j]>1.0) {   // i !< j  =>  j < i
        h_i = std::max(h_i, heads[j] + d_j);
        t_j = std::max(t_j, tails[i] + d_i);
    } else {                                                    // j < i, or they overlap
        h_i = std::max(h_i, heads[j] - d_i + 1);
        t_j = std::max(t_j, tails[i] - d_j + 1);
    }
    if (h_i <= heads[i] && t_j <= tails[j]) return false;      // nothing improved
    //  If heads or tails were updated, check to see if that increases the makespan
    std::vector<double> h = heads, t = tails;                   // trial copies, thrown away afterwards
    h[i] = h_i;
    t[j] = t_j;
    for (int v : topo)                                   // heads, forward
        for (int s : p.dir_suc[v]) h[s] = std::max(h[s], h[v] + p.task_time[v]);

    for (int v : std::views::reverse(topo)) {            // tails, backward, with the bound folded in
        if (std::ceil(h[v] + p.task_time[v] + t[v] - EPS) >= ub) return true;   // check if new bound
        //Otherwise propogate to descendants
        for (int q : p.dir_pred[v]) t[q] = std::max(t[q], t[v] + p.task_time[v]);
    }
    return false;// ub = incumbent makespan
}

Incomparables list_incomparables_rcpsp(
    const RCPSP& rcpsp,
    const std::vector<std::pair<int, int>>& banned_edges,
    const std::vector<int>& prev_sol,
    const std::vector<double>& heads,
    const std::vector<double>& tails,
    const int ub, const bool propagate_heads
) {
    int n = rcpsp.N;

    bool use_bound = !heads.empty() && !tails.empty() && ub != 0;

    std::vector<std::pair<int,int>> valid_edges;
    std::vector<std::pair<int,int>> deduced_edges;
    std::vector<bool> increasables; //TODO: get it to work with resource increases (not critical)

    bool proven_optimal = false;
    std::vector<int> topo_sort = get_topo_sort(rcpsp.dir_pred, rcpsp.dir_suc);

    std::vector<char> banned(static_cast<size_t>(n) * n, 0);
    for (const auto& e : banned_edges) {
        if (e.first >= 0 && e.first < n && e.second >= 0 && e.second < n)
            banned[static_cast<size_t>(e.first) * n + e.second] = 1;
    }
    auto is_banned = [&](int i, int j) {
        return banned[static_cast<size_t>(i) * n + j] != 0;
    };

    for (int i = 0; i < n; ++i) {
        for (int j = i + 1; j < n; ++j) {
            // check_t_time_increase(
            //     rcpsp, i, j, increasables,
            //     use_bound ? &heads : nullptr,
            //     use_bound ? &tails : nullptr,
            //     ub
            // );

            if (rcpsp.is_pred(i, j) || rcpsp.is_pred(j, i))
                continue;

            const bool cannot_overlap = rcpsp.incompat[static_cast<size_t>(i) * n + j] > 1.0;
            bool ij_dead = false, ji_dead = false;


            if (use_bound) {
                ij_dead = chain_is_dead(rcpsp, ub, heads, tails, i, j);
                ji_dead = chain_is_dead(rcpsp, ub, heads, tails, j, i);
                //forced orders
                bool i_first = forced_before(heads, tails, ub, i, j);
                bool j_first = forced_before(heads, tails, ub, j, i);
                if (cannot_overlap) {                    // one order must hold, so a dead order forces the other
                    if (ji_dead) i_first = true;
                    if (ij_dead) j_first = true;
                }
                if (!i_first && propagate_heads) i_first = not_before_is_dead(rcpsp, topo_sort, ub, heads, tails, i, j);
                if (!j_first && propagate_heads) j_first = not_before_is_dead(rcpsp, topo_sort, ub, heads, tails, j, i);
                if (i_first && j_first) {
                    // Both orders forced: impossible unless both tasks have zero duration (they can then start together).
                    if (rcpsp.task_time[i] + rcpsp.task_time[j] > 0) proven_optimal = true;
                    continue;
                }
                //Add in edge from forced order
                if (i_first) { deduced_edges.emplace_back(i, j); continue; }
                if (j_first) { deduced_edges.emplace_back(j, i); continue; }

            }



            //Some pairs must overlap or j must be before i from bounding arguments
            //Should allow for tasks that overlap (i.e. can return {i,j} and {j,i} if they share time)
            if (!ij_dead && (prev_sol.empty() ||  ( prev_sol[i] + rcpsp.task_time[i] > prev_sol[j] )) && !is_banned(i, j))
                valid_edges.emplace_back(i, j);
            //Other pairs must overlap or i must come before j from bounding arguments
            if (!ji_dead && (prev_sol.empty() || ( prev_sol[j] + rcpsp.task_time[j] > prev_sol[i])) && !is_banned(j, i))
                valid_edges.emplace_back(j, i);
        }
    }

    return {
        valid_edges,
        deduced_edges,
        increasables,
        proven_optimal
    };
}

//TODO Check and  see if this works
Incomparables filter_incomparables_rcpsp(
    const RCPSP& rcpsp,
    const std::vector<std::pair<int, int>> &candidate_edges,
    // 1-based {a, b}: a before b
    const std::vector<std::pair<int, int>> &banned_edges,
    // 0-based
    const std::vector<int>& prev_seq,
    const std::vector<double>& heads,
    const std::vector<double>& tails,
    const int ub
) {
    const int n = rcpsp.N;
    const bool use_bound = !heads.empty() && !tails.empty() && ub != 0;

    std::vector<std::pair<int,int>> valid_edges;
    std::vector<std::pair<int,int>> deduced_edges;
    std::vector<bool> increasables(n, true);
    bool proven_optimal = false;

    valid_edges.reserve(candidate_edges.size());

    std::vector<char> banned(static_cast<size_t>(n) * n, 0);
    for (const auto& e : banned_edges) {
        if (e.first>= 0 && e.first < n && e.second >= 0 && e.second < n)
            banned[static_cast<size_t>(e.first) * n + e.second] = 1;
    }
    auto is_banned = [&](int a, int b) {
        return banned[static_cast<size_t>(a) * n + b] != 0;
    };
    auto try_emit = [&](int x, int y) {
        if ((prev_seq.empty() || prev_seq[x] > prev_seq[y]) && !is_banned(x, y)) {
                valid_edges.push_back({x , y});
        }
    };

    for (const auto& e : candidate_edges) {
        const int a = e.first;
        const int b = e.second ;
        if (a < 0 || a >= n || b < 0 || b >= n || a == b) continue;

        if (rcpsp.is_pred(a, b) || rcpsp.is_pred(b, a))
            continue;

        if (use_bound) {
            const bool ab_dead = chain_is_dead(rcpsp, ub, heads, tails, a, b);
            const bool ba_dead = chain_is_dead(rcpsp, ub, heads, tails, b, a);

            if (ab_dead && ba_dead) {
                proven_optimal = true;
                continue;
            }

            if (ab_dead || ba_dead) {
                const int first  = ba_dead ? a : b;
                const int second = ba_dead ? b : a;
                deduced_edges.push_back({first, second});
                continue;
            }
        }

        try_emit (a, b);
        try_emit (b, a);
    }
        //TODO Fix for resource increasing
        // for (int task = 0; task < n; ++task) {
        //     for (const int pred : rcpsp.dir_pred[task]) {
        //         check_t_time_increase(
        //             rcpsp, task, pred, increasables,
        //             use_bound ? &heads : nullptr,
        //             use_bound ? &tails : nullptr,
        //             ub
        //         );
        //     }
        // }


    return { valid_edges, deduced_edges, increasables, proven_optimal };
}
// A dummy source/sink task has zero duration and zero demand on every resource.
// Detected by content rather than by index, so it works wherever the dummies sit.
bool is_dummy(const RCPSP& rcpsp, const int i) {
    if (rcpsp.get_tt(i) != 0) return false;
    for (const int r : rcpsp.resource_requests[i]) {
        if (r != 0) return false;
    }
    return true;
}

// Resource factor (RF): average fraction of resource types that a real task requests.
// Dummy tasks are excluded, as in the standard definition.
double resource_factor(const RCPSP& rcpsp) {
    const int n = static_cast<int>(rcpsp.N);
    const size_t n_res = rcpsp.capacities.size();
    if (n_res == 0) return 0.0;

    double sum = 0.0;
    int n_real = 0;
    for (int i = 0; i < n; ++i) {
        if (is_dummy(rcpsp, i)) continue;
        int used = 0;
        for (const int r : rcpsp.resource_requests[i]) {
            if (r > 0) ++used;
        }
        sum += static_cast<double>(used) / static_cast<double>(n_res);
        ++n_real;
    }
    return n_real > 0 ? sum / n_real : 0.0;
}

// Resource strength (RS), per resource k:
//     RS_k = (cap_k - max_i r_ik) / (peak_k - max_i r_ik)
// where peak_k is the peak demand on k in the earliest-start schedule (start_i = heads[i]),
// ignoring resource limits. Returns {mean over resources, min over resources}.
// Lower = more resource-constrained. If peak_k == max_i r_ik, no overlap ever exceeds
// the largest single demand, so the resource can't bind and RS_k is set to 1.
// Values above 1 mean capacity exceeds the earliest-start peak (resource never binds).
std::pair<double, double> resource_strength(const RCPSP& rcpsp, const std::vector<int>& heads) {
    const int n = static_cast<int>(rcpsp.N);
    const size_t n_res = rcpsp.capacities.size();
    if (n_res == 0) return {1.0, 1.0};

    int horizon = 0;
    for (int i = 0; i < n; ++i) {
        horizon = std::max(horizon, heads[i] + rcpsp.get_tt(i));
    }

    double sum_rs = 0.0;
    double min_rs = std::numeric_limits<double>::max();

    for (size_t k = 0; k < n_res; ++k) {
        // Difference array -> demand profile over time for resource k
        std::vector<int> diff(horizon + 2, 0);
        int max_demand = 0;
        for (int i = 0; i < n; ++i) {
            const int dur = rcpsp.get_tt(i);
            const int r   = rcpsp.resource_requests[i][k];
            if (dur <= 0 || r <= 0) continue;
            max_demand = std::max(max_demand, r);
            diff[heads[i]]       += r;
            diff[heads[i] + dur] -= r;
        }
        int peak = 0, cur = 0;
        for (int t = 0; t <= horizon; ++t) {
            cur += diff[t];
            peak = std::max(peak, cur);
        }

        const int denom = peak - max_demand;
        const double rs_k = denom > 0
            ? static_cast<double>(rcpsp.capacities[k] - max_demand) / static_cast<double>(denom)
            : 1.0;

        sum_rs += rs_k;
        min_rs = std::min(min_rs, rs_k);
    }
    return {sum_rs / static_cast<double>(n_res), min_rs};
}

std::pair<float, float> calc_usage(const RCPSP& rcpsp, const std::vector<int>& requests, const int duration, const int ub) {

    float max_res = 0; //Most use of a resource, normalized by ub
    float avg_res = 0; //Avg use of all resources, normalized by ub
    for (size_t j = 0; j < rcpsp.capacities.size(); j++) {
        const float usage = static_cast<float>(duration * requests[j]) /
                            static_cast<float>(rcpsp.capacities[j] * ub);
        max_res = std::max(max_res, usage);
        avg_res += usage;
    }
    avg_res = avg_res / static_cast<float>(rcpsp.capacities.size());

    return std::make_pair(max_res, avg_res);
}

std::pair<float, float> calc_single_usage(const RCPSP& rcpsp, const int i, const int ub) {
    return calc_usage(rcpsp, rcpsp.resource_requests[i], rcpsp.get_tt(i), ub);
}

std::pair<float, float> calc_pair_usage(const RCPSP& rcpsp, const std::vector<int>& starts, const int i, const int j, const int ub) {
    // Window spanning both tasks in the current schedule (includes any gap between them)
    int duration = std::max(starts[i] + rcpsp.get_tt(i), starts[j] + rcpsp.get_tt(j)) - std::min(starts[i], starts[j]);
    std::vector<int> result(rcpsp.resource_requests[i].size());

    std::transform(rcpsp.resource_requests[i].begin(), rcpsp.resource_requests[i].end(),
                   rcpsp.resource_requests[j].begin(), result.begin(), std::plus<>());
    return calc_usage(rcpsp, result, duration, ub);
}

float pct_compatible(const RCPSP& rcpsp, const int i) {
    //Counts how many other tasks the task is compatible with
    float compats = 0;
    for (int j = 0; j < rcpsp.N; j++) {
        if (rcpsp.is_pred(i, j) || rcpsp.is_pred(j, i) || rcpsp.incompat[i * rcpsp.N + j] > 1.0 || i ==j) {
            continue;
        }
        compats += 1.0;
    }
    return compats / static_cast<float>(rcpsp.N);
}

// Slack of a task against the critical path length:
//     slack_i = cp_len - (head_i + dur_i + tail_i)
// heads = earliest start, tails exclude the task's own duration.
// 0 for critical tasks, larger = more freedom.
double task_slack(const RCPSP& rcpsp, const std::vector<int>& heads, const std::vector<int>& tails,
                  const int i, const double cp_len) {
    return cp_len - static_cast<double>(heads[i] + rcpsp.get_tt(i) + tails[i]);
}

// Capacity-normalized dot product of two tasks' resource vectors:
//     sum_k (r_ik / cap_k) * (r_jk / cap_k)
double normalized_resource_dot(const RCPSP& rcpsp, const int i, const int j) {
    double dot = 0.0;
    for (size_t k = 0; k < rcpsp.capacities.size(); ++k) {
        const double cap = static_cast<double>(rcpsp.capacities[k]);
        dot += (rcpsp.resource_requests[i][k] / cap) * (rcpsp.resource_requests[j][k] / cap);
    }
    return dot;
}


// ---------------------------------------------------------------------------
std::pair<std::vector<std::string>, py::array_t<double>> fast_edge_stats(const RCPSP& rcpsp,
                                                                         const std::vector<std::vector<int>>& valid_edges,
                                                                         const std::vector<double>& pw,
                                                                         const std::vector<double>& rpw,
                                                                         int ub,
                                                                         int lb,
                                                                         const CriticalPathInfo& cp,
                                                                         const Schedule& sched)
{
    const int n_tasks = static_cast<int>(rcpsp.N);
    const double N = n_tasks;

    // ---- Graph-level stats + per-task stats ----
    double max_duration = 0.0;
    double min_duration = std::numeric_limits<int>::max();
    long long total_predecessors = 0, total_dir_pred = 0;
    int n_no_predecessors = 0, n_no_successors = 0;
    std::vector<double> slack_div_lb(n_tasks, 0.0);
    std::vector<float> avg_utilizations(n_tasks, 0.0f);
    std::vector<float> max_utilizations(n_tasks, 0.0f);
    std::vector<float> pct_compat(n_tasks, 0.0f);

    for (int task = 0; task < n_tasks; ++task) {
        // calc_usage returns {max, avg} -- keep this order!
        auto [max_utilization, avg_utilization] = calc_single_usage(rcpsp, task, ub);
        slack_div_lb[task] = task_slack(rcpsp, cp.heads, cp.tails, task, cp.f_len) / static_cast<double>(lb);
        avg_utilizations[task] = avg_utilization;
        max_utilizations[task] = max_utilization;
        pct_compat[task]       = pct_compatible(rcpsp, task);

        const double t_time = rcpsp.task_time[task];
        //Only factor in non-source or sink nodes
        if (t_time > 0) {
            max_duration = std::max(max_duration, t_time);
            min_duration = std::min(min_duration, t_time);
        }


        const size_t n_pred = rcpsp.pred[task].size();
        total_predecessors += n_pred;
        total_dir_pred     += rcpsp.dir_pred[task].size();
        if (n_pred == 0)                 ++n_no_predecessors;
        if (rcpsp.suc[task].size() == 0) ++n_no_successors;
    }
    const double OS  = 2.0 * total_predecessors / (N * (N - 1.0));
    const double AIP = total_dir_pred / N;

    const double dod_den = total_dir_pred + n_no_predecessors - 1.0;
    const double DOD = (dod_den == 0.0) ? 0.0
                     : 1.0 - (total_dir_pred + n_no_predecessors - N) / dod_den;

    const double doc_den = total_dir_pred + n_no_successors - 1.0;
    const double DOC = (doc_den == 0.0) ? 0.0
                     : 1.0 - (total_dir_pred + n_no_successors - N) / doc_den;

    const std::pair<double, double> rs = resource_strength(rcpsp, cp.heads);
    const double rs_mean       = rs.first;
    const double rs_min        = rs.second;
    const double rf            = resource_factor(rcpsp);
    const double res_lb_div_cp = static_cast<double>(capacity_bound(rcpsp)) / (cp.f_len + 0.00001);
    const double gap         = (static_cast<double>(ub) - cp.f_len) / (cp.f_len + 0.00001);
    const double max_dur     = max_duration;
    const double min_dur     = min_duration;
    const double max_div_min = max_duration / (min_duration + 0.001);

    // ---- The one place where features are defined ----
    // Each put("name", value) call supplies a feature's name and value together.
    // `put` is a callback: in the first pass it records names, in the second it
    // writes values into the matrix. Same code runs both times, so they match.
    auto fill_row = [&](const int par, const int chi, auto&& put) {
        const double par_n_anc = rcpsp.pred[par].size();
        const double par_n_des = rcpsp.suc[par].size();
        const double chi_n_anc = rcpsp.pred[chi].size();
        const double chi_n_des = rcpsp.suc[chi].size();
        const double par_t_time = rcpsp.task_time[par];
        const double chi_t_time = rcpsp.task_time[chi];
        const int par_out = static_cast<int>(rcpsp.dir_suc[par].size());
        const int par_in  = static_cast<int>(rcpsp.dir_pred[par].size());
        const int chi_out = static_cast<int>(rcpsp.dir_suc[chi].size());
        const int chi_in  = static_cast<int>(rcpsp.dir_pred[chi].size());
        const float incompatible = rcpsp.incompat[par * n_tasks + chi];
        const auto [pair_max_util, pair_avg_util] = calc_pair_usage(rcpsp, sched.starts, par, chi, ub);

        put("par_pw_child_rpw_div_lb", (pw[par] + rpw[chi]) / lb);
        put("par_rpw_child_div_lb",    (rpw[par] + pw[chi]) / lb);
        put("par_t_chi_h_div_lb",      (cp.heads[chi] + cp.tails[par]) / static_cast<float>(lb));
        put("chi_t_par_h_div_lb",      (cp.heads[par] + cp.tails[chi]) / static_cast<float>(lb));
        put("pop_linkage",             (par_n_anc + chi_n_des) / N);
        put("solution_distance",       static_cast<float>(std::abs(sched.starts[par] - sched.starts[chi])) / static_cast<float>(ub));

        put("par_n_dir_sucs",          par_out);
        put("par_n_dir_preds",         par_in);
        put("par_degree",              par_out + par_in);
        put("par_share_descendants",   par_n_des / N);
        put("par_share_ancestors",     par_n_anc / N);
        put("par_max_utilization",     max_utilizations[par]);
        put("par_avg_utilization",     avg_utilizations[par]);
        put("par_pct_compatible",      pct_compat[par]);

        put("chi_n_dir_sucs",          chi_out);
        put("chi_n_dir_preds",         chi_in);
        put("chi_degree",              chi_out + chi_in);
        put("chi_share_descendants",   chi_n_des / N);
        put("chi_share_ancestors",     chi_n_anc / N);
        put("chi_max_utilization",     max_utilizations[chi]);
        put("chi_avg_utilization",     avg_utilizations[chi]);
        put("chi_pct_compatible",      pct_compat[chi]);

        put("max_dur",                 max_dur);
        put("min_dur",                 min_dur);
        put("max_div_min_dur",         max_div_min);
        put("OS",                      OS);
        put("AIP",                     AIP);
        put("DOD",                     DOD);
        put("DOC",                     DOC);
        put("gap",                     gap);

        put("par_slack_div_lb",        slack_div_lb[par]);
        put("chi_slack_div_lb",        slack_div_lb[chi]);
        put("resource_dot_normalized", normalized_resource_dot(rcpsp, par, chi));

        put("resource_strength_mean",  rs_mean);
        put("resource_strength_min",   rs_min);
        put("resource_factor",         rf);
        put("res_lb_div_cp",           res_lb_div_cp);

        put("par_t_time",              par_t_time);
        put("chi_t_time",              chi_t_time);
        put("sum_t_time",              par_t_time + chi_t_time);


        put("pair_max_utilization",    pair_max_util);
        put("pair_avg_utilization",    pair_avg_util);
        put("incompatible",            incompatible);

        put("parent",                  par);
        put("child",                   chi);
    };

    // ---- Pass 1: collect the names (dummy edge 0->0, values are discarded) ----
    std::vector<std::string> names;
    fill_row(0, 0, [&](const char* name, double /*value*/) { names.emplace_back(name); });

    const size_t n_cols  = names.size();
    const size_t n_edges = valid_edges.size();

    py::array_t<double> features({n_edges, n_cols});
    auto X = features.mutable_unchecked<2>();

    // ---- Pass 2: write the values for every real edge ----
    for (size_t i = 0; i < n_edges; ++i) {
        size_t col = 0;
        fill_row(valid_edges[i][0], valid_edges[i][1],
                 [&](const char* /*name*/, double value) { X(i, col++) = value; });
    }

    return {std::move(names), std::move(features)};
}