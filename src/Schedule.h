//
// Created by Joseph Thompson on 2026-11-22.
//

#ifndef SCHEDULE_H
#define SCHEDULE_H
#include <vector>

#include "RCPSP.h"


struct Schedule {
    int makespan = 0;
    std::vector<int> starts; // starts[task]
    int lb = 0;
    std::string lb_source = "critical_path";
    std::chrono::milliseconds elapsed_ms{0};

    std::string method = "unspecified";

    void print(bool show_starts = false) const;
};


[[nodiscard]] bool validate_schedule(const RCPSP& p, const Schedule& s);


#endif //SCHEDULE_H
