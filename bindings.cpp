#include <pybind11/pybind11.h>
#include <pybind11/stl.h>
#include <pybind11/chrono.h>

// Adjust these if your declarations live in different headers.
#include "src/RCPSP.h"
#include "src/Schedule.h"
#include "src/ForwardBackward.h"
#include "src/priority_rankings.h"
#include "src/lbs.h"            // CriticalPathInfo, critical_path_info

namespace py = pybind11;

// Function pointer types used to pick the right overload.
using RankFn   = std::vector<int> (*)(const RCPSP&, bool);
using RankUbFn = std::vector<int> (*)(const RCPSP&, int, bool);
using RankCpFn = std::vector<int> (*)(const RCPSP&, const CriticalPathInfo&, bool);

PYBIND11_MODULE(RCPSPSolve, m) {
    m.doc() = "RCPSP solver: instances, schedules, priority rankings, forward/backward improvement";

    // ---------------------------------------------------------------- CriticalPathInfo
    py::class_<CriticalPathInfo>(m, "CriticalPathInfo")
        .def(py::init<>())
        .def_readonly("f_len", &CriticalPathInfo::f_len)
        .def_readonly("early_start", &CriticalPathInfo::heads)
        .def_readonly("early_finish", &CriticalPathInfo::early_finish)
        .def_readonly("tails", &CriticalPathInfo::tails)
        .def_readonly("late_start", &CriticalPathInfo::late_start)
        .def_readonly("late_finish", &CriticalPathInfo::late_finish)
        .def_readonly("path", &CriticalPathInfo::path);

    m.def("critical_path_info",
          [](const RCPSP& r, int ub) { return critical_path_info(r, ub); },
          py::arg("rcpsp"), py::arg("ub") = -1);

    // ---------------------------------------------------------------- RCPSP
    py::class_<RCPSP>(m, "RCPSP")
        .def(py::init<>())
        // Lambda takes by value because the C++ constructor takes non-const references.
        .def(py::init([](int jobs,
                         std::vector<int> durations,
                         std::vector<std::vector<int>> resource_requests,
                         std::vector<int> capacities,
                         std::vector<std::pair<int, int>> precedence_constraints) {
                 return RCPSP(jobs, durations, resource_requests, capacities, precedence_constraints);
             }),
             py::arg("jobs"), py::arg("durations"), py::arg("resource_requests"),
             py::arg("capacities"), py::arg("precedence_constraints"))
        .def_readonly("N", &RCPSP::N)
        .def_readonly("task_time", &RCPSP::task_time)
        .def_readonly("resource_requests", &RCPSP::resource_requests)
        .def_readonly("capacities", &RCPSP::capacities)
        .def_readonly("precs", &RCPSP::precs)
        .def_readonly("prec_mat", &RCPSP::precedence_relations)
        .def_readonly("t_close_mat", &RCPSP::t_close_mat)
        .def_readonly("suc", &RCPSP::suc)
        .def_readonly("pred", &RCPSP::pred)
        .def_readonly("dir_suc", &RCPSP::dir_suc)
        .def_readonly("dir_pred", &RCPSP::dir_pred)
        .def("print", &RCPSP::print, py::arg("print_prec_mat") = false)
        .def("remove_relation", &RCPSP::remove_relation,
             py::arg("u"), py::arg("v"), py::arg("reverse"), py::arg("calc_t_close") = false)
        .def("reset_added_relations", &RCPSP::reset_added_relations)
        .def("clear_tracking", &RCPSP::clear_tracking)
        .def("add_precedence_relation", &RCPSP::add_precedence_relation,
             py::arg("prec"), py::arg("track"))
        .def("get_tt", &RCPSP::get_tt, py::arg("task"))
      .def("set_tt", &RCPSP::set_tt, py::arg("task"), py::arg("time"));

    // ---------------------------------------------------------------- SEvent / Schedule
    py::class_<SEvent>(m, "SEvent")
        .def(py::init<int, std::set<int>, std::set<int>, std::vector<int>>(),
             py::arg("time"), py::arg("act_start"), py::arg("act_end"), py::arg("caps"))
        .def_readonly("start", &SEvent::start)
        .def_readonly("act_start", &SEvent::act_start)
        .def_readonly("act_end", &SEvent::act_end)
        .def_readonly("caps", &SEvent::caps);

    py::class_<Schedule>(m, "Schedule")
        .def(py::init<>())
        .def_readwrite("makespan", &Schedule::makespan)
        .def_readwrite("starts", &Schedule::starts)
        .def_readwrite("lb", &Schedule::lb)
        .def_readwrite("nb_generated", &Schedule::nb_generated)
        .def_readwrite("n_scheduled", &Schedule::n_scheduled)
        .def_readwrite("events", &Schedule::events)
        .def_readwrite("lb_source", &Schedule::lb_source)
        .def_readwrite("elapsed_ms", &Schedule::elapsed_ms)   // datetime.timedelta
        .def_readwrite("method", &Schedule::method)
        .def("print", &Schedule::print, py::arg("show_starts") = false);

    m.def("validate_schedule", &validate_schedule, py::arg("rcpsp"), py::arg("schedule"));
    m.def("reverse_schedule", &reverse_schedule, py::arg("original"), py::arg("rev"));

    // ---------------------------------------------------------------- ForwardBackward
    py::class_<ForwardBackward>(m, "ForwardBackward")
        .def(py::init<RCPSP, std::string>(),
             py::arg("instance"), py::arg("run_type") = "update")
        // Releases the GIL; use one ForwardBackward object per thread.
        .def("run", &ForwardBackward::run, py::arg("ranking"),
             py::call_guard<py::gil_scoped_release>());

    // ---------------------------------------------------------------- Rankings
      m.def("get_positional_weight", &get_positional_weight,
              "Get positional weight for each task",
              py::arg("rcpsp"),
              R"pbdoc(
                  Get positional weight for each task (own task time plus task times of all successors)

                  Parameters:
                  -----------
                  rcpsp : RCPSP
                      The resource scheduling problem instance

                  Returns:
                  --------
                  list of int
                      Positional weight for each task
                  )pbdoc");

      m.def("get_reverse_positional_weight", &get_reverse_positional_weight,
                      "Get reverse positional weight for each task",
                      py::arg("rcpsp"),
                      R"pbdoc(
                      Get reverse positional weight for each task (own task time plus task times of all predecessors)

                      Parameters:
                      -----------
                      rcpsp : RCPSP
                          The resource constrained scheduling problem

                      Returns:
                      --------
                      list of int
                          Reverse positional weight for each task
                      )pbdoc");

    m.def("pw_ranking", static_cast<RankFn>(&pw_ranking),
          py::arg("rcpsp"), py::arg("order") = false);
    m.def("rpw_ranking", static_cast<RankFn>(&rpw_ranking),
          py::arg("rcpsp"), py::arg("order") = false);
    m.def("task_number_ranking", &task_number_ranking, py::arg("rcpsp"));
    m.def("inverse_task_number_ranking", &inverse_task_number_ranking, py::arg("rcpsp"));
    m.def("descending_task_time_ranking", static_cast<RankFn>(&descending_task_time_ranking),
          py::arg("rcpsp"), py::arg("order") = false);
    m.def("ascending_task_time_ranking", static_cast<RankFn>(&ascending_task_time_ranking),
          py::arg("rcpsp"), py::arg("order") = false);
    m.def("n_parents_ranking", static_cast<RankFn>(&n_parents_ranking),
          py::arg("rcpsp"), py::arg("order") = false);
    m.def("n_children_ranking", static_cast<RankFn>(&n_children_ranking),
          py::arg("rcpsp"), py::arg("order") = false);
    m.def("n_suc_ranking", static_cast<RankFn>(&n_suc_ranking),
          py::arg("rcpsp"), py::arg("order") = false);
    m.def("n_pred_ranking", static_cast<RankFn>(&n_pred_ranking),
          py::arg("rcpsp"), py::arg("order") = false);

    // Overloaded: CriticalPathInfo version first (no default for cp), then the int ub version.
    m.def("lft_ranking", static_cast<RankCpFn>(&lft_ranking),
          py::arg("rcpsp"), py::arg("cp"), py::arg("order") = false);
    m.def("lft_ranking", static_cast<RankUbFn>(&lft_ranking),
          py::arg("rcpsp"), py::arg("ub") = -1, py::arg("order") = false);

    m.def("lst_ranking", static_cast<RankCpFn>(&lst_ranking),
          py::arg("rcpsp"), py::arg("cp"), py::arg("order") = false);
    m.def("lst_ranking", static_cast<RankUbFn>(&lst_ranking),
          py::arg("rcpsp"), py::arg("ub") = -1, py::arg("order") = false);

    m.def("mslk_ranking", static_cast<RankCpFn>(&mslk_ranking),
          py::arg("rcpsp"), py::arg("cp"), py::arg("order") = false);
    m.def("mslk_ranking", static_cast<RankUbFn>(&mslk_ranking),
          py::arg("rcpsp"), py::arg("ub") = -1, py::arg("order") = false);

      // ---------------------------------------------------------------- Edge update  functions

      m.def("correct_heads_rpw",
                    [](const RCPSP& rcpsp,
                       std::vector<float>& heads,
                       const std::vector<int>& new_children,
                       const std::vector<int>& topo_pos,
                       std::vector<int>& rpw) {
                        return correct_heads_rpw(rcpsp, heads, new_children, topo_pos, rpw);
                    },
                    "Correct head values after adding precedence edges",
                    py::arg("rcpsp"),
                    py::arg("heads"),
                    py::arg("new_children"),
                    py::arg("topo_pos"),
                    py::arg("rpw"));

      m.def("correct_tails_pw",
            [](const RCPSP& rcpsp,
               std::vector<float>& tails,
               const std::vector<int>& new_parents,
               const std::vector<int>& topo_pos,
               std::vector<int>& pw){
                return correct_tails_pw(rcpsp, tails, new_parents, topo_pos, pw);
            },
            "Correct tail values after adding precedence edges",
            py::arg("rcpsp"),
            py::arg("tails"),
            py::arg("new_parents"),
            py::arg("topo_pos"),
            py::arg("pw"));
}