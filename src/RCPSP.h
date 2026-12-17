//
// Created by Joseph Thompson on 2026-11-20.
//

#ifndef RCPSP_H
#define RCPSP_H
#include <vector>
#include <string>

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
    std::vector<float> incompat;
    RCPSP() = default;

    RCPSP reverse();

    explicit RCPSP(int jobs, std::vector<int>& durations, std::vector<std::vector<int>> &resource_requests, std::vector<int>& capacities, std::vector<std::pair<int, int>>& precedence_constraints);

    [[nodiscard]] bool is_pred(int task_1, int task_2) const;

    [[nodiscard]] bool is_dir_pred(int task_1, int task_2) const;


    void print(bool print_prec_mat=false) const;
    void remove_relation(int u, int v, bool reverse, bool calc_t_close=false);
    void reset_added_relations();
    void clear_tracking();
    void set_tt(int task, int time);
    int get_tt(int task) const;
    bool add_precedence_relation(std::vector<int> &prec, bool track);
private:
    void add_relation(int u, int v, bool reverse);
    void update_prec_and_suc(const std::vector<int> &new_pred, const std::vector<int> &new_suc);
    std::vector<int> flipped_;//Tracks what relationships were added to the t_close matrix
    std::vector<int> added_edges_;//Tracks the directly added edges
};
RCPSP from_psplib(const std::string &filepath);
RCPSP reverse_problem(const RCPSP& p) ;
bool resource_incompatible(const RCPSP& p, const std::vector<int> &tasks);

float resource_incompatible(const RCPSP &p, int i, int j);
std::vector<int>get_topo_sort(const std::vector<std::vector<int>>& dir_preds, const std::vector<std::vector<int>>& dir_sucs);
std::vector<std::string> validate_problem(const RCPSP& p, bool redundant_is_error=true);
// Runs the full validation in debug builds, compiles to nothing when NDEBUG is defined.
inline void debug_validate(const RCPSP& p) {
#ifndef NDEBUG
    validate_problem(p, false);   // throws std::invalid_argument on error; warnings are ignored
#else
    (void)p;
#endif
}

#endif //RCPSP_H
