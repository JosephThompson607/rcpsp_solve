#include <iostream>

#include "src/lbs.h"
#include "src/SerialSGS.h"
#include "src/RCPSP.h"
#include "src/priority_rankings.h"
#include "src/priority_solve.h"
#include "src/ForwardBackward.h"
#include "src/regret_sampling.h"
// TIP To <b>Run</b> code, press <shortcut actionId="Run"/> or click the <icon src="AllIcons.Actions.Execute"/> icon in the gutter.
int main() {
    int jobs = 10;
    std::string fp = "/Users/letshopethisworks2/Documents/phd_paper_material/ResourceConstraintedscheduling/instances/j30/j304_9.sm";
    std::cout << "doing priority ranking" << std::endl;
    RCPSP inst = from_psplib(fp);
    auto warnings = validate_problem(inst);
    std::vector< Schedule> scheds = generate_priority_ranking_solutions(inst, 2, 31);
    for(int i = 0; i < scheds.size(); i++) {
        Schedule sched = scheds[i];
        sched.print();
        bool val = validate_schedule(inst, sched);
        if(val == false) {
            std::cout<<"Schedule is not valid"<<std::endl;
        }
    }
    std::cout << "doing forward backwards"<< std::endl;
    inst.print(true);
    ForwardBackward fb = ForwardBackward(inst);

    Schedule fb_sched = fb.run(ascending_task_time_ranking(inst));
    fb_sched.print();
    bool val = validate_schedule(inst, fb_sched);
    if(val == false) {
        std::cout<<"Schedule is not valid"<<std::endl;
    }

    Schedule regret = regret_samp_heur(inst, 42);
    regret.print();
    val = validate_schedule(inst, regret);
    if(val == false) {
        std::cout<<"Schedule is not valid"<<std::endl;
    }
    BasicBounds lb = compute_basic_lbs(inst);





    // TIP See CLion help at <a href="https://www.jetbrains.com/help/clion/">jetbrains.com/help/clion/</a>. Also, you can try interactive lessons for CLion by selecting 'Help | Learn IDE Features' from the main menu.
}