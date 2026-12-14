//
// Created by Joseph Thompson on 2026-11-22.
//

#ifndef SCHEDULE_H
#define SCHEDULE_H
#include <set>
#include <vector>
#include <string>
#include <chrono>
#include "RCPSP.h"

// Event for scheduling. `start` is the time of the event, `act_start` are the
// activities starting at that time, `act_end` the activities ending at that time,
// and `caps` the resource capacities available from this event until the next one.
struct SEvent {
    int start;
    std::set<int> act_start;
    std::set<int> act_end;
    std::vector<int> caps;
    SEvent(int time, std::set<int> a_start, std::set<int> a_end, std::vector<int> c)
        : start(time), act_start(std::move(a_start)), act_end(std::move(a_end)), caps(std::move(c)) {}
};

struct Schedule {
    int makespan = 0;
    std::vector<int> starts; // starts[task]
    int lb = 0;
    int nb_generated = 0; //Total schedules generated
    int n_scheduled = 0; //Tasks generated
    std::vector<SEvent> events;
    // std::vector<SEvent> events;
    std::string lb_source = "critical_path";
    std::chrono::milliseconds elapsed_ms{0};

    std::string method = "unspecified";

    void print(bool show_starts = false) const;
};


[[nodiscard]] bool validate_schedule(const RCPSP& p, const Schedule& s);

Schedule reverse_schedule(const RCPSP& original, const Schedule& rev);
#endif //SCHEDULE_H
