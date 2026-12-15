//
// Created by Joseph Thompson on 2026-11-27.
//

#include "ForwardBackward.h"

#include <cassert>
#include <numeric>
#include <utility>
#include "SerialSGS.h"
#include "RCPSP.h"
#include <algorithm>
#include <unordered_set>

ForwardBackward::ForwardBackward(RCPSP instance, std::string run_type): inst_(std::move(instance)), run_type_(std::move(run_type)), N_(instance.N) {
    rev_inst_  = reverse_problem(inst_);
    debug_validate(inst_); //Only for debug builds, check instance
}

std::vector<int> ForwardBackward::derive_ranking_forwards(const Schedule &schedule) const {

    std::vector<int> order(N_);
    std::iota(order.begin(), order.end(), 0);
    std::ranges::stable_sort(order, [&](int a, int b) {
        return schedule.starts[a]  < schedule.starts[b];          // earliest start first
    });
    std::vector<int> ranking(N_);
    for (int pos = 0; pos < N_; ++pos) ranking[order[pos]] = pos;
    return ranking;
}


std::vector<int> ForwardBackward::derive_ranking_backwards(const Schedule &schedule) const {

    std::vector<int> order(N_);
    std::iota(order.begin(), order.end(), 0);
    std::ranges::stable_sort(order, [&](int a, int b) {
        return schedule.starts[a] + inst_.task_time[a]> schedule.starts[b] + inst_.task_time[b];          // latest finisher first
    });
    std::vector<int> ranking(N_);
    for (int pos = 0; pos < N_; ++pos) ranking[order[pos]] = pos;
    return ranking;
}

Schedule ForwardBackward::run(const std::vector<int>& ranking) {
    SerialSGS fwd(inst_, run_type_);
    SerialSGS bwd(rev_inst_, run_type_);

    Schedule best = fwd.run(ranking);
    Schedule next = best;
    int n_sched = 1;
    while (true) {
        Schedule back = bwd.run(derive_ranking_backwards(next));
        Schedule rev  = reverse_schedule(inst_, back);
        n_sched++;
        assert(rev.makespan <= best.makespan);       // paper's guarantee
        if (rev.makespan >= best.makespan) break;    // no decrease: stop

        next = fwd.run(derive_ranking_backwards(back));   // start times of rev as priorities
        n_sched++;
        assert(next.makespan <= rev.makespan);
        best = (next.makespan <= rev.makespan) ? next : rev; //Forward generated schedule has the events
    }
    best.nb_generated = n_sched;
    best.method = "ForwardBackward";
    #ifndef NDEBUG
        bool validated = validate_schedule(inst_, best);   // throws std::invalid_argument on error; warnings are ignored
        assert(validated);
    #endif

    return best;
}

std::pair<int,int> ForwardBackward::process_window(const std::vector<int> & start_times, const std::unordered_set<int>& parents, const std::unordered_set<int>& children) {
    //FInds the leftmost station
    int left_time = std::numeric_limits<int>::max();
    int right_time = 0;

    for (const int par : parents) {
        left_time = std::min(left_time, start_times[par]);
    }
    for (const int child : children) {
        right_time = std::max(right_time, start_times[child]);
    }
    if (left_time > right_time) {
        std::swap(left_time, right_time);
        // throw std::invalid_argument("Left time is greater than right time");
    }
    if (left_time == right_time) {
        //In degenerate case, re-solve from station 1
        if (left_time > 0) {
            left_time -= 1;
        }
        else {
            right_time += 1;
        }
    }
    assert(left_time < right_time);
    assert( left_time >= 0);
    assert(right_time >= 0);
    return std::make_pair(left_time, right_time);
}


std::pair<int, int> ForwardBackward::get_t_bounds(const std::vector<std::pair<int,int>> &added_edges, const std::vector<int>&start_times, const std::string& how) {
    std::unordered_set<int> parents;
    std::unordered_set<int> children;
    for (const auto& inner : added_edges) {
        parents.insert(inner.first);
        children.insert(inner.second);
    }
    int left_time = 0;
    int right_time = *std::max_element(start_times.begin(), start_times.end());
    std::pair<int,int> s_bounds = process_window(start_times, parents, children);

    if (how=="right") {    //Repair everything after the first encountered moved task
        left_time = s_bounds.first;
    }
    else if (how=="left") {    //Repair everything up to the last encountered moved task
        right_time = s_bounds.second;
    }
    else if (how=="center") { //Make the solution feasible
        left_time = s_bounds.first;
        right_time = s_bounds.second;

    }
    else {
        throw std::invalid_argument("Unrecognized repair method");
    }
    return std::make_pair(left_time, right_time);
}
std::vector<int> tasks_by_start(const std::vector<int>& starts) {
    std::vector<int> order(starts.size());
    std::iota(order.begin(), order.end(), 0);          // 0, 1, 2, ..., N-1
    std::stable_sort(order.begin(), order.end(),
                     [&](int a, int b) { return starts[a] < starts[b]; });
    return order;                                      // order[rank] = task
}

Schedule ForwardBackward::repair_run(const std::vector<int>& ranking,
                                     const std::vector<int>& starts,
                                     const std::vector<std::pair<int,int>>& added_edges,
                                     const std::string& how) {
    if (how == "full") return run(ranking);

    const auto [lo, hi] = get_t_bounds(added_edges, starts, how);
    const auto order = tasks_by_start(starts);
    const int n = static_cast<int>(order.size());

    std::vector<int> new_ranking(n);
    std::vector<int> window_tasks, window_positions;
    for (int pos = 0; pos < n; ++pos) {
        const int t = order[pos];
        if (starts[t] >= lo && starts[t] <= hi) {       // inclusive on both ends
            window_tasks.push_back(t);
            window_positions.push_back(pos);
        } else {
            new_ranking[t] = pos;                       // keep old position
        }
    }
    // re-sequence window tasks by the new priority, reusing the same slots
    std::stable_sort(window_tasks.begin(), window_tasks.end(),
                     [&](int a, int b) { return ranking[a] < ranking[b]; });
    for (size_t k = 0; k < window_tasks.size(); ++k)
        new_ranking[window_tasks[k]] = window_positions[k];

    Schedule new_sched = run(new_ranking);
    #ifndef NDEBUG
        bool n_war = validate_schedule(inst_, new_sched);
    #endif
    return new_sched;
}