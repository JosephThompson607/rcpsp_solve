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
      precedence_relations(jobs * jobs, 0), dir_suc(jobs), dir_pred(jobs)
{



    std::vector<std::vector<char>> closure(N, std::vector<char>(N, 0));
    for (const auto& [u, v] : precedence_constraints) add_relation(u,v, false);


    // Transitive closure (Warshall); column sums = number of transitive predecessors.
    t_close_mat = transitive_closure(precedence_relations, N);
    suc = all_successors(t_close_mat, N);
    pred = all_predecessors(t_close_mat, N);

}

void RCPSP::add_relation(int u, int v, bool reverse) {
    if (reverse) std::swap(u, v);

    if (u < 0 || u > N-1 || v < 0 || v > N-1) {
        std::cerr << "Invalid precedence pair (" << u << ", " << v
                  << "). Assuming 0-indexed.\n";
        return;
    }

    precs.emplace_back(u, v);
    precedence_relations[u * N + (v )] = 1;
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
                std::cout << precedence_relations[i * N + j] << " ";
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
            q.precedence_relations[static_cast<std::size_t>(j) * N + i]    = p.precedence_relations[static_cast<std::size_t>(i) * N + j];
            q.t_close_mat[static_cast<std::size_t>(j) * N + i] = p.t_close_mat[static_cast<std::size_t>(i) * N + j];
        }

    // Successors of i in the reversed problem are the predecessors of i in the original.
    std::swap(q.suc, q.pred);
    std::swap(q.dir_suc, q.dir_pred);
    return q;
}


bool RCPSP::add_precedence_relation(std::vector<int> prec, bool track) {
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
            precedence_relations[u * N + v] = 0;
            precs.erase(precs.begin() + i);
            found = true;
            break;
        }
    }
    if (!found) return;   // edge was never added; don't touch the other structures

    erase_last(dir_suc[u], v);
    erase_last(dir_pred[v], u);
    if (calc_t_close) {
        t_close_mat = transitive_closure(precedence_relations, N);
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

