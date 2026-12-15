//
// Created by Joseph Thompson on 2026-11-20.
//
#include "RCPSP.h"

#include "priority_rankings.h"
#include "lbs.h"
#include <numeric>
#include <algorithm>


std::vector<int> great_pw_weight(const RCPSP&rcpsp) {
    std::vector<int> weights(rcpsp.N);
    // int min = 100000;
    for (int i = 0; i < rcpsp.N; ++i) {
        calc_pw(rcpsp, weights, i);
        // if (weights[i] < min) min = weights[i];
    }
    //Subtracts the minimum from the weights (keeps 1 to avoid sampling errors)
    // for (int task=0; task< rcpsp.N; task++) {
    //     weights[task] -= min + 1;
    // }
    return weights;
}

std::vector<int> n_suc_weight(const RCPSP&rcpsp) {
    std::vector<int> weight(rcpsp.N);
    // int min = 100000;
    for (int task=0; task< rcpsp.N; task++) {
        weight[task] = rcpsp.suc[task].size();
        // if (weight[task] < min) min = weight[task];
    }
    //Subtracts the minimum from the weights
    for (int task=0; task< rcpsp.N; task++) {
        // weight[task] -= min +1;
    }
    return weight;
}

std::vector<int> small_ttime_weight(const RCPSP&rcpsp) {
    std::vector<int> weight(rcpsp.N);
    // int min = 100000;
    for (int task=0; task< rcpsp.N; task++) {
        weight[task] = -rcpsp.task_time[task];
        // if (weight[task] < min) min = weight[task];
    }
    //Subtracts the minimum from the weights
    // for (int task=0; task< rcpsp.N; task++) {
    //     weight[task] -= min + 1;
    // }
    return weight;
}

std::vector<int> lst_weight(const RCPSP&rcpsp, const CriticalPathInfo& cp) {
    std::vector<int> weight(rcpsp.N);
    // int min = 0;
    for (int task=0; task< rcpsp.N; task++) {
        weight[task] = -cp.late_start[task];
        // if (weight[task] < min) min = weight[task];
    }
    //Subtracts the minimum from the weights
    // for (int task=0; task< rcpsp.N; task++) {
    //     weight[task] -= min + 1;
    // }
    return weight;
}

std::vector<int> lft_weight(const RCPSP&rcpsp, const CriticalPathInfo& cp) {
    std::vector<int> weight(rcpsp.N);
    // int min = 0;
    for (int task=0; task< rcpsp.N; task++) {
        weight[task] = -cp.late_finish[task];
        // if (weight[task] < min) min = weight[task];
    }
    //Subtracts the minimum from the weights
    // for (int task=0; task< rcpsp.N; task++) {
    //     weight[task] -= min + 1;
    // }
    return weight;
}

std::vector<int> min_slack_weight(const RCPSP&rcpsp, const CriticalPathInfo& cp) {
    std::vector<int> weight(rcpsp.N);
    // int min = 0;
    for (int task=0; task< rcpsp.N; task++) {
        weight[task] = -(cp.late_finish[task]-cp.early_finish[task]);
        // if (weight[task] < min) min = weight[task];
    }
    //Subtracts the minimum from the weights
    // for (int task=0; task< rcpsp.N; task++) {
    //     weight[task] -= min + 1;
    // }
    return weight;
}





std::vector<int> ascending_task_time_ranking(const RCPSP&rcpsp, const bool order) {
    std::vector<int> ranking(rcpsp.N);
    std::vector<int> indices(rcpsp.N);
    std::iota( indices.begin(), indices.end(), 0 );
    // Sort indices based on the values in taskTimes
    std::sort(indices.begin(), indices.end(), [&](int i, int j) {
        return rcpsp.task_time[i] < rcpsp.task_time[j];
    });
    if (order)return indices; //Return index rank value task
    // Else return index task value rank
    for (int rank = 0; rank < rcpsp.N; ++rank) {
        ranking[indices[rank]] = rank;
    }

    return ranking;
}
std::vector<int> descending_task_time_ranking(const RCPSP&rcpsp, const bool order) {
    std::vector<int> ranking(rcpsp.N);
    std::vector<int> indices(rcpsp.N);
    std::iota( indices.begin(), indices.end(), 0 );
    // Sort indices based on the values in taskTimes
    std::sort(indices.begin(), indices.end(), [&](int i, int j) {
        return rcpsp.task_time[i] > rcpsp.task_time[j];
    });

    // Assign ranks
    if (order) return indices;
    for (int rank = 0; rank < rcpsp.N; ++rank) {
        ranking[indices[rank]] = rank;
    }

    return ranking;
}


std::vector<int> inverse_task_number_ranking(const RCPSP&rcpsp) {
    std::vector<int> ranking(rcpsp.N);
    // Fill with 0 to N-1
    std::iota( ranking.begin(), ranking.end(), 0 );
    std::reverse(ranking.begin(), ranking.end());
    return ranking;
}
std::vector<int> task_number_ranking(const RCPSP&rcpsp) {
    std::vector<int> ranking(rcpsp.N);
    // Fill with 0 to N-1
    std::iota( ranking.begin(), ranking.end(), 0 );
    return ranking;
}


std::vector<int> n_suc_ranking(const RCPSP&rcpsp, const bool order) {
    std::vector<int> ranking(rcpsp.N);
    std::vector<int> indices(rcpsp.N);
    std::iota( indices.begin(), indices.end(), 0 );
    // Sort indices based on the values in taskTimes
    std::sort(indices.begin(), indices.end(), [&](int i, int j) {
        return rcpsp.suc[i].size() > rcpsp.suc[j].size();
    });
    if (order) return indices;
    for (int rank = 0; rank < rcpsp.N; ++rank) {
        ranking[indices[rank]] = rank;
    }

    return ranking;
}
std::vector<int> n_pred_ranking(const RCPSP&rcpsp, const bool order) {
    std::vector<int> ranking(rcpsp.N);
    std::vector<int> indices(rcpsp.N);
    std::iota( indices.begin(), indices.end(), 0 );
    // Sort indices based on the values in taskTimes
    std::sort(indices.begin(), indices.end(), [&](int i, int j) {
        return rcpsp.pred[i].size() > rcpsp.pred[j].size();
    });
    if (order) return indices;
    for (int rank = 0; rank < rcpsp.N; ++rank) {
        ranking[indices[rank]] = rank;
    }

    return ranking;
}

// void calc_pw(const RCPSP &rcpsp, std::vector<int>& weights, int i) {
//     weights[i] = rcpsp.task_time[i]; // Own weight
//     //Iterates through the transitive closure matrix and adds to weights
//     for (const auto &suc : rcpsp.suc[i]) {
//         weights[i] += rcpsp.task_time[suc];
//     }
// }
//
std::vector<int>  get_positional_weight(const RCPSP &rcpsp) {
    std::vector<int> weights(rcpsp.N);
    for (int i = 0; i < rcpsp.N; ++i) {
        calc_pw(rcpsp, weights, i);
    }
    return weights;
}

std::vector<int>  pw_ranking(const RCPSP&rcpsp, const bool order) {
    std::vector<int> ranking(rcpsp.N);

    //Gets the positional weight for each task
    std::vector<int> indices(rcpsp.N);
    std::iota( indices.begin(), indices.end(), 0 );
    std::vector<int> weights = get_positional_weight(rcpsp);

    //sorts

    // Sort indices based on corresponding weights
    std::sort(indices.begin(),indices.end(), [&](const int a, const int b) {
        return weights[a] > weights[b];  //descending order
    });
   if(order)return indices;
    for (int rank = 0; rank < indices.size(); ++rank) {
        ranking[indices[rank]] = rank;
    }
    return ranking;
}

// void calc_rpw(const RCPSP &rcpsp, std::vector<int>& weights, int i) {
//     weights[i] = rcpsp.task_time[i]; // Own weight
//     //Iterates through the transitive closure matrix and adds to weights
//     for (const auto &pred : rcpsp.pred[i]) {
//         weights[i] += rcpsp.task_time[pred];
//     }
// }
//
std::vector<int>  get_reverse_positional_weight(const RCPSP &rcpsp) {
    std::vector<int> weights(rcpsp.N);
    for (int i = 0; i < rcpsp.N; ++i) {
        calc_rpw(rcpsp, weights, i);
    }
    return weights;
}


std::vector<int>  rpw_ranking(const RCPSP&rcpsp, const bool order) {
    std::vector<int> ranking(rcpsp.N);

    //Gets the positional weight for each task
    std::vector<int> indices(rcpsp.N);
    std::iota( indices.begin(), indices.end(), 0 );
    std::vector<int> weights = get_reverse_positional_weight(rcpsp);

    //sorts

    // Sort indices based on corresponding weights
    std::sort(indices.begin(),indices.end(), [&](const int a, const int b) {
        return weights[a] > weights[b];  // Ascending order
    });
   if(order)return indices;
    for (int rank = 0; rank < indices.size(); ++rank) {
        ranking[indices[rank]] = rank;
    }
    return ranking;
}

std::vector<int> n_parents_ranking(const RCPSP&rcpsp, const bool order) {
    std::vector<int> ranking(rcpsp.N);
    std::vector<int> indices(rcpsp.N);
    std::iota( indices.begin(), indices.end(), 0 );
    // Sort indices based on the values in taskTimes
    std::sort(indices.begin(), indices.end(), [&](int i, int j) {
        return rcpsp.dir_pred[i].size() > rcpsp.dir_pred[j].size();
    });
    if (order)return indices;
    for (int rank = 0; rank < rcpsp.N; ++rank) {
        ranking[indices[rank]] = rank;
    }

    return ranking;
}

std::vector<int> n_children_ranking(const RCPSP&rcpsp, const bool order) {
    std::vector<int> ranking(rcpsp.N);
    std::vector<int> indices(rcpsp.N);
    std::iota( indices.begin(), indices.end(), 0 );
    // Sort indices based on the values in taskTimes
    std::sort(indices.begin(), indices.end(), [&](int i, int j) {
        return rcpsp.dir_suc[i].size() > rcpsp.dir_suc[j].size();
    });
    if (order) return indices;
    for (int rank = 0; rank < rcpsp.N; ++rank) {
        ranking[indices[rank]] = rank;
    }

    return ranking;
}

std::vector<int> random_ranking(const RCPSP&rcpsp, std::mt19937& rng) {

    std::vector<int> ranking(rcpsp.N);
    // Fill with 0 to N-1
    std::iota( ranking.begin(), ranking.end(), 0 );

    // Shuffle

    std::shuffle(ranking.begin(), ranking.end(), rng);
    return ranking;
}

std::vector<int> lft_ranking(const RCPSP&rcpsp, const CriticalPathInfo& cp, const bool order) {

    std::vector<int> ranking(rcpsp.N);
    std::vector<int> indices(rcpsp.N);
    std::iota( indices.begin(), indices.end(), 0 );

    // Sort indices based on corresponding weights
    std::sort(indices.begin(),indices.end(), [&](const int a, const int b) {
        if (cp.late_finish[a] != cp.late_finish[b])
            return cp.late_finish[a] < cp.late_finish[b];
        return a < b;
    });
   if(order)return indices;
    { for (int rank = 0; rank < indices.size(); ++rank) {
        ranking[indices[rank]] = rank;
    }}
    return ranking;

}
// Convenience overload: computes the critical path info if you don't have it.
std::vector<int> lft_ranking(const RCPSP& rcpsp, const int ub, const bool order) {
    return lft_ranking(rcpsp, critical_path_info(rcpsp, ub), order);
}
std::vector<int> lst_ranking(const RCPSP&rcpsp, const CriticalPathInfo& cp, bool order) {

    std::vector<int> ranking(rcpsp.N);
    std::vector<int> indices(rcpsp.N);
    std::iota( indices.begin(), indices.end(), 0 );
    std::vector<int> weights = get_reverse_positional_weight(rcpsp);

    //sorts

    // Sort indices based on corresponding weights
    std::sort(indices.begin(),indices.end(), [&](const int a, const int b) {
        if (cp.late_start[a] != cp.late_start[b]) {
            return cp.late_start[a] < cp.late_start[b];  // Ascending order
        }

        return a <b;
    });
   if(order)return indices; //return index rank value task
    //else return index task value rank
    for (int rank = 0; rank < indices.size(); ++rank) {
        ranking[indices[rank]] = rank;
    }
    return ranking;

}
std::vector<int> lst_ranking(const RCPSP&rcpsp, const int ub, const bool order) {
    return lst_ranking(rcpsp, critical_path_info(rcpsp, ub),order);
}

std::vector<int> mslk_ranking(const RCPSP&rcpsp, const CriticalPathInfo& cp, bool order) {

    std::vector<int> ranking(rcpsp.N);
    std::vector<int> indices(rcpsp.N);
    std::iota( indices.begin(), indices.end(), 0 );
    std::vector<int> weights = get_reverse_positional_weight(rcpsp);

    //sorts

    // Sort indices based on corresponding weights
    std::sort(indices.begin(),indices.end(), [&](const int a, const int b) {
        if (cp.late_start[a] != cp.late_start[b]) {
            return cp.late_finish[a] - cp.early_finish[a] < cp.late_finish[b]- cp.early_finish[b];  // Ascending order
        }

        return a <b;
    });
   if(order)return indices;
     for (int rank = 0; rank < indices.size(); ++rank) {
        ranking[indices[rank]] = rank;
    }
    return ranking;
}
std::vector<int> mslk_ranking(const RCPSP&rcpsp, const int ub, bool order) {
    return lst_ranking(rcpsp, critical_path_info(rcpsp, ub));
}