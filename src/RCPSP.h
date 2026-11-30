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
    std::vector<int> precedence_relations; //Precedence matrix
    std::vector<int> t_close_mat;
    std::vector<std::vector<int>> suc;
    std::vector<std::vector<int>> pred;
    std::vector<std::vector<int>> dir_pred;
    std::vector<std::vector<int>> dir_suc;

    RCPSP() = default;

    RCPSP reverse();

    explicit RCPSP(int jobs, std::vector<int>& durations, std::vector<std::vector<int>> &resource_requests, std::vector<int>& capacities, std::vector<std::pair<int, int>>& precedence_constraints);



    void print(bool print_prec_mat=false) const;
    void remove_relation(int u, int v, bool reverse, bool calc_t_close=false);
    void reset_added_relations();
    void clear_tracking();
    void set_tt(int task, int time);
    int get_tt(int task) const;
    bool add_precedence_relation(std::vector<int> prec, bool track);
private:
    void add_relation(int u, int v, bool reverse);
    void update_prec_and_suc(const std::vector<int> &new_pred, const std::vector<int> &new_suc);
    std::vector<int> flipped_;//Tracks what relationships were added to the t_close matrix
    std::vector<int> added_edges_;//Tracks the directly added edges
};
RCPSP from_psplib(const std::string &filepath);
RCPSP reverse_problem(const RCPSP& p) ;

#endif //RCPSP_H
