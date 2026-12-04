//
// Created by Joseph Thompson on 2026-11-20.
//

#include "RCPSP.h"

#include <charconv>
#include <iostream>
#include <sstream>
#include <fstream>
#include <stdexcept>
#include <string>
#include <algorithm>
// test if a group of tasks are resource incompatible
bool resource_incompatible(const RCPSP& p, const std::vector<int> &tasks) {
    for (std::size_t k = 0; k < p.capacities.size(); ++k) {
        int tot_usage = 0;
        for (int t : tasks) {
            //Only count positive duration tasks
            if (p.task_time[t] > 0) tot_usage += p.resource_requests[t][k];
        }
        if (tot_usage > p.capacities[k]) return true;
    }
    return false;
}
//Check if two tasks are incompatible
bool resource_incompatible(const RCPSP& p, int i, int j) {
    if (p.task_time[i]==0 || p.task_time[j]==0) return false; //zero duration tasks will not take any resources
    for (std::size_t k = 0; k < p.capacities.size(); ++k)
        if (p.resource_requests[i][k] + p.resource_requests[j][k] > p.capacities[k]) return true;
    return false;
}



void validate(const RCPSP& p) {
    if (p.N < 0) throw std::invalid_argument("N is negative");

    if (p.task_time.size() != p.N || p.resource_requests.size() != p.N)
        throw std::invalid_argument("task_time / resource_requests size does not match N");
    for (const auto& row : p.resource_requests)
        if (row.size() != p.capacities.size())
            throw std::invalid_argument("a resource_requests row does not match capacities.size()");
    for (const auto& [u, v] : p.precs)
        if (u < 0 || u >= p.N || v < 0 || v >= p.N)
            throw std::invalid_argument("precedence pair out of range");
}


std::vector<std::vector<int>> all_successors(const std::vector<int>& t_close_mat, const int N) {
    std::vector<std::vector<int>> all_suc(N);
    for (int i = 0; i <N; ++i) {
        for (int j = 0; j < N; ++j) {
            if (t_close_mat[i * N + j]) {
                all_suc[i ].push_back(j);
            }
        }

    }
    return all_suc;
}
std::vector<std::vector<int>> all_predecessors(const std::vector<int>& t_close_mat, const int N) {
    std::vector<std::vector<int>> all_pred(N);
    for (int j = 0; j < N; ++j) {
        for (int i = 0; i <N; ++i) {
            if (t_close_mat[i * N + j]) {
                all_pred[j ].push_back(i);
            }
        }

    }
    return all_pred;
}

std::vector<int> transitive_closure(const std::vector<int>& prec_mat, int N) {
    std::vector<int> t_close_mat(N * N, 0);
    t_close_mat = prec_mat;

    for (int k = 0; k < N; ++k) {
        for (int i = 0; i < N; ++i) {
            for (int j = 0; j < N; ++j) {
                t_close_mat[i * N + j] = t_close_mat[i * N + j] || (t_close_mat[i * N + k] && t_close_mat[k * N + j]);
            }
        }
    }
    return t_close_mat;
}


RCPSP::RCPSP(int jobs, std::vector<int>&durations, std::vector<std::vector<int> >& resource_requests, std::vector<int>& capacities, std::vector<std::pair<int, int> >& precedence_constraints):
N(jobs), task_time(durations), resource_requests(resource_requests), capacities(capacities),
      prec_mat(jobs * jobs, 0), dir_suc(jobs), dir_pred(jobs), incompat(jobs*jobs)
{



    std::vector<std::vector<char>> closure(N, std::vector<char>(N, 0));
    for (const auto& [u, v] : precedence_constraints) add_relation(u,v, false);


    // Transitive closure (Warshall); column sums = number of transitive predecessors.
    t_close_mat = transitive_closure(prec_mat, N);
    suc = all_successors(t_close_mat, N);
    pred = all_predecessors(t_close_mat, N);
    for (int i = 0; i < N; ++i)
        for (int j = i + 1; j < N; ++j)
            incompat[i * N + j] = incompat[j * N + i] = resource_incompatible(*this, i, j);

}

bool RCPSP::is_pred(const int task_1, const int task_2) const {
    return t_close_mat[task_1 * N + task_2];
}
bool RCPSP::is_dir_pred(const int task_1, const int task_2) const {
    return prec_mat[task_1 * N + task_2];
}

void RCPSP::add_relation(int u, int v, bool reverse) {
    if (reverse) std::swap(u, v);

    if (u < 0 || u > N-1 || v < 0 || v > N-1) {
        std::cerr << "Invalid precedence pair (" << u << ", " << v
                  << "). Assuming 0-indexed.\n";
        return;
    }

    precs.emplace_back(u, v);
    prec_mat[u * N + (v )] = 1;
    dir_suc[u ].push_back(v );
    dir_pred[v ].push_back(u );
}
void RCPSP::print(bool print_prec_mat ) const {


    std::cout << "Number of tasks: " << N << std::endl;
    std::cout << "Resource capacities: ";
    for (int cap : capacities) {
        std::cout << cap << " ";
    }
    std::cout << "Task times and cap requests: ";
    for (int i = 0; i < N; ++i) {
        std::cout << task_time[i] << " ;";

        for (int j : resource_requests[i]) {
            std::cout << j << " ";
        }
    }
    std::cout << std::endl;
    std::cout << "Number of precedence relations: " << precs.size() << std::endl;
    std::cout << "Precedence relations: ";
    for (const auto& rel : precs) {
        std::cout << "(" << rel.first << ", " << rel.second << ") ";
    }
    if (print_prec_mat) {
        std::cout << std::endl << "Precedence matrix: " << std::endl;
        for (int i = 0; i < N; ++i) {
            for (int j = 0; j < N; ++j) {
                std::cout << prec_mat[i * N + j] << " ";
            }
            std::cout << std::endl;
        }
        std::cout << std::endl << "Transitive closure matrix: " << std::endl;
        for (int i = 0; i < N; ++i) {
            for (int j = 0; j < N; ++j) {
                std::cout << t_close_mat[i * N + j] << " ";
            }
            std::cout << std::endl;
        }
    }
    std::cout << std::endl;
}

// Parses a line that consists only of integers. Returns false if the line is empty
// or any token is not an integer (this is how header/separator lines get skipped).
bool parse_int_line(const std::string& line, std::vector<int>& out) {
    out.clear();
    std::istringstream ss(line);
    std::string tok;
    while (ss >> tok) {
        int v = 0;
        const char* first = tok.data();
        const char* last = first + tok.size();
        const auto [ptr, ec] = std::from_chars(first, last, v);
        if (ec != std::errc() || ptr != last) return false;
        out.push_back(v);
    }
    return !out.empty();
}

bool int_after_colon(const std::string& line, int& value) {
    const auto pos = line.find(':');
    if (pos == std::string::npos) return false;
    std::istringstream ss(line.substr(pos + 1));
    return static_cast<bool>(ss >> value);
}


// Reads a single-mode PSPLIB .sm instance (e.g. j30/j301_10.sm).
// Job numbers are converted from 1-indexed (file) to 0-indexed.
// Throws std::runtime_error on a missing file, malformed data or a multi-mode file.
RCPSP from_psplib(const std::string& filepath) {
    std::ifstream in(filepath);
    if (!in) throw std::runtime_error("could not open " + filepath);

    enum class Section { None, Precedence, Requests, Capacities };
    Section section = Section::None;

    int jobs = -1;
    int renewable = -1;
    std::vector<int> durations;
    std::vector<std::vector<int>> requests;
    std::vector<int> capacities;
    std::vector<std::pair<int, int>> precedence;
    std::vector<char> seen_prec, seen_req;
    std::vector<int> nums;

    auto need_jobs = [&] {
        if (jobs <= 0) throw std::runtime_error(filepath + ": data found before the 'jobs' line");
    };

    std::string line;
    while (std::getline(in, line)) {
        if (line.rfind("***", 0) == 0) { section = Section::None; continue; } // separator ends a section

        if (line.find("jobs (incl") != std::string::npos) {
            if (!int_after_colon(line, jobs) || jobs <= 0)
                throw std::runtime_error(filepath + ": could not read number of jobs");
            durations.assign(static_cast<std::size_t>(jobs), 0);
            requests.assign(static_cast<std::size_t>(jobs), {});
            seen_prec.assign(static_cast<std::size_t>(jobs), 0);
            seen_req.assign(static_cast<std::size_t>(jobs), 0);
            continue;
        }
        if (line.find("- renewable") != std::string::npos) { // note: "- nonrenewable" does not match
            if (!int_after_colon(line, renewable))
                throw std::runtime_error(filepath + ": could not read number of renewable resources");
            continue;
        }
        if (line.find("PRECEDENCE RELATIONS:") != std::string::npos) { section = Section::Precedence; continue; }
        if (line.find("REQUESTS/DURATIONS:") != std::string::npos) { section = Section::Requests; continue; }
        if (line.find("RESOURCEAVAILABILITIES:") != std::string::npos) { section = Section::Capacities; continue; }

        switch (section) {
        case Section::Precedence: {
            // jobnr #modes #successors successors...
            if (!parse_int_line(line, nums)) break; // header line
            need_jobs();
            if (nums.size() < 3) throw std::runtime_error(filepath + ": bad precedence line: " + line);
            const int job = nums[0] - 1;
            const int n_succ = nums[2];
            if (job < 0 || job >= jobs) throw std::runtime_error(filepath + ": job out of range: " + line);
            if (n_succ < 0 || nums.size() < 3 + static_cast<std::size_t>(n_succ))
                throw std::runtime_error(filepath + ": successor list too short: " + line);
            for (int k = 0; k < n_succ; ++k) {
                const int s = nums[3 + static_cast<std::size_t>(k)] - 1;
                if (s < 0 || s >= jobs) throw std::runtime_error(filepath + ": successor out of range: " + line);
                precedence.emplace_back(job, s);
            }
            seen_prec[static_cast<std::size_t>(job)] = 1;
            break;
        }
        case Section::Requests: {
            // jobnr mode duration R1 R2 ...
            if (!parse_int_line(line, nums)) break; // header / dashed separator
            need_jobs();
            if (nums.size() < 3) throw std::runtime_error(filepath + ": bad request line: " + line);
            const int job = nums[0] - 1;
            if (job < 0 || job >= jobs) throw std::runtime_error(filepath + ": job out of range: " + line);
            if (nums[1] != 1)
                throw std::runtime_error(filepath + ": multi-mode instances are not supported");
            if (renewable >= 0 && nums.size() != 3 + static_cast<std::size_t>(renewable))
                throw std::runtime_error(filepath + ": wrong number of resource columns: " + line);
            durations[static_cast<std::size_t>(job)] = nums[2];
            requests[static_cast<std::size_t>(job)].assign(nums.begin() + 3, nums.end());
            seen_req[static_cast<std::size_t>(job)] = 1;
            break;
        }
        case Section::Capacities: {
            // first all-integer line after the "R 1  R 2 ..." header
            if (!parse_int_line(line, nums)) break;
            capacities = nums;
            section = Section::None;
            break;
        }
        case Section::None:
            break;
        }
    }

    if (jobs <= 0) throw std::runtime_error(filepath + ": no 'jobs' line found");
    if (capacities.empty()) throw std::runtime_error(filepath + ": no resource availabilities found");
    if (renewable >= 0 && capacities.size() != static_cast<std::size_t>(renewable))
        throw std::runtime_error(filepath + ": capacities do not match number of renewable resources");
    for (std::size_t j = 0; j < static_cast<std::size_t>(jobs); ++j)
        if (!seen_prec[j] || !seen_req[j])
            throw std::runtime_error(filepath + ": job " + std::to_string(j + 1) + " is missing from the file");

    return RCPSP(jobs, durations, requests, capacities, precedence);
}


RCPSP reverse_problem(const RCPSP& p) {
    const int N = p.N;
    RCPSP q = p;   // copies N, task_time, resource_requests, capacities

    // Flip the arcs.
    for (auto& [u, v] : q.precs) std::swap(u, v);

    // Transpose the matrices: rev[j][i] = orig[i][j].
    for (int i = 0; i < N; ++i)
        for (int j = 0; j < N; ++j) {
            q.prec_mat[static_cast<std::size_t>(j) * N + i]    = p.prec_mat[static_cast<std::size_t>(i) * N + j];
            q.t_close_mat[static_cast<std::size_t>(j) * N + i] = p.t_close_mat[static_cast<std::size_t>(i) * N + j];
        }

    // Successors of i in the reversed problem are the predecessors of i in the original.
    std::swap(q.suc, q.pred);
    std::swap(q.dir_suc, q.dir_pred);
    return q;
}


bool RCPSP::add_precedence_relation(std::vector<int> &prec, bool track) {
    /* adds a single precedence relation to the graph. returns false if the precedence constraint was invalid*/
    //assuming one indexed precedence relation
    int parent = prec[0];
    int child = prec[1];
    //Check against existing precedence relations
    if ((t_close_mat[parent*N + child])||(t_close_mat[child*N + parent])) return false;
    if (track) {
        added_edges_.push_back(parent);
        added_edges_.push_back(child);
    }

    add_relation(parent, child, false);
    //Get rows that need to be updated for the matrix
    std::vector<int> upstream = pred[parent];
    upstream.push_back(parent);
    std::vector<int> downstream = suc[child];
    downstream.push_back(child);
    std::vector<int> new_relations;

    for (int a : upstream) {
        for (int b : downstream) {
            if (a!=b) {
                if (t_close_mat[a * N + b] ==0) {
                    if (track){
                        flipped_.push_back(a);
                        flipped_.push_back(b);
                    }

                    t_close_mat[a * N + b] = 1;
                }

            }


        }
    }

    update_prec_and_suc(downstream, upstream);
    return true;
}

void RCPSP::update_prec_and_suc(const std::vector<int>& new_pred, const std::vector<int>& new_suc) {
    // new_pred: nodes whose pred lists need updating (child and its successors)
    // new_suc:  nodes whose suc lists need updating (parent and its predecessors)

    for (int node : new_pred) {
        pred[node].clear();
        for (int i = 0; i < N; ++i) {
            if (t_close_mat[i * N + node]) {
                pred[node].push_back(i);
            }
        }
    }

    for (int node : new_suc) {
        suc[node].clear();
        for (int j = 0; j < N; ++j) {
            if (t_close_mat[node * N + j]) {
                suc[node].push_back(j);
            }
        }
    }
}

// erase the last occurrence of x; returns false if absent
static bool erase_last(std::vector<int>& vec, int x) {
    auto it = std::find(vec.rbegin(), vec.rend(), x);
    if (it == vec.rend()) return false;
    vec.erase(std::next(it).base());   // reverse_iterator -> forward iterator
    return true;
}

//Removes a relation and optionally repairs the transitive closure, suc and pred matrix
void RCPSP::remove_relation(int u, int v, bool reverse, bool calc_t_close) {
    if (reverse) std::swap(u, v);

    if (u < 0 || u > N-1 || v < 0 || v > N-1) {
        std::cerr << "Invalid precedence pair (" << u << ", " << v
                  << "). Assuming 0-indexed.\n";
        return;
    }

    // search precedence_relations from the back (most recent edges first)
    bool found = false;
    for (int i = (int)precs.size() - 1; i >= 0; --i) {
        if (precs[i].first == u && precs[i].second == v) {
            prec_mat[u * N + v] = 0;
            precs.erase(precs.begin() + i);
            found = true;
            break;
        }
    }
    if (!found) return;   // edge was never added; don't touch the other structures

    erase_last(dir_suc[u], v);
    erase_last(dir_pred[v], u);
    if (calc_t_close) {
        t_close_mat = transitive_closure(prec_mat, N);
        suc = all_successors(t_close_mat, N);
        pred = all_predecessors(t_close_mat, N);
    }

}



void RCPSP::reset_added_relations() {
    /*undues the added precedence relations from add_precedence_relations */
    for (int i = (int)added_edges_.size() - 2; i >= 0; i -= 2) {
        int a = added_edges_[i], b = added_edges_[i+1];
        remove_relation(a, b, false);
    }

    for (int i = (int)flipped_.size() - 2; i >= 0; i -= 2) {   // reverse order
        int a = flipped_[i], b = flipped_[i+1];
        t_close_mat[a * N + b] = 0;
        erase_last(pred[b], a);
        erase_last(suc[a], b);
    }

    clear_tracking();
}
void RCPSP::clear_tracking() {
    flipped_.clear();
    added_edges_.clear();
}

void RCPSP::set_tt(const int task, const int time) {
    task_time[task] = time;
}


int RCPSP::get_tt(const int task) const {

    return task_time[task];

}


struct PredCount {
    std::vector<int> no_pred;
    std::vector<int> pred_counts;
};

PredCount get_pred_counts(const std::vector<std::vector<int>>& dir_preds) {
    std::vector<int> no_pred;
    std::vector<int> pred_counts(dir_preds.size(), 0);
    no_pred.reserve(dir_preds.size());

    for (int i=0; i < dir_preds.size(); i++) {

        if (dir_preds[i].size() == 0) {
            no_pred.push_back(i);
        }
        else {
            pred_counts[i] = dir_preds[i].size();
        }


    }
    return PredCount{no_pred, pred_counts};
}

std::vector<int>get_topo_sort(const std::vector<std::vector<int>>& dir_preds, const std::vector<std::vector<int>>& dir_sucs) {
    //Returns index-> topological order value-> task
    std::vector<int> topo_sort;
    topo_sort.reserve(dir_preds.size());
    PredCount preds = get_pred_counts(dir_preds);
    while (!preds.no_pred.empty()) {
        int task = preds.no_pred.back();
        preds.no_pred.pop_back();
        topo_sort.push_back(task);
        for (const int suc: dir_sucs[task]) {
            preds.pred_counts[suc]--;
            if (preds.pred_counts[suc] == 0) {
                preds.no_pred.push_back(suc);
            }
        }
    }
    if (topo_sort.size() != dir_preds.size()) {
        throw std::runtime_error("Graph contains a cycle.");
    }
    return topo_sort;

}

static std::vector<int> sorted_copy(std::vector<int> v) {
    std::sort(v.begin(), v.end());
    return v;
}


// Throws std::invalid_argument on the first error found.
// Returns warnings (redundant precedence edges) unless redundant_is_error is true,
// in which case those throw as well.
std::vector<std::string> validate_problem(const RCPSP& p, bool redundant_is_error) {
    std::vector<std::string> warnings;
    auto fail = [](const std::string& msg) {
        throw std::invalid_argument("validate_problem: " + msg);
    };
    using std::to_string;

    const int N = p.N;
    if (N <= 0) fail("N must be positive");
    const std::size_t n = static_cast<std::size_t>(N);
    const std::size_t R = p.capacities.size();
    auto idx = [n](int i, int j) { return static_cast<std::size_t>(i) * n + static_cast<std::size_t>(j); };

    // ---- 1. Sizes ----
    if (p.task_time.size() != n || p.resource_requests.size() != n)
        fail("task_time / resource_requests size does not match N");
    for (const auto& row : p.resource_requests)
        if (row.size() != R) fail("a resource_requests row does not match capacities.size()");
    if (p.prec_mat.size() != n * n || p.t_close_mat.size() != n * n || p.incompat.size() != n * n)
        fail("prec_mat / t_close_mat / incompat is not N*N");
    if (p.dir_suc.size() != n || p.dir_pred.size() != n || p.suc.size() != n || p.pred.size() != n)
        fail("dir_suc / dir_pred / suc / pred is not size N");

    // ---- 2. Resources ----
    for (std::size_t k = 0; k < R; ++k)
        if (p.capacities[k] < 0) fail("negative capacity for resource " + to_string(k));

    for (int i = 0; i < N; ++i) {
        if (p.task_time[i] < 0) fail("task " + to_string(i) + " has negative duration");
        for (std::size_t k = 0; k < R; ++k) {
            const int r = p.resource_requests[i][k];
            const std::string where = "task " + to_string(i) + ", resource " + to_string(k);
            if (r < 0) fail("negative request: " + where);
            if (r > p.capacities[k]) fail("request exceeds capacity: " + where);
            if (r > 0 && p.task_time[i] == 0) fail("zero-duration task with nonzero request: " + where);
        }
    }

    // ---- 3. precs: range, self-loops, duplicates (and build expected adjacency lists) ----
    std::vector<char> seen(n * n, 0);
    std::vector<std::vector<int>> exp_suc(n), exp_pred(n);
    for (const auto& [u, v] : p.precs) {
        const std::string e = "(" + to_string(u) + ", " + to_string(v) + ")";
        if (u < 0 || u >= N || v < 0 || v >= N) fail("precedence out of range: " + e);
        if (u == v) fail("self-precedence: " + e);
        if (seen[idx(u, v)]) fail("duplicate precedence: " + e);
        seen[idx(u, v)] = 1;
        exp_suc[u].push_back(v);
        exp_pred[v].push_back(u);
    }

    // ---- 4. prec_mat, dir_suc, dir_pred agree with precs ----
    for (int i = 0; i < N; ++i) {
        for (int j = 0; j < N; ++j)
            if ((p.prec_mat[idx(i, j)] != 0) != (seen[idx(i, j)] != 0))
                fail("prec_mat disagrees with precs at (" + to_string(i) + ", " + to_string(j) + ")");
        if (sorted_copy(p.dir_suc[i]) != sorted_copy(exp_suc[i]))
            fail("dir_suc[" + to_string(i) + "] disagrees with precs");
        if (sorted_copy(p.dir_pred[i]) != sorted_copy(exp_pred[i]))
            fail("dir_pred[" + to_string(i) + "] disagrees with precs");
    }

    // ---- 5. Cycles (a task reaching itself in the fresh closure) ----
    const std::vector<int> closure = transitive_closure(p.prec_mat, N);
    for (int i = 0; i < N; ++i)
        if (closure[idx(i, i)]) fail("task " + to_string(i) + " lies on a precedence cycle");

    // ---- 6. Stored closure, suc and pred match the fresh closure ----
    // (Both being equal to the closure-derived lists also means suc and pred match each other.)
    for (int i = 0; i < N; ++i)
        for (int j = 0; j < N; ++j)
            if (p.t_close_mat[idx(i, j)] != closure[idx(i, j)])
                fail("t_close_mat is stale at (" + to_string(i) + ", " + to_string(j) + ")");

    const auto ref_suc = all_successors(closure, N);
    const auto ref_pred = all_predecessors(closure, N);
    for (int i = 0; i < N; ++i) {
        if (sorted_copy(p.suc[i]) != sorted_copy(ref_suc[i]))
            fail("suc[" + to_string(i) + "] does not match the transitive closure");
        if (sorted_copy(p.pred[i]) != sorted_copy(ref_pred[i]))
            fail("pred[" + to_string(i) + "] does not match the transitive closure");
    }

    // ---- 7. Redundant edges: u->v also reachable via some w ----
    for (const auto& [u, v] : p.precs) {
        for (int w = 0; w < N; ++w) {
            if (w != u && w != v && closure[idx(u, w)] && closure[idx(w, v)] && v != p.N-1) {
                const std::string msg = "redundant precedence (" + to_string(u) + ", " + to_string(v) +
                                        ") is implied via task " + to_string(w);
                if (redundant_is_error) fail(msg);
                warnings.push_back(msg);
                break;
            }
        }
    }

    // ---- 8. incompat: symmetric and matches the resources ----
    for (int i = 0; i < N; ++i)
        for (int j = i + 1; j < N; ++j) {
            const bool a = p.incompat[idx(i, j)] != 0;
            const bool b = p.incompat[idx(j, i)] != 0;
            if (a != b) fail("incompat is not symmetric at (" + to_string(i) + ", " + to_string(j) + ")");
            if (a != resource_incompatible(p, i, j))
                fail("incompat is stale at (" + to_string(i) + ", " + to_string(j) + ")");
        }

    return warnings;
}
