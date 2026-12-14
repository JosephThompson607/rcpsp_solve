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