"""Run with: python test_rcpspsolve.py  (built RCPSPSolve module in the same folder, or pass its folder as argv[1])"""
import os
os.environ["PYTHON_COLORS"] = "0"#Because some reason the nice output isn't playing well with CLion
import sys
sys.path.append("./cmake-build-debug")
#sys.path.insert(0, sys.argv[1] if len(sys.argv) > 1 else os.path.dirname(os.path.abspath(__file__)))
import RCPSPSolve as rs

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


def make():
    return rs.RCPSP(N, DURATIONS, REQUESTS, CAPS, PRECS)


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
    r = make()
    assert r.N == N and list(r.task_time) == DURATIONS and list(r.capacities) == CAPS
    # Hand-checked: task 5 has 4 direct predecessors and 0..4 as closure predecessors.
    assert sorted(r.dir_pred[5]) == [1, 2, 3, 4]
    assert sorted(r.pred[5]) == [0, 1, 2, 3, 4]
    assert sorted(r.suc[0]) == [1, 2, 3, 4, 5]
    assert r.prec_mat[1 * N + 2] == 0 and r.t_close_mat[1 * N + 2] == 0
    print("test_load ok")


def test_add_then_remove_same_relation():
    r = make()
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
    r = make()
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
    r = make()

    assert r.get_tt(2 )==3, 'unexpected task time for task 2'
    r.set_tt(2,10)
    assert r.get_tt(2) ==10, 'overwrite did not work'
    print("test get/set task times ok")


def test_fb():
    r = make()
    fb = rs.ForwardBackward(r)
    lb = rs.basic_lb(r)
    ranking = rs.lft_ranking(r)
    sol = fb.run(ranking)
    assert sol.makespan > 0
    new_dict = sol.to_dict()
    assert new_dict != {}
    assert lb <= sol.makespan, "UB< LB"
    print("fb test ok")



if __name__ == "__main__":
    test_load()
    test_add_then_remove_same_relation()
    test_tracked_adds_then_reset()
    test_get_set_tt()
    test_fb()
    print("all tests passed")