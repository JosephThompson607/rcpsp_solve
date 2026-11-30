//
// Created by Joseph Thompson on 2026-11-22.
//

#include "Schedule.h"
#include <algorithm>
#include <chrono>
#include <cstddef>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>
#include "RCPSP.h"

void Schedule::print(bool show_starts) const {
    std::ostringstream lb_text;
    lb_text << lb << " (" << lb_source << ")";

    std::string gap_text;
    if (lb > 0) {
        std::ostringstream g;
        g << std::fixed << std::setprecision(2) << 100.0 * (makespan - lb) / lb << "%";
        if (makespan == lb) g << " (optimal)";
        if (makespan < lb) g << " (makespan is below the lower bound!)";
        gap_text = g.str();
    } else {
        gap_text = "n/a";
    }

    std::cout << "Method:      " << method << '\n'
              << "Makespan:    " << makespan << '\n'
              << "Lower bound: " << lb_text.str() << '\n'
              << "Gap:         " << gap_text << '\n'
              << "Run time:    " << elapsed_ms.count() << " ms\n";

    if (show_starts) {
        std::cout << "Start times:";
        for (std::size_t i = 0; i < starts.size(); ++i) {
            if (i % 10 == 0) std::cout << "\n ";
            std::cout << " t" << i << "=" << starts[i];
        }
        std::cout << '\n';
    }
}

bool validate_schedule(const RCPSP& p, const Schedule& s) {
    constexpr int kMaxReports = 20;
    int violations = 0;
    auto report = [&](const std::string& msg) {
        if (++violations <= kMaxReports) std::cerr << "Invalid schedule: " << msg << '\n';
    };
    auto finish_report = [&] {
        if (violations > kMaxReports)
            std::cerr << "... and " << (violations - kMaxReports) << " more violations\n";
        return violations == 0;
    };

    // --- structure: nothing else can be checked if this is wrong ---
    const auto n = static_cast<std::size_t>(p.N);
    if (p.N < 0 || p.task_time.size() != n || p.resource_requests.size() != n) {
        std::cerr << "Invalid instance: task_time / resource_requests size does not match N\n";
        return false;
    }
    for (const auto& row : p.resource_requests)
        if (row.size() != p.capacities.size()) {
            std::cerr << "Invalid instance: a resource_requests row does not match capacities.size()\n";
            return false;
        }
    if (s.starts.size() != n) {
        std::cerr << "Invalid schedule: starts has " << s.starts.size() << " entries, expected " << n << '\n';
        return false;
    }

    // --- start times and the real makespan ---
    int latest_finish = 0;
    for (std::size_t i = 0; i < n; ++i) {
        if (s.starts[i] < 0)
            report("task " + std::to_string(i) + " has a negative start time (" + std::to_string(s.starts[i]) + ")");
        latest_finish = std::max(latest_finish, s.starts[i] + p.task_time[i]);
    }

    // --- precedence ---
    for (const auto& [u, v] : p.precs) {
        if (u < 0 || u >= p.N || v < 0 || v >= p.N) {
            report("precedence pair (" + std::to_string(u) + ", " + std::to_string(v) + ") is out of range");
            continue;
        }
        const int u_finish = s.starts[static_cast<std::size_t>(u)] + p.task_time[static_cast<std::size_t>(u)];
        const int v_start = s.starts[static_cast<std::size_t>(v)];
        if (v_start < u_finish)
            report("precedence (" + std::to_string(u) + " -> " + std::to_string(v) + "): task " + std::to_string(v) +
                   " starts at " + std::to_string(v_start) + " but task " + std::to_string(u) +
                   " finishes at " + std::to_string(u_finish));
    }

    // --- resources: sweep over start/finish events ---
    struct Event {
        int time;
        std::size_t task;
        bool acquire;
    };
    std::vector<Event> events;
    events.reserve(2 * n);
    for (std::size_t i = 0; i < n; ++i) {
        if (p.task_time[i] <= 0) continue; // occupies no time, uses no resources
        events.push_back({s.starts[i], i, true});
        events.push_back({s.starts[i] + p.task_time[i], i, false});
    }
    std::sort(events.begin(), events.end(), [](const Event& a, const Event& b) {
        if (a.time != b.time) return a.time < b.time;
        return a.acquire < b.acquire; // releases first: intervals are half-open [start, finish)
    });

    std::vector<long long> usage(p.capacities.size(), 0);
    for (std::size_t e = 0; e < events.size();) {
        const int t = events[e].time;
        for (; e < events.size() && events[e].time == t; ++e) {
            const int sign = events[e].acquire ? 1 : -1;
            for (std::size_t k = 0; k < usage.size(); ++k)
                usage[k] += sign * p.resource_requests[events[e].task][k];
        }
        for (std::size_t k = 0; k < usage.size(); ++k)
            if (usage[k] > p.capacities[k])
                report("resource " + std::to_string(k) + " over capacity at time " + std::to_string(t) +
                       " (usage " + std::to_string(usage[k]) + ", capacity " + std::to_string(p.capacities[k]) + ")");
    }

    // --- reported makespan ---
    if (s.makespan != latest_finish)
        report("makespan field is " + std::to_string(s.makespan) + " but the latest finish time is " +
               std::to_string(latest_finish));

    return finish_report();
}


Schedule reverse_schedule(const RCPSP& original, const Schedule& rev) {
    Schedule s;
    s.makespan = rev.makespan;
    s.starts.resize(original.N);
    for (int i = 0; i < original.N; ++i)
        s.starts[i] = rev.makespan - rev.starts[i] - original.task_time[i];
    return s;
}
