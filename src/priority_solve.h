//
// Created by Joseph Thompson on 2026-11-22.
//

#ifndef PRIORITY_SOLVE_H
#define PRIORITY_SOLVE_H
#include <algorithm>
#include "RCPSP.h"
#include "priority_rankings.h"
#include "SerialSGS.h"
#include <optional>

std::vector< Schedule> generate_priority_ranking_solutions(const RCPSP &rcpsp, int n_random, std::optional<unsigned int> seed, std::optional<double> time_limit = std::nullopt);
Schedule generate_random_solution(const RCPSP& rcpsp, std::mt19937& rng,int lb, int number) ;
#endif //PRIORITY_SOLVE_H
