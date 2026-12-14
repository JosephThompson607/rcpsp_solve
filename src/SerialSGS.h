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
#include <string>









std::ostream& operator<<(std::ostream& os, const SEvent& e);

class SerialSGS {
public:
    // task_priorities[t]: lower value = scheduled earlier among tasks with the same
    // number of (transitive) predecessors. Throws std::invalid_argument on size mismatch.
    explicit SerialSGS (RCPSP  instance, const std::string& run_type = "update");
    void reverse();

    [[nodiscard]] const std::vector<int>& hoff_code() const { return hoff_code_; }

    // Throws std::runtime_error if a task can never fit within the capacities.
    [[nodiscard]] Schedule run(const std::vector<int> &task_priorities);

    void mark_task_assigned(int task, std::vector<int> &elig, bool remove_old);

    void add_new_available(int task, std::vector<int> &eligible_tasks);

    int pq_selection();

    void update_eligible(int task);

    void pq_setup(const std::vector<int>& task_priorities);

    void release_successors(int task);

    Schedule repair_setup(const std::vector<int> &task_priorities, std::vector<int> starts) ;

    [[nodiscard]] Schedule run_reactive(const std::vector<int> &task_priorities);
    Schedule run_repair(const std::vector<int> &task_priorities, Schedule &sc, const std::vector<int> &assigned);
    void pq_partial_setup(const std::vector<int> & task_priorities , const std::vector<int> & assigned);
protected:
    RCPSP inst_;
    std::string run_type_;
    std::vector<int> hoff_code_;


    std::vector<int> heads_;  // earliest allowed start from precedence
    std::vector<int> starts_;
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
