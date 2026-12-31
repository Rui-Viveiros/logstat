#include "stats.hpp"

#include <algorithm>
#include <cstdio>
#include <iomanip>

namespace logstat {

void Stats::add(const LogEntry& e) {
    ++requests_;
    bytes_ += e.bytes;
    ++status_classes_[static_cast<std::size_t>(e.status / 100)];
    ++hours_[static_cast<std::size_t>(e.hour)];
    ++methods_[e.method];
    ips_.insert(e.ip);
    ++ip_counts_[e.ip];
    ++paths_[e.path];
    if (e.status >= 400) {
        ++error_paths_[e.path];
    }
}

Ranking Stats::top(const std::unordered_map<std::string, std::size_t>& counts, std::size_t n) {
    Ranking ranked(counts.begin(), counts.end());
    std::sort(ranked.begin(), ranked.end(), [](const auto& a, const auto& b) {
        return a.second != b.second ? a.second > b.second : a.first < b.first;
    });
    if (ranked.size() > n) {
        ranked.resize(n);
    }
    return ranked;
}

std::string human_bytes(std::uint64_t bytes) {
    static constexpr const char* units[] = {"B", "KB", "MB", "GB", "TB"};
    double value = static_cast<double>(bytes);
    std::size_t unit = 0;
    while (value >= 1024.0 && unit < 4) {
        value /= 1024.0;
        ++unit;
    }
    char buf[32];
    if (unit == 0) {
        std::snprintf(buf, sizeof buf, "%llu B", static_cast<unsigned long long>(bytes));
    } else {
        std::snprintf(buf, sizeof buf, "%.1f %s", value, units[unit]);
    }
    return buf;
}

std::string json_escape(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 2);
    for (const unsigned char c : s) {
        switch (c) {
        case '"': out += "\\\""; break;
        case '\\': out += "\\\\"; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break;
        default:
            if (c < 0x20) {
                char buf[8];
                std::snprintf(buf, sizeof buf, "\\u%04x", c);
                out += buf;
            } else {
                out.push_back(static_cast<char>(c));
            }
        }
    }
    return out;
}

namespace {

void print_ranking(std::ostream& out, const char* title, const Ranking& ranking) {
    out << '\n' << title << '\n';
    if (ranking.empty()) {
        out << "  (none)\n";
        return;
    }
    for (const auto& [name, count] : ranking) {
        out << "  " << std::setw(8) << count << "  " << name << '\n';
    }
}

void json_ranking(std::ostream& out, const char* key, const Ranking& ranking, const char* label) {
    out << "  \"" << key << "\": [";
    for (std::size_t i = 0; i < ranking.size(); ++i) {
        out << (i ? ", " : "") << "{\"" << label << "\": \"" << json_escape(ranking[i].first)
            << "\", \"count\": " << ranking[i].second << '}';
    }
    out << ']';
}

} // namespace

void print_text(std::ostream& out, const Stats& s, std::size_t top_n) {
    out << "Requests      " << s.requests() << '\n'
        << "Malformed     " << s.malformed() << '\n'
        << "Unique IPs    " << s.unique_ips() << '\n'
        << "Data sent     " << human_bytes(s.total_bytes()) << '\n';

    out << "\nStatus codes\n";
    const auto& classes = s.status_classes();
    for (std::size_t c = 1; c <= 5; ++c) {
        if (classes[c] == 0) {
            continue;
        }
        const double pct = s.requests() ? 100.0 * static_cast<double>(classes[c]) / static_cast<double>(s.requests()) : 0.0;
        out << "  " << c << "xx  " << std::setw(8) << classes[c] << "  " << std::fixed << std::setprecision(1) << pct << "%\n";
    }

    out << "\nMethods\n";
    for (const auto& [method, count] : s.methods()) {
        out << "  " << std::setw(8) << count << "  " << method << '\n';
    }

    print_ranking(out, "Top paths", s.top_paths(top_n));
    print_ranking(out, "Top IPs", s.top_ips(top_n));
    print_ranking(out, "Top paths with 4xx/5xx errors", s.top_error_paths(top_n));

    // A small text histogram of traffic by hour of day.
    out << "\nRequests by hour\n";
    const auto& hours = s.hours();
    const std::size_t peak = *std::max_element(hours.begin(), hours.end());
    for (std::size_t h = 0; h < 24; ++h) {
        const std::size_t width = peak ? (hours[h] * 40 + peak - 1) / peak : 0;
        out << "  " << std::setw(2) << std::setfill('0') << h << std::setfill(' ') << "  "
            << std::setw(8) << hours[h] << "  " << std::string(width, '#') << '\n';
    }
}

void print_json(std::ostream& out, const Stats& s, std::size_t top_n) {
    out << "{\n"
        << "  \"requests\": " << s.requests() << ",\n"
        << "  \"malformed\": " << s.malformed() << ",\n"
        << "  \"unique_ips\": " << s.unique_ips() << ",\n"
        << "  \"bytes\": " << s.total_bytes() << ",\n";

    out << "  \"status_classes\": {";
    const auto& classes = s.status_classes();
    for (std::size_t c = 1; c <= 5; ++c) {
        out << (c > 1 ? ", " : "") << '"' << c << "xx\": " << classes[c];
    }
    out << "},\n";

    out << "  \"methods\": {";
    bool first = true;
    for (const auto& [method, count] : s.methods()) {
        out << (first ? "" : ", ") << '"' << json_escape(method) << "\": " << count;
        first = false;
    }
    out << "},\n";

    out << "  \"hours\": [";
    for (std::size_t h = 0; h < 24; ++h) {
        out << (h ? ", " : "") << s.hours()[h];
    }
    out << "],\n";

    json_ranking(out, "top_paths", s.top_paths(top_n), "path");
    out << ",\n";
    json_ranking(out, "top_ips", s.top_ips(top_n), "ip");
    out << ",\n";
    json_ranking(out, "top_error_paths", s.top_error_paths(top_n), "path");
    out << "\n}\n";
}

} // namespace logstat
