//
// Created by Joseph Thompson on 2026-11-20.
//

#ifndef RCPSP_H
#define RCPSP_H
#include <vector>


struct RCPSP {
    int N = 0;
    std::vector<int> task_time;                              // durations[task]
    std::vector<std::vector<int>> resource_requests;         // resource_requests[task][resource]
    std::vector<int> capacities;                             // capacities[resource]
    std::vector<std::pair<int, int>> precs; // (predecessor, successor)
    std::vector<int> prec_mat; //Precedence matrix
    std::vector<int> t_close_mat;
    std::vector<std::vector<int>> suc;
    std::vector<std::vector<int>> pred;
    std::vector<std::vector<int>> dir_pred;
    std::vector<std::vector<int>> dir_suc;

    RCPSP() = default;
    explicit RCPSP(int jobs, std::vector<int>& durations, std::vector<std::vector<int>> &resource_requests, std::vector<int>& capacities, std::vector<std::pair<int, int>>& precedence_constraints);

    void add_relation(int u, int v, bool reverse);

    void print(bool print_prec_mat) const;


};
RCPSP from_psplib(const std::string &filepath);


#endif //RCPSP_H
