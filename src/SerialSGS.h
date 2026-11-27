//
// Created by Joseph Thompson on 2026-11-20.
//

#ifndef SERIALSGS_H
#define SERIALSGS_H



#include <cstddef>
#include <iosfwd>
#include <queue>
#include <set>
#include <span>
#include <utility>
#include <vector>
#include "RCPSP.h"
#include "Schedule.h"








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

std::ostream& operator<<(std::ostream& os, const SEvent& e);

class SerialSGS {
public:
    // task_priorities[t]: lower value = scheduled earlier among tasks with the same
    // number of (transitive) predecessors. Throws std::invalid_argument on size mismatch.
    explicit SerialSGS (RCPSP  instance, const std::string& run_type = "basic", bool bidirectional=false);


    [[nodiscard]] const std::vector<int>& hoff_code() const { return hoff_code_; }

    // Throws std::runtime_error if a task can never fit within the capacities.
    [[nodiscard]] Schedule run(const std::vector<int> &task_priorities);

    void mark_task_assigned(int task, std::vector<int> &elig, bool remove_old);

    void add_new_available(int task, std::vector<int> &eligible_tasks);

    int select_task() const;

    void update_eligible(int task);

    void get_all_available(const std::vector<int>& task_priorities);

    void release_successors(int task);



    [[nodiscard]] Schedule run_reactive(const std::vector<int> &task_priorities);

private:
    RCPSP inst_;
    std::string run_type_;
    std::vector<int> hoff_code_;


    std::vector<int> heads_;  // earliest allowed start from precedence
    std::vector<int> starts_;
    bool bidirectional_;
    std::vector<int> elig_;
    std::priority_queue<int, std::vector<int>, std::greater<>> pq;
    std::vector<int> ranking_; //index: task value: ranking
    std::vector<int> order_; //index: ranking value: task

    int dur(int t) const;
    std::span<const int> req(int t) const;
    void update_heads(int t, int finish_time);
    std::pair<std::size_t, std::size_t> find_interval(int t, const std::vector<SEvent>& el, int d) const;

    void schedule_task(int &makespan, std::vector<SEvent> &el, int task);

    Schedule run_basic(const std::vector<int> &task_priorities);
};



#endif //SERIALSGS_H
