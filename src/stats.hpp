#pragma once

#include "log_entry.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <ostream>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace logstat {

using Ranking = std::vector<std::pair<std::string, std::size_t>>;

// Accumulates totals over many log entries.
class Stats {
public:
    void add(const LogEntry& entry);
    void add_malformed() { ++malformed_; }

    std::size_t requests() const { return requests_; }
    std::size_t malformed() const { return malformed_; }
    std::size_t unique_ips() const { return ips_.size(); }
    std::uint64_t total_bytes() const { return bytes_; }
    std::size_t errors() const { return status_classes_[4] + status_classes_[5]; }

    // Requests per status class, indexed 1..5 (1xx..5xx).
    const std::array<std::size_t, 6>& status_classes() const { return status_classes_; }
    const std::array<std::size_t, 24>& hours() const { return hours_; }
    const std::map<std::string, std::size_t>& methods() const { return methods_; }

    // Highest counts first; ties are broken alphabetically so output is stable.
    Ranking top_paths(std::size_t n) const { return top(paths_, n); }
    Ranking top_ips(std::size_t n) const { return top(ip_counts_, n); }
    Ranking top_error_paths(std::size_t n) const { return top(error_paths_, n); }

private:
    static Ranking top(const std::unordered_map<std::string, std::size_t>& counts, std::size_t n);

    std::size_t requests_ = 0;
    std::size_t malformed_ = 0;
    std::uint64_t bytes_ = 0;
    std::array<std::size_t, 6> status_classes_{};
    std::array<std::size_t, 24> hours_{};
    std::map<std::string, std::size_t> methods_;
    std::unordered_set<std::string> ips_;
    std::unordered_map<std::string, std::size_t> ip_counts_;
    std::unordered_map<std::string, std::size_t> paths_;
    std::unordered_map<std::string, std::size_t> error_paths_;
};

void print_text(std::ostream& out, const Stats& stats, std::size_t top_n);
void print_json(std::ostream& out, const Stats& stats, std::size_t top_n);

// Formats a byte count as e.g. "1.5 MB".
std::string human_bytes(std::uint64_t bytes);

// Escapes a string for inclusion in JSON output.
std::string json_escape(const std::string& s);

} // namespace logstat
