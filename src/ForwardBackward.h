//
// Created by Joseph Thompson on 2026-11-27.
//

#ifndef FORWARDBACKWARD_H
#define FORWARDBACKWARD_H
#include <string>


#include "RCPSP.h"
#include "Schedule.h"

class ForwardBackward {
    public:
        explicit ForwardBackward (RCPSP  instance, std::string  run_type = "update");

        std::vector<int> derive_ranking_forwards(const Schedule &schedule) const;

        Schedule run(const std::vector<int>& ranking);

    private:
        RCPSP inst_;
        RCPSP rev_inst_;
        std::string run_type_;
        int N_;

        std::vector<int> derive_ranking_backwards(const Schedule &schedule) const;


};




#endif //FORWARDBACKWARD_H
