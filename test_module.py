"""Run with: python test_rcpspsolve.py  (built RCPSPSolve module in the same folder, or pass its folder as argv[1])"""
import os
os.environ["PYTHON_COLORS"] = "0"#Because some reason the nice output isn't playing well with CLion
import sys
import numpy as np
sys.path.append("./cmake-build-debug")
#sys.path.insert(0, sys.argv[1] if len(sys.argv) > 1 else os.path.dirname(os.path.abspath(__file__)))
import RCPSPSolve as rs


def make():
    # Test instance: 6 tasks, 0 = dummy source, 5 = dummy sink, tasks 1-4 are parallel.
    #
    #        /-> 1 -\
    #   0 --+--> 2 --+--> 5
    #        \-> 3 -/ (and 4)
    #
    # One resource, capacity 2.
    N = 6
    DURATIONS = [0, 2, 3, 1, 2, 0]
    REQUESTS = [[0], [1], [1], [2], [1], [0]]
    CAPS = [2]
    PRECS = [(0, 1), (0, 2), (0, 3), (0, 4), (1, 5), (2, 5), (3, 5), (4, 5)]


    return rs.RCPSP(N, DURATIONS, REQUESTS, CAPS, PRECS), N, DURATIONS, REQUESTS, CAPS, PRECS


def snap(r):
    """Order-insensitive snapshot of every precedence-related field."""

    return {
        "prec_mat": list(r.prec_mat),
        "t_close_mat": list(r.t_close_mat),
        "precs": sorted(map(tuple, r.precs)),
        "suc": r.suc, "pred": r.pred,
        "dir_suc": r.dir_suc, "dir_pred": r.dir_pred,
    }


def test_load():
    r, N, DURATIONS, REQUESTS, CAPS, PRECS = make()
    assert r.N == N and list(r.task_time) == DURATIONS and list(r.capacities) == CAPS
    # Hand-checked: task 5 has 4 direct predecessors and 0..4 as closure predecessors.
    assert sorted(r.dir_pred[5]) == [1, 2, 3, 4]
    assert sorted(r.pred[5]) == [0, 1, 2, 3, 4]
    assert sorted(r.suc[0]) == [1, 2, 3, 4, 5]
    assert r.prec_mat[1 * N + 2] == 0 and r.t_close_mat[1 * N + 2] == 0
    print("test_load ok")


def test_add_then_remove_same_relation():
    r, N, DURATIONS, REQUESTS, CAPS, PRECS = make()
    original = snap(r)
    assert r.add_precedence_relation([1, 2], False) is True
    assert r.prec_mat[1 * N + 2] == 1 and r.t_close_mat[1 * N + 2] == 1
    assert (1, 2) in map(tuple, r.precs)
    assert 2 in r.dir_suc[1] and 1 in r.dir_pred[2]
    assert 2 in r.suc[1] and 1 in r.pred[2]
    assert snap(r) != original

    # Duplicate and cycle are rejected
    assert r.add_precedence_relation([1, 2], False) is False
    assert r.add_precedence_relation([2, 1], False) is False

    r.remove_relation(1, 2, False, True)   # u, v, reverse, calc_t_close
    assert snap(r) == original
    print("test_add_then_remove_same_relation ok")


def test_tracked_adds_then_reset():
    r, N, DURATIONS, REQUESTS, CAPS, PRECS = make()
    original = snap(r)

    # Chain 1 -> 2 -> 3 -> 4, all tracked
    for pair in ([1, 2], [2, 3], [3, 4]):
        assert r.add_precedence_relation(pair, True) is True, f"problem with adding {pair}"

    assert r.prec_mat[1 * N + 4] == 0          # 1 -> 4 is not a direct arc...
    assert r.t_close_mat[1 * N + 4] == 1       # ...but is implied by the chain
    assert sorted(r.dir_pred[4]) == [0, 3]
    assert sorted(r.pred[4]) == [0, 1, 2, 3]
    assert sorted(r.suc[1]) == [2, 3, 4, 5]

    r.reset_added_relations()
    assert snap(r) == original
    print("test_tracked_adds_then_reset ok")

def test_get_set_tt():
    r, N, DURATIONS, REQUESTS, CAPS, PRECS = make()

    assert r.get_tt(2 )==3, 'unexpected task time for task 2'
    r.set_tt(2,10)
    assert r.get_tt(2) ==10, 'overwrite did not work'
    print("test get/set task times ok")


def test_fb():
    r, N, DURATIONS, REQUESTS, CAPS, PRECS = make()
    fb = rs.ForwardBackward(r)
    lb = rs.basic_lb(r)
    ranking = rs.lft_ranking(r)
    sol = fb.run(ranking)
    assert sol.makespan > 0
    new_dict = sol.to_dict()
    assert new_dict != {}
    assert lb <= sol.makespan, "UB< LB"
    print("fb test ok")


def test_304_9():
    N = 32

    DURATIONS = [
        0,  # 1
        4,  # 2
        8,  # 3
        10, # 4
        8,  # 5
        4,  # 6
        9,  # 7
        2,  # 8
        2,  # 9
        2,  # 10
        3,  # 11
        4,  # 12
        8,  # 13
        1,  # 14
        4,  # 15
        1,  # 16
        9,  # 17
        10, # 18
        6,  # 19
        5,  # 20
        3,  # 21
        6,  # 22
        10, # 23
        1,  # 24
        2,  # 25
        3,  # 26
        6,  # 27
        3,  # 28
        4,  # 29
        8,  # 30
        3,  # 31
        0   # 32
    ]

    REQUESTS = [
        [0, 0, 0, 0],  # 1
        [0, 10, 0, 0], # 2
        [0, 0, 0, 5],  # 3
        [0, 4, 0, 0],  # 4
        [0, 0, 3, 0],  # 5
        [0, 0, 2, 0],  # 6
        [9, 0, 0, 0],  # 7
        [0, 0, 9, 0],  # 8
        [2, 0, 0, 0],  # 9
        [0, 0, 8, 0],  # 10
        [0, 2, 0, 0],  # 11
        [0, 7, 0, 0],  # 12
        [6, 0, 0, 0],  # 13
        [9, 0, 0, 0],  # 14
        [10, 0, 0, 0],# 15
        [10, 0, 0, 0],# 16
        [0, 0, 2, 0],  # 17
        [0, 3, 0, 0],  # 18
        [0, 6, 0, 0],  # 19
        [3, 0, 0, 0],  # 20
        [0, 0, 0, 6],  # 21
        [2, 0, 0, 0],  # 22
        [0, 0, 10, 0], # 23
        [5, 0, 0, 0],  # 24
        [0, 0, 0, 3],  # 25
        [0, 0, 7, 0],  # 26
        [9, 0, 0, 0],  # 27
        [0, 10, 0, 0], # 28
        [0, 0, 0, 7],  # 29
        [0, 0, 10, 0], # 30
        [0, 0, 1, 0],  # 31
        [0, 0, 0, 0]   # 32
    ]

    CAPS = [24, 14, 17, 11]

    PRECS = [
        (0, 1), (0, 2), (0, 3),
        (1, 4), (1, 5), (1, 7),
        (2, 9), (2, 14), (2, 21),
        (3, 6), (3, 22),
        (4, 10),
        (5, 8), (5, 10), (5, 11),
        (6, 25),
        (7, 15), (7, 17), (7, 23),
        (8, 27),
        (9, 18),
        (10, 25),
        (11, 12), (11, 13),
        (12, 16), (12, 29),
        (13, 18),
        (14, 27),
        (15, 20), (15, 28),
        (16, 21),
        (17, 19), (17, 26),
        (18, 24),
        (19, 27), (19, 28),
        (20, 25),
        (21, 30),
        (22, 30),
        (23, 24), (23, 30),
        (24, 26), (24, 28),
        (25, 26),
        (26, 29),
        (27, 28),
        (28, 31),
        (29, 31),
        (30, 31)
    ]
    p  = rs.RCPSP(N, DURATIONS, REQUESTS, CAPS, PRECS)

    sol = rs.regret_samp_heur(p, 42)
    lb = rs.basic_lb(p)
    assert lb <= 38, f"LB greater than known optimal makespan (38) LB:{lb}"
    assert lb <= sol.makespan, f"UB {sol.makespan} greater than LB {lb} from basic lb"



# Upper bounds that follow from the definitions (every column must also be >= 0)
UPPER = {
    "par_share_descendants": 1, "par_share_ancestors": 1,
    "chi_share_descendants": 1, "chi_share_ancestors": 1,
    "pop_linkage": 2, "solution_distance": 1,
    "par_max_utilization": 1, "par_avg_utilization": 1,
    "chi_max_utilization": 1, "chi_avg_utilization": 1,
    "pair_max_utilization": 2, "pair_avg_utilization": 2,   # two tasks' demand summed
    "par_pct_compatible": 1, "chi_pct_compatible": 1,
    "incompatible": 1, "resource_factor": 1,
    "OS": 1, "DOD": 1, "DOC": 1,
}
def run():
    r, N, DURATIONS, REQUESTS, CAPS, PRECS = make()
    # Positional weights; only need to be non-negative for these tests
    pw = [DURATIONS[i] + sum(DURATIONS[j] for j in r.suc[i]) for i in range(N)]
    rpw = [DURATIONS[i] + sum(DURATIONS[j] for j in r.pred[i]) for i in range(N)]
    lb = rs.basic_lb(r)
    sol = rs.ForwardBackward(r).run(rs.lft_ranking(r))
    cp = rs.critical_path_info(r)
    sched = sol                # ADAPT: or sol.schedule / however you get a Schedule
    names, X = rs.fast_edge_stats(r, PRECS, pw, rpw, sol.makespan, lb, cp, sched)
    return names, X, lb


def test_shape():
    r, N, DURATIONS, REQUESTS, CAPS, PRECS = make()
    names, X, _ = run()
    assert X.shape == (len(PRECS), len(names)), X.shape
    assert X.dtype == np.float64
    assert len(set(names)) == len(names), "duplicate column names"
    print("test_shape ok")


def test_parent_child_columns():
    r, N, DURATIONS, REQUESTS, CAPS, PRECS = make()
    names, X, _ = run()
    c = lambda n: X[:, names.index(n)]
    assert np.array_equal(c("parent"), [e[0] for e in PRECS])
    assert np.array_equal(c("child"), [e[1] for e in PRECS])
    # Labels land on the right data: per-task columns must match the instance
    assert np.array_equal(c("par_t_time"), [DURATIONS[e[0]] for e in PRECS])
    assert np.array_equal(c("chi_t_time"), [DURATIONS[e[1]] for e in PRECS])
    assert np.allclose(c("sum_t_time"), c("par_t_time") + c("chi_t_time"))
    assert np.array_equal(c("par_degree"), c("par_n_dir_sucs") + c("par_n_dir_preds"))
    assert np.array_equal(c("chi_degree"), c("chi_n_dir_sucs") + c("chi_n_dir_preds"))
    print("test_parent_child_columns ok")


def test_ranges():
    names, X, _ = run()
    c = lambda n: X[:, names.index(n)]
    bad = [n for n, col in zip(names, X.T) if not np.isfinite(col).all()]
    assert not bad, f"NaN/inf (unset column?): {bad}"
    bad = [n for n, col in zip(names, X.T) if (col < 0).any()]
    assert not bad, f"negative values: {bad}"
    for n, hi in UPPER.items():
        assert n in names, f"missing column {n}"
        assert c(n).max() <= hi + 1e-9, f"{n} exceeds {hi}: {c(n).max()}"
    assert set(np.unique(c("incompatible"))) <= {0.0, 1.0}
    for p in ("par", "chi", "pair"):
        assert (c(f"{p}_avg_utilization") <= c(f"{p}_max_utilization") + 1e-9).all(), p
    assert (c("resource_strength_min") <= c("resource_strength_mean") + 1e-9).all()
    print("test_ranges ok")

def test_features():
    test_ranges()
    test_shape()
    test_parent_child_columns()

if __name__ == "__main__":
    test_load()
    test_add_then_remove_same_relation()
    test_tracked_adds_then_reset()
    test_get_set_tt()
    test_fb()
    test_features()
    test_304_9()
    print("all tests passed")