//
// Created by Joseph Thompson on 2026-12-14.
//

#ifndef REGRET_SAMPLING_H
#define REGRET_SAMPLING_H
#include <random>
#include <optional>
#include "SerialSGS.h"

//Regret based sampling for RCSPSP initial repair operator
class RSSerial: public SerialSGS {
    public:

        RSSerial(RCPSP instance, const std::string &run_type, std::optional<int> seed);

        static std::vector<int> weights_to_prob(std::vector<int> weights);

        void rs_setup(const std::vector<int> &task_priorities);

        void release_successors(int task);

        void remove_eligible(int idx);

        int rs_selection();

        Schedule run(const std::vector<int> &task_weights);
private:
    std::mt19937 rng_{}; // Mersenne Twister random number engine
    std::vector<int> elig_weights; //Probabilities of selecting tasks that are eligible
};
Schedule regret_samp_heur(const RCPSP &instance, std::optional<int> seed=std::nullopt);


#endif //REGRET_SAMPLING_H
