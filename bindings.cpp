#include <pybind11/pybind11.h>
#include <pybind11/stl.h>
#include <pybind11/chrono.h>

// Adjust these if your declarations live in different headers.
#include "src/RCPSP.h"
#include "src/Schedule.h"
#include "src/ForwardBackward.h"
#include "src/priority_rankings.h"
#include "src/lbs.h"            // CriticalPathInfo, critical_path_info
#include "src/incomparables.h"
#include "src/regret_sampling.h"

namespace py = pybind11;

// Function pointer types used to pick the right overload.
using RankFn   = std::vector<int> (*)(const RCPSP&, bool);
using RankUbFn = std::vector<int> (*)(const RCPSP&, int, bool);
using RankCpFn = std::vector<int> (*)(const RCPSP&, const CriticalPathInfo&, bool);

PYBIND11_MODULE(RCPSPSolve, m) {
    m.doc() = "RCPSP solver: instances, schedules, priority rankings, forward/backward improvement";

    // ---------------------------------------------------------------- CriticalPathInfo/bounds
    py::class_<CriticalPathInfo>(m, "CriticalPathInfo")
        .def(py::init<>())
        .def_readonly("f_len", &CriticalPathInfo::f_len) //Makespan
        .def_readonly("heads", &CriticalPathInfo::heads)
        .def_readonly("early_finish", &CriticalPathInfo::early_finish)
        .def_readonly("tails", &CriticalPathInfo::tails)
        .def_readonly("late_start", &CriticalPathInfo::late_start)
        .def_readonly("late_finish", &CriticalPathInfo::late_finish)
        .def_readonly("path", &CriticalPathInfo::path)
        .def("__copy__", [](const CriticalPathInfo& self) {
    return CriticalPathInfo(self);          // implicit copy ctor: copies all the vectors
    })
        .def("to_dict", [](const CriticalPathInfo& cp) {
            py::dict d;
            d["f_len"] = cp.f_len;
            d["heads"] = cp.heads; //Also early_start
            d["early_finish"] = cp.early_finish;
            d["tails"] = cp.tails;
            d["late_start"] = cp.late_start;
            d["late_finish"] = cp.late_finish;
            d["path"] = cp.path;
            return d;
        });

    m.def("critical_path_info",
          [](const RCPSP& r, int ub, bool track_subpaths) { return critical_path_info(r, ub, track_subpaths); },
          py::arg("rcpsp"), py::arg("ub") = -1, py::arg("track_subpaths")=false);

    m.def("basic_lb",
    py::overload_cast<const RCPSP&, const CriticalPathInfo&>(&basic_lb),
    py::arg("rcpsp"), py::arg("cp"));

    m.def("basic_lb",
        py::overload_cast<const RCPSP&>(&basic_lb),
        py::arg("rcpsp"));

    // ---------------------------------------------------------------- BasicBounds
    py::class_<BasicBounds>(m, "BasicBounds")
        .def_readonly("cp", &BasicBounds::cp)
        .def_readonly("lb", &BasicBounds::lb)
        .def_readonly("source", &BasicBounds::source_name)   // "cp", "capacity" or "critical_sequence"
        .def("__repr__", [](const BasicBounds& b) {
            return "BasicBounds(lb=" + std::to_string(b.lb) + ", source='" + b.source_name + "')";
        });

    m.def("compute_basic_lbs",
    py::overload_cast<const RCPSP&>(&compute_basic_lbs), py::arg("rcpsp"));
    m.def("compute_basic_lbs",
        py::overload_cast<const RCPSP&, const CriticalPathInfo&>(&compute_basic_lbs),
        py::arg("rcpsp"), py::arg("cp"));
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
        .def_readonly("prec_mat", &RCPSP::prec_mat)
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
        .def("set_tt", &RCPSP::set_tt, py::arg("task"), py::arg("time"))
        .def("to_dict", [](const RCPSP& r) {
                            py::dict d;
                            d["N"] = r.N;
                            d["task_time"] = r.task_time;
                            d["resource_requests"] = r.resource_requests;
                            d["capacities"] = r.capacities;
                            d["precs"] = r.precs;
                            d["prec_mat"] = r.prec_mat;
                            d["t_close_mat"] = r.t_close_mat;
                            d["suc"] = r.suc;
                            d["pred"] = r.pred;
                            d["dir_suc"] = r.dir_suc;
                            d["dir_pred"] = r.dir_pred;
                            return d;
                        });
    m.def("validate_problem", &validate_problem,
              py::arg("problem"), py::arg("redundant_is_error") = false,
              "Validate an RCPSP instance. Raises ValueError on the first error; "
              "returns a list of warning strings (redundant precedences) otherwise.");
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
        .def("print", &Schedule::print, py::arg("show_starts") = false)
        .def("to_dict", [](const Schedule& s) {
                                py::dict d;
                                d["makespan"] = s.makespan;
                                d["starts"] = s.starts;
                                d["lb"] = s.lb;
                                d["nb_generated"] = s.nb_generated;
                                d["n_scheduled"] = s.n_scheduled;

                                py::list events;
                                for (const auto& e : s.events) {
                                    py::dict event;
                                    event["start"] = e.start;
                                    event["act_start"] = e.act_start;
                                    event["act_end"] = e.act_end;
                                    event["caps"] = e.caps;
                                    events.append(event);
                                }
                                d["events"] = events;
                                d["lb_source"] = s.lb_source;
                                d["elapsed_ms"] = s.elapsed_ms;
                                d["method"] = s.method;
                                return d;
                            });

    m.def("validate_schedule", &validate_schedule, py::arg("rcpsp"), py::arg("schedule"));
    m.def("reverse_schedule", &reverse_schedule, py::arg("original"), py::arg("rev"));

    // ---------------------------------------------------------------- ForwardBackward
    py::class_<ForwardBackward>(m, "ForwardBackward")
        .def(py::init<RCPSP, std::string>(),
             py::arg("instance"), py::arg("run_type") = "update")
        // Releases the GIL; use one ForwardBackward object per thread.
        .def("run", &ForwardBackward::run, py::arg("ranking"),
             py::call_guard<py::gil_scoped_release>())
        .def("repair_run", &ForwardBackward::repair_run, py::arg("ranking"), py::arg("starts"), py::arg("added_edges"),  py::arg("how"));

    //Regret based sampling
    m.def("regret_samp_heur", &regret_samp_heur,
          py::arg("instance"),
          py::arg("seed") = py::none(),
          py::call_guard<py::gil_scoped_release>(),
          "Regret-based sampling heuristic for the RCPSP.\n"
          "Returns the best Schedule found. If seed is None, a random seed is used.");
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
    m.def("get_topo_sort", &get_topo_sort,
              py::arg("dir_preds"),
              py::arg("dir_sucs"),
              R"pbdoc(
                  Get topological sort of a DAG. index -> order, value-> task

                  Parameters:
                  -----------
                  dir_preds : list of list of int
                      Direct predecessors for each node
                  dir_sucs : list of list of int
                      Direct successors for each node

                  Returns:
                  --------
                  list of int
                      Nodes in topological order
                  )pbdoc");

      m.def("correct_heads_rpw",
                    [](const RCPSP& rcpsp,
                       CriticalPathInfo& cp,
                       const std::vector<int>& new_children,
                       const std::vector<int>& topo_pos,
                       std::vector<int>& rpw) {
                        return correct_heads_rpw(rcpsp, cp, new_children, topo_pos, rpw);
                    },
                    "Correct head values after adding precedence edges. returns rpw. New heads can be extracted from cp",
                    py::arg("rcpsp"),
                    py::arg("cp"),
                    py::arg("new_children"),
                    py::arg("topo_pos"),
                    py::arg("rpw"));

    m.def("correct_tails_pw",
      [](const RCPSP& rcpsp,
            CriticalPathInfo& cp,
         const std::vector<int>& new_parents,
         const std::vector<int>& topo_pos,
         std::vector<int>& pw){
          return correct_tails_pw(rcpsp, cp, new_parents, topo_pos, pw);
      },
      "Correct tail values after adding precedence edges. return pw. New tails can be extracted from cp",
      py::arg("rcpsp"),
      py::arg("cp"),
      py::arg("new_parents"),
      py::arg("topo_pos"),
      py::arg("pw"));

    m.def("correct_heads_rpw_cp",
              [](const RCPSP& rcpsp,
                 CriticalPathInfo& cp,
                 const std::vector<int>& new_children,
                 const std::vector<int>& topo_pos,
                 std::vector<int>& rpw) {
                  return correct_heads_rpw_cp(rcpsp, cp, new_children, topo_pos, rpw);
              },
              "Correct head values and critical path using advanced head calc after adding precedence edges",
              py::arg("rcpsp"),
              py::arg("cp"),
              py::arg("new_children"),
              py::arg("topo_pos"),
              py::arg("rpw"));

    m.def("correct_tails_pw_cp",
      [](const RCPSP& rcpsp,
            CriticalPathInfo& cp,
         const std::vector<int>& new_parents,
         const std::vector<int>& topo_pos,
         std::vector<int>& pw,
         const int ub){
          return correct_tails_pw_cp(rcpsp, cp, new_parents, topo_pos, pw, ub);
      },
      "Correct tail values, positional weight, and critical path using advanced tails calc after adding precedence edges",
      py::arg("rcpsp"),
      py::arg("cp"),
      py::arg("new_parents"),
      py::arg("topo_pos"),
      py::arg("pw"),
      py::arg("ub")=-1);




        m.def("list_incomparables_rcpsp",
    [](const RCPSP& rcpsp,
       const std::vector<std::pair<int,int>>& banned_edges,
       const std::vector<int>& prev_sol,
       const std::vector<double>& heads,
       const std::vector<double>& tails,
       int ub,
       bool propagate_heads) {
        return list_incomparables_rcpsp(
                rcpsp, banned_edges, prev_sol, heads, tails, ub
            );
        },
        py::arg("RCPSPinstance"),
        py::arg("banned_edges"),
        py::arg("prev_sol"),
        py::arg("heads")= std::vector<double>(),
        py::arg("tails") = std::vector<double>(),
        py::arg("ub") = 0,
        py::arg("propagate_heads") = false
        );
    // ---------------------------------------------------------------- Edge feature functions

        m.def("fast_edge_stats", &fast_edge_stats,
          py::arg("rcpsp"),
          py::arg("valid_edges"),
          py::arg("pw"),
          py::arg("rpw"),
          py::arg("ub"),
          py::arg("lb"),
          py::arg("cp"),
          py::arg("sched"),
          R"doc(
    Compute per-edge features for a set of candidate precedence constraints.

    Returns (names, X): `names` is a list[str] and `X` is a float64 array of shape
    (len(valid_edges), len(names)), where column k of X corresponds to names[k].
    valid_edges is a list of [parent, child] pairs.
    )doc");

}
