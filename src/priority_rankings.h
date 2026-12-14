//
// Created by Joseph Thompson on 2026-11-20.
//

#ifndef PRIORITY_RANKINGS_H
#define PRIORITY_RANKINGS_H
#include <random>

#include "lbs.h"
#include "RCPSP.h"

//Weights (regret based sampling)
std::vector<int> great_pw_weight(const RCPSP&rcpsp);
std::vector<int> n_suc_weight(const RCPSP&rcpsp);
std::vector<int> small_ttime_weight(const RCPSP&rcpsp);
std::vector<int> lst_weight(const RCPSP&rcpsp, const CriticalPathInfo& cp);
std::vector<int> lft_weight(const RCPSP&rcpsp, const CriticalPathInfo& cp);
std::vector<int> min_slack_weight(const RCPSP&rcpsp, const CriticalPathInfo& cp);



//Rankings
std::vector<int> pw_ranking(const RCPSP &rcpsp, bool order= false);
std::vector<int>  get_positional_weight(const RCPSP &rcpsp);
std::vector<int>  get_reverse_positional_weight(const RCPSP &rcpsp);
std::vector<int> rpw_ranking(const RCPSP &rcpsp, bool order=false);
std::vector<int> task_number_ranking(const RCPSP&rcpsp);
std::vector<int> inverse_task_number_ranking(const RCPSP&rcpsp);
std::vector<int> descending_task_time_ranking(const RCPSP&rcpsp, bool order = false);
std::vector<int> ascending_task_time_ranking(const RCPSP&rcpsp, bool order=false);
std::vector<int> random_ranking(const RCPSP&rcpsp, std::mt19937& rng);
std::vector<int> n_parents_ranking(const RCPSP&rcpsp, bool order = false);
std::vector<int> n_children_ranking(const RCPSP&rcpsp, bool order = false);
std::vector<int> lft_ranking(const RCPSP&rcpsp, const CriticalPathInfo& cp, bool order = false);
std::vector<int> lft_ranking(const RCPSP&rcpsp, int ub = -1, bool order = false);
std::vector<int> n_suc_ranking(const RCPSP&rcpsp, bool order = false);
std::vector<int> n_pred_ranking(const RCPSP&rcpsp, bool order = false);
std::vector<int> lst_ranking(const RCPSP&rcpsp, int ub =-1, bool order=false);
std::vector<int>lst_ranking(const RCPSP&rcpsp, const CriticalPathInfo& cp, bool order = false);
std::vector<int> mslk_ranking(const RCPSP&rcpsp, int ub = -1, bool order = false);
std::vector<int>mslk_ranking(const RCPSP&rcpsp, const CriticalPathInfo& cp, bool order = false);


#endif //PRIORITY_RANKINGS_H
