//
// Created by Joseph Thompson on 2026-11-27.
//

#ifndef FORWARDBACKWARD_H
#define FORWARDBACKWARD_H
#include <string>
#include <unordered_set>


#include "RCPSP.h"
#include "Schedule.h"

class ForwardBackward {
    public:
        explicit ForwardBackward (RCPSP  instance, std::string  run_type = "update");

        std::vector<int> derive_ranking_forwards(const Schedule &schedule) const;

        Schedule run(const std::vector<int>& ranking);

        static std::pair<int, int> process_window(const std::vector<int> &start_times, const std::unordered_set<int> &parents,
                                           const std::unordered_set<int> &children);

        static std::pair<int, int> get_t_bounds(const std::vector<std::pair<int, int>> &added_edges,
                                         const std::vector<int> &start_times, const std::string &how);

        Schedule repair_run(const std::vector<int> &ranking, const std::vector<int> &starts,
                            const std::vector<std::pair<int, int>> &added_edges, const std::string &how);

    private:
        RCPSP inst_;
        RCPSP rev_inst_;
        std::string run_type_;
        int N_;

        std::vector<int> derive_ranking_backwards(const Schedule &schedule) const;


};




#endif //FORWARDBACKWARD_H
