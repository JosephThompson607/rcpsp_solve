//
// Created by Joseph Thompson on 2026-12-14.
//

#include "regret_sampling.h"

#include <cassert>
#include <iostream>
#include <random>
#include "lbs.h"
#include "priority_rankings.h"
#include "ForwardBackward.h"
#include "optional"
#include <algorithm>

RSSerial::RSSerial(RCPSP instance, const std::string& run_type, std::optional<int> seed)
    : SerialSGS(std::move(instance), run_type),
      rng_(seed.has_value() ? static_cast<std::mt19937::result_type>(*seed)
                            : std::random_device{}()) {
}


std::vector<int> RSSerial::weights_to_prob(std::vector<int> weights) {
    int min_val = *std::min_element(weights.begin(), weights.end());
    for (int i = 0; i < weights.size(); i++) {
        int r = weights[i]-min_val+1;
        weights[i] = (r*r);
    }
    return weights;
}

void RSSerial::rs_setup(const std::vector<int> & task_weights) {
    const auto n = static_cast<std::size_t>(inst_.N);
    ranking_ = task_weights;
    //weights_to_prob(ranking_);
    hoff_code_.resize(inst_.N);
    elig_ = {};
    elig_weights ={};
    for (int i = 0; i < inst_.N; i++) {
        hoff_code_[i] = static_cast<int>(inst_.dir_pred[i].size());
        if (hoff_code_[i] == 0) {
            elig_.push_back(i);
            elig_weights.push_back(ranking_[i]);
        };
    }
}

void RSSerial::release_successors(const int task) {
    //Updates the hoffman code of succesors and adds them to the eligible list if they can be release
    for (const int j : inst_.dir_suc[task]) {
        hoff_code_[j] -= 1;
        if (hoff_code_[j] == 0) {
            elig_.push_back(j);
            elig_weights.push_back(ranking_[j]);
        }
    }

}

void RSSerial::remove_eligible(int idx) {
    const int last = static_cast<int>(elig_.size()) - 1;

    if (idx != last) {
        std::swap(elig_[idx], elig_[last]);
        std::swap(elig_weights[idx], elig_weights[last]);
    }

    elig_.pop_back();
    elig_weights.pop_back();
}


int RSSerial::rs_selection() {
    //Schedule tasks with regret based sampling
    assert(!elig_.empty());
    assert(elig_.size() == elig_weights.size());
    std::vector<int> tmp = weights_to_prob(elig_weights);
    std::discrete_distribution<> dist(tmp.begin(), tmp.end());

    const int idx = static_cast<int>(dist(rng_));
    const int task = elig_[idx];

    // Remove selected task
    remove_eligible(idx);

    // Release successors
    release_successors(task);
    return task;

}



Schedule RSSerial::run(const std::vector<int> &task_weights) {
    //Sort by availability and number of tasks
    const auto n = static_cast<std::size_t>(inst_.N);
    if (inst_.task_time.size() != n || inst_.resource_requests.size() != n ||task_weights.size() != n)
        throw std::invalid_argument("instance / priority sizes do not match `N`");

    //Populate availale tasks and hoffman code
    rs_setup(task_weights);
    heads_.assign(n, 0);
    starts_.assign(n, 0);

    std::vector<SEvent> el;
    el.reserve(2 * n + 2);
    el.emplace_back(0, std::set<int>{}, std::set<int>{}, inst_.capacities);

    int makespan = 0;
    int n_schedule =0;
    while (n_schedule< n) {
        const int task = rs_selection();
        schedule_task(makespan, el, task);
        n_schedule++;
    }
    return Schedule{.makespan = makespan, .starts = starts_,.nb_generated=1,.n_scheduled =n_schedule, .events=el };
}

bool check_optimal(const  CriticalPathInfo & cp,const Schedule & schedule ) {
    if (cp.f_len == schedule.makespan) {
        return true;
    }
    return false;
}

bool acceptance (const CriticalPathInfo & cp, Schedule & best, const Schedule & sched, bool& didnt_improve, int & nb_generated ) {
    //Updates best and didnt improve if the best schedule was changed. Return true if it is optimal
    if (sched.makespan < best.makespan) {
        best = sched;
        didnt_improve = false;
        best.lb = cp.f_len;
        best.method = "regret_sampling";

    }
    nb_generated += sched.nb_generated;
    return check_optimal(cp, best);

}

Schedule regret_samp_heur(const RCPSP &instance, std::optional<int> seed) {
    RSSerial heur = RSSerial(instance, "regret_battery", seed);
    Schedule best = heur.run(great_pw_weight(instance));
    int no_improve = 0;
    CriticalPathInfo cp = critical_path_info(instance, best.makespan, false);
    if (check_optimal(cp, best)) {
        best.method = "regret_sampling";
        best.lb = cp.f_len;
        return best;
    }
    ForwardBackward fb = ForwardBackward(instance);
    int nb_gen = 1; //Tracks the number of generated schedules
    while (no_improve < 2) {
        bool didnt_improve = true;
        //LFT
        Schedule sched = heur.run(lft_weight(instance, cp));
        if (acceptance(cp, best, sched, didnt_improve, nb_gen)) { return best; }
        //LST
        sched = heur.run(lst_weight(instance, cp));
        if (acceptance(cp, best, sched, didnt_improve, nb_gen)) { return best; }
        //Minimum slack
        sched = heur.run(min_slack_weight(instance, cp));
        if (acceptance(cp, best, sched, didnt_improve, nb_gen)) { return best; }
        //Most total successors
        sched = heur.run(n_suc_weight(instance));
        if (acceptance(cp, best, sched, didnt_improve, nb_gen)) { return best; }
        //Minumum duration
        sched = heur.run(small_ttime_weight(instance));
        if (acceptance(cp, best, sched, didnt_improve, nb_gen)) { return best; }
        //Greatest positional weight
        sched = heur.run(great_pw_weight(instance));
        if (acceptance(cp, best, sched, didnt_improve, nb_gen)) { return best; }
        //Forward backward
        sched = fb.run(fb.derive_ranking_forwards(best));
        if (acceptance(cp, best, sched, didnt_improve, nb_gen)) { return best; }

        if (didnt_improve){no_improve++;}
        else { // Updates critical paths info if the schedule is improved
            no_improve = 0;
            cp = critical_path_info(instance, best.makespan, false);
        }

    }
    best.nb_generated = nb_gen;
    return best;

}