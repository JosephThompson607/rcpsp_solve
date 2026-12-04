//
// Created by Joseph Thompson on 2026-11-22.
//

#include "priority_solve.h"
#include "./lbs.h"
#include <functional>
#include <random>

Schedule generate_random_solution(const RCPSP& rcpsp, std::mt19937& rng,int lb=0, int number= 0) {
    auto start_time = std::chrono::steady_clock::now();
    std::string random_name = "random_ranking_" + std::to_string(number + 1);
    std::vector<int> ranking = random_ranking(rcpsp, rng);
    auto prob = SerialSGS(rcpsp);
    auto solution = prob.run(ranking);
    solution.lb = lb;
    auto end_time = std::chrono::steady_clock::now();
    solution.elapsed_ms = std::chrono::duration_cast<std::chrono::milliseconds>(end_time - start_time);
    solution.method = random_name;
    return solution;
}
auto with_order = [](auto f, bool order) {
    return [f, order](const RCPSP& r) { return f(r, order); };
};
using CpRankFn = std::vector<int> (*)(const RCPSP&, const CriticalPathInfo&, bool);

auto with_order_cp = [](CpRankFn f, CriticalPathInfo cp, bool order) {
    return [f,cp,  order](const RCPSP& r) { return f(r,  cp, order); };
};

std::vector< Schedule> generate_priority_ranking_solutions(const RCPSP &rcpsp, const int n_random, std::optional<unsigned int> seed, std::optional<double> time_limit) {
    // Define ranking functions with their names
    double limit = time_limit.value_or(3600.0);

    auto priority_start = std::chrono::steady_clock::now();
    auto duration = std::chrono::duration<double>(limit);
    std::vector< Schedule> solutions;

    BasicBounds bound = compute_basic_lbs(rcpsp);
    CriticalPathInfo cp = bound.cp;
    int best_sol = 999999999;
    std::vector<std::pair<std::string, std::function<std::vector<int>(const RCPSP&)>>> ranking_functions = {
         {"task_number_ranking", task_number_ranking},
         {"inverse_task_number_ranking",  inverse_task_number_ranking},
         {"ascending_task_time_ranking", with_order(ascending_task_time_ranking, false)},
         {"descending_task_time_ranking", with_order(descending_task_time_ranking, false)},
         {"n_parents_ranking", with_order(n_parents_ranking, false)},
         {"n_children_ranking", with_order(n_children_ranking, false)},
            {"n_pred_ranking", with_order(n_pred_ranking, false)},
            {"n_suc_ranking", with_order(n_suc_ranking, false)},
         {"pw_ranking", with_order(pw_ranking, false)}
     };

    const std::vector<std::pair<std::string,std::function<std::vector<int>(const RCPSP&) >>> cp_functions = {
        {"lft", with_order_cp(lft_ranking, cp, false)},
        {"lst", with_order_cp(lst_ranking,  cp, false)},
        {"mslk", with_order_cp(mslk_ranking, cp, false)},
    };
    solutions.reserve(ranking_functions.size() + cp_functions.size()+n_random);


    // Generate named rankings with solutions
    for (const auto& [name, func] : ranking_functions) {
        //check for time limit
        double elapsed_total = std::chrono::duration<double>(
            std::chrono::steady_clock::now() - priority_start).count();
        if (elapsed_total >= limit) break;
        // Solve the problem and save the time
        auto start_time = std::chrono::steady_clock::now();
        std::vector<int> ranking = func(rcpsp);
        auto prob = SerialSGS(rcpsp, "update");
        auto solution = prob.run(ranking);
        solution.lb = bound.lb;
        solution.lb_source = bound.source_name;
        auto end_time = std::chrono::steady_clock::now();

        solution.elapsed_ms = std::chrono::duration_cast<std::chrono::milliseconds>(end_time - start_time);
        solution.method = name;
        solutions.push_back( solution);

    }
    //Generate CP lbs



    for (const auto& [name, func] : cp_functions) {
        //check for time limit
        double elapsed_total = std::chrono::duration<double>(
            std::chrono::steady_clock::now() - priority_start).count();
        if (elapsed_total >= limit) break;
        // Solve the problem and save the time
        auto start_time = std::chrono::steady_clock::now();
        std::vector<int> ranking = func(rcpsp); //cp is already included from the list
        auto prob = SerialSGS(rcpsp);
        auto solution = prob.run(ranking);
        solution.lb = bound.lb;
        solution.lb_source = bound.source_name;
        auto end_time = std::chrono::steady_clock::now();
        solution.elapsed_ms = std::chrono::duration_cast<std::chrono::milliseconds>(end_time - start_time);
        solution.method = name;
        solutions.push_back( solution);
    }

    // Generate random rankings with solutions
    std::mt19937 rng(seed ? *seed : std::random_device{}());
    for (int i = 0; i < n_random; ++i) {
        //Check for time limit
        double elapsed_total = std::chrono::duration<double>(
            std::chrono::steady_clock::now() - priority_start).count();
        if (elapsed_total >= limit) break;
        auto solution = generate_random_solution(rcpsp, rng, cp.f_len, i);
        solution.lb = bound.lb;
        solution.lb_source = bound.source_name;
        //Solve the problem and save the time

        solutions.push_back( solution);
    }
    return solutions;
}