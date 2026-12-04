//
// Created by Joseph Thompson on 2026-11-20.
//

#include "SerialSGS.h"
// serial_sgs.cpp -- implementation of the serial schedule generation scheme (RCPSP), C++20


#include <algorithm>
#include <cassert>
#include <iostream>
#include <numeric>
#include <ranges>
#include <stdexcept>
#include <string>
#include <utility>
#include "lbs.h"
#include <cmath>



std::vector<int> subtract(std::span<const int> a, std::span<const int> b) {
    std::vector<int> out(a.size());
    for (std::size_t i = 0; i < a.size(); ++i) out[i] = a[i] - b[i];
    return out;
}

bool fits(std::span<const int> caps, std::span<const int> request) {
    return std::ranges::all_of(std::views::iota(std::size_t{0}, caps.size()),
                               [&](std::size_t i) { return caps[i] >= request[i]; });
}



std::ostream& operator<<(std::ostream& os, const SEvent& e) {
    auto print_set = [&os](const std::set<int>& s) {
        os << '{';
        bool first = true;
        for (int x : s) { os << (first ? "" : ", ") << x; first = false; }
        os << '}';
    };
    os << "time: " << e.start << ", starting tasks: ";
    print_set(e.act_start);
    os << ", ending tasks: ";
    print_set(e.act_end);
    os << ", capacities: [";
    for (std::size_t i = 0; i < e.caps.size(); ++i) os << (i ? ", " : "") << e.caps[i];
    os << ']';
    return os;
}



SerialSGS::SerialSGS(RCPSP  instance, const std::string& run_type )
    : inst_(std::move(instance)), run_type_(run_type) {


}

void SerialSGS::reverse() {
  inst_ =  reverse_problem(inst_);
}


int SerialSGS::dur(int t) const { return inst_.task_time[idx(t)]; }

std::span<const int> SerialSGS::req(int t) const { return inst_.resource_requests[idx(t)]; }

// Updates the minimum start time of all successors.
void SerialSGS::update_heads(int t, int finish_time) {
    for (int s : inst_.suc[idx(t)]) heads_[idx(s)] = std::max(heads_[idx(s)], finish_time);
}

// Returns the inclusive index range [first, last] of the (contiguous) events the
// task occupies. The last event is treated as extending to infinity.
std::pair<std::size_t, std::size_t> SerialSGS::find_interval(int t, const std::vector<SEvent>& el, int d) const {
    const std::span<const int> r = req(t);
    bool open = false;
    std::size_t first = 0;
    for (std::size_t i = 0; i < el.size(); ++i) {
        const SEvent& f = el[i];
        if (f.start < heads_[idx(t)]) continue;
        if (fits(f.caps, r)) {
            if (!open) { first = i; open = true; }
            const bool has_next = i + 1 < el.size();
            if (!has_next || el[i + 1].start - el[first].start >= d) return {first, i};
        } else {
            open = false;
        }
    }
    throw std::runtime_error("task " + std::to_string(t) + " can never fit");
}

void SerialSGS::schedule_task(int &makespan, std::vector<SEvent> &el, const int task) {
    //Adds task to event list
    const int d = dur(task);
    // Zero-duration (dummy) tasks: no interval, no event, no capacity use.
    if (d == 0) {
        const int start = heads_[idx(task)];
        starts_[idx(task)] = start;
        update_heads(task, start);
        makespan = std::max(makespan, start);
        return;
    }
    const auto [first, last] = find_interval(task, el, d); // inclusive event indices
    const int start = el[first].start;
    const int finish = start + d;
    starts_[idx(task)] = start;
    el[first].act_start.insert(task);
    update_heads(task, finish);
    makespan = std::max(makespan, finish);
    const std::size_t nxt = last + 1; // first event at/after the task's end (may not exist)
    if (nxt >= el.size() || el[nxt].start > finish) {
        // Task ends strictly inside the last window event's interval: split it.
        // The new event restores the capacities from *before* this task's request is
        // subtracted. It belongs exactly at index `nxt` to keep `el` sorted.
        assert(el[last].start < finish);
        SEvent ev(finish, std::set<int>{}, std::set<int>{task}, el[last].caps);
        el.insert(el.begin() + static_cast<std::ptrdiff_t>(nxt), std::move(ev));
    } else { // el[nxt].start == finish
        el[nxt].act_end.insert(task);
    }

    //Update resources
    const std::span<const int> r = req(task); //Get the resource requests of r
    for (std::size_t i = first; i <= last; ++i)
        for (std::size_t k = 0; k < r.size(); ++k) {
            el[i].caps[k] -= r[k];
            assert(el[i].caps[k] >= 0);
        }
}

//Sorts by number of predecessors and successors first, then assigns. Avoids searching the priority
//ranking each time, but does not change based on what was already assigned
Schedule SerialSGS::run_basic(const std::vector<int> &task_priorities) {
    //Sort by availability and number of tasks
    const auto n = static_cast<std::size_t>(inst_.N);
    if (inst_.task_time.size() != n || inst_.resource_requests.size() != n ||task_priorities.size() != n)
        throw std::invalid_argument("instance / priority sizes do not match `N`");
    if (n == 0) return Schedule{.makespan = 0, .starts = {}};//handle empty instances
    //hoff code must factor in all descendants because there is only 1 sort
    hoff_code_.resize(inst_.N);
    for (std::size_t i = 0; i < inst_.N; i++) {
        hoff_code_[i] = inst_.pred[i].size();
    }
    elig_.resize(n);
    std::iota(elig_.begin(), elig_.end(), 0);
    // Sort by (predecessor count, priority); stable like Python's list.sort.
    std::ranges::stable_sort(elig_, [&](int a, int b) {
        if (hoff_code_[idx(a)] != hoff_code_[idx(b)]) return hoff_code_[idx(a)] < hoff_code_[idx(b)];
        return task_priorities[idx(a)] < task_priorities[idx(b)];
    });
    heads_.assign(n, 0);
    starts_.assign(n, 0);

    // Deal with zero-duration tasks at the beginning.
    std::size_t start_idx = 0;
    int t1 = elig_[start_idx];
    std::set<int> start_set, no_durs;
    while (dur(t1) == 0) {
        start_set.insert(t1);
        no_durs.insert(t1);
        if (++start_idx >= elig_.size()) // everything is zero-duration
            return Schedule{.makespan = 0, .starts = starts_};
        t1 = elig_[start_idx];
    }
    start_set.insert(t1);
    starts_[idx(t1)] = 0;
    int makespan = dur(t1);
    update_heads(t1, dur(t1));

    // Event list, kept sorted by start time. Indices (not pointers) are used
    // because vector insertion invalidates iterators.
    std::vector<SEvent> el;
    el.reserve(2 * n + 2);
    el.emplace_back(0, start_set, no_durs, subtract(inst_.capacities, req(t1)));
    el.emplace_back(dur(t1), std::set<int>{}, std::set<int>{t1}, inst_.capacities);

    for (std::size_t t_idx = start_idx + 1; t_idx < elig_.size(); ++t_idx) {
        const int task = elig_[t_idx];
        schedule_task(makespan, el, task);

    }
    return Schedule{.makespan = makespan, .starts = starts_};
}

Schedule SerialSGS::run(const std::vector<int> &task_priorities) {
    if (run_type_ == "basic") return run_basic(task_priorities);
    if (run_type_== "update") return run_reactive(task_priorities);
    throw std::invalid_argument("run type not recognized");
}

void SerialSGS::mark_task_assigned(const int task, std::vector<int>& elig, const bool remove_old) {
    if (remove_old) {
        auto it = std::find(elig.begin(), elig.end(), task);
        if (it != elig.end()) {
            *it = elig.back();
            elig.pop_back();
        }
    }
    hoff_code_[task] = -1;
}
void SerialSGS::add_new_available( const int task, std::vector<int> &eligible_tasks) {
        for (const int j : inst_.dir_suc[task]) {
            hoff_code_[j] --;
            if (hoff_code_[j] == 0) {
                eligible_tasks.push_back(j);
            }
        }

}

void SerialSGS::pq_setup(const std::vector<int> & task_priorities) {
    const auto n = static_cast<std::size_t>(inst_.N);
    ranking_ = task_priorities;
    order_.resize(n);                      // order[rank] = task
    for (int t = 0; t < n; ++t) order_[ranking_[t]] = t;
    hoff_code_.resize(inst_.N);
    pq = {}; //Stores available tasks by ranking
    for (int i = 0; i < inst_.N; i++) {
        hoff_code_[i] = static_cast<int>(inst_.dir_pred[i].size());
        if (hoff_code_[i] == 0) pq.push(ranking_[i]);
    }
}

void SerialSGS::release_successors(const int task) {
    //Updates the hoffman code of succesors and adds them to the q if they can be release
    for (const int j : inst_.dir_suc[task]) {
        hoff_code_[j] -= 1;
        if (hoff_code_[j] == 0) pq.push(ranking_[j]);
    }

}

int SerialSGS::pq_selection() {
    //Schedule first available task
    const int task = order_[pq.top()];
    //remove it from eligible tasks
    pq.pop();
    //update and add successors
    release_successors(task);
    return task;

}


Schedule SerialSGS::run_reactive(const std::vector<int> &task_priorities) {
    //Sort by availability and number of tasks
    const auto n = static_cast<std::size_t>(inst_.N);
    if (inst_.task_time.size() != n || inst_.resource_requests.size() != n ||task_priorities.size() != n)
        throw std::invalid_argument("instance / priority sizes do not match `N`");

    //Populate availale tasks and hoffman code
    pq_setup(task_priorities);
    heads_.assign(n, 0);
    starts_.assign(n, 0);

    std::vector<SEvent> el;
    el.reserve(2 * n + 2);
    el.emplace_back(0, std::set<int>{}, std::set<int>{}, inst_.capacities);

    int makespan = 0;
    int n_schedule =0;
    while (n_schedule< n) {
        const int task = pq_selection();
        schedule_task(makespan, el, task);
        n_schedule++;
    }
    return Schedule{.makespan = makespan, .starts = starts_,.n_scheduled =  n_schedule, .events=el };
}

// Schedule SerialSGS::repair_setup(const std::vector<int> &task_priorities, std::vector<int> starts) {
//
//     //Populate availale tasks and hoffman code
//     pq_setup(task_priorities);
//     heads_.assign(inst_.N, 0);
//     starts_.assign(inst_.N, 0);
//
//     std::vector<SEvent> el;
//     el.reserve(2 * inst_.N + 2);
//     el.emplace_back(0, std::set<int>{}, std::set<int>{}, inst_.capacities);
//     return el;
//
// }
// Sets up priority queue for partial solution
void SerialSGS::pq_partial_setup(const std::vector<int> & task_priorities , const std::vector<int> & assigned) {
    const auto n = static_cast<std::size_t>(inst_.N);
    ranking_ = task_priorities;
    order_.resize(n);                      // order[rank] = task
    for (int t = 0; t < n; ++t) order_[ranking_[t]] = t;
    hoff_code_.resize(inst_.N);
    pq = {}; //Stores available tasks by ranking
    for (int i = 0; i < inst_.N; i++) {
        int unassigned = 0;
        for (const int pred:inst_.pred[i]) { //Counts the number of tasks that aren't already assigned
            if (!assigned[pred]) unassigned++;
        }
        hoff_code_[i] = unassigned; //Hoff code is number of unassigned tasks
        if (hoff_code_[i] == 0) pq.push(ranking_[i]);
    }
}

void process_schedule(Schedule & sc, const std::vector<int> & assigned) {

}
Schedule SerialSGS::run_repair(const std::vector<int> &task_priorities, Schedule& sc, const std::vector<int> &assigned) {
    //Sort by availability and number of tasks
    const auto n = static_cast<std::size_t>(inst_.N);
    if (inst_.task_time.size() != n || inst_.resource_requests.size() != n ||task_priorities.size() != n ||sc.starts.size() != n)
        throw std::invalid_argument("instance / priority sizes do not match `N`");
    int n_schedule = sc.n_scheduled;
    pq_partial_setup(task_priorities, assigned);
    while (n_schedule< n) {
        const int task = pq_selection();
        schedule_task(sc.makespan, sc.events, task);
        n_schedule++;
    }
    return sc;
}








