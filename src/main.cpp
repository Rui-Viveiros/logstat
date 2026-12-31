#include "log_entry.hpp"
#include "stats.hpp"

#include <charconv>
#include <fstream>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

namespace {

constexpr const char* kVersion = "1.0.0";

void print_usage(std::ostream& out) {
    out << "Usage: logstat [options] [FILE...]\n"
           "\n"
           "Summarise web server access logs (Common or Combined Log Format).\n"
           "Reads standard input when no FILE is given, or when FILE is '-'.\n"
           "\n"
           "Options:\n"
           "  -n, --top N     how many entries to show in each ranking (default 10)\n"
           "  -j, --json      print the report as JSON\n"
           "  -s, --strict    exit with status 2 if any line is malformed\n"
           "  -h, --help      show this help\n"
           "  -v, --version   show the version\n";
}

void consume(std::istream& in, logstat::Stats& stats) {
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty()) {
            continue;
        }
        if (auto entry = logstat::parse_line(line)) {
            stats.add(*entry);
        } else {
            stats.add_malformed();
        }
    }
}

} // namespace

int main(int argc, char** argv) {
    std::size_t top_n = 10;
    bool json = false;
    bool strict = false;
    std::vector<std::string> files;

    for (int i = 1; i < argc; ++i) {
        const std::string_view arg = argv[i];
        if (arg == "-h" || arg == "--help") {
            print_usage(std::cout);
            return 0;
        }
        if (arg == "-v" || arg == "--version") {
            std::cout << "logstat " << kVersion << '\n';
            return 0;
        }
        if (arg == "-j" || arg == "--json") {
            json = true;
        } else if (arg == "-s" || arg == "--strict") {
            strict = true;
        } else if (arg == "-n" || arg == "--top") {
            if (i + 1 >= argc) {
                std::cerr << "logstat: " << arg << " needs a number\n";
                return 1;
            }
            const std::string_view value = argv[++i];
            const auto [ptr, ec] = std::from_chars(value.data(), value.data() + value.size(), top_n);
            if (ec != std::errc{} || ptr != value.data() + value.size() || top_n == 0) {
                std::cerr << "logstat: invalid number for " << arg << ": " << value << '\n';
                return 1;
            }
        } else if (arg.size() > 1 && arg[0] == '-' && arg != "-") {
            std::cerr << "logstat: unknown option " << arg << "\n\n";
            print_usage(std::cerr);
            return 1;
        } else {
            files.emplace_back(arg);
        }
    }

    logstat::Stats stats;
    if (files.empty()) {
        files.emplace_back("-");
    }
    for (const auto& file : files) {
        if (file == "-") {
            consume(std::cin, stats);
            continue;
        }
        std::ifstream in(file);
        if (!in) {
            std::cerr << "logstat: cannot open " << file << '\n';
            return 1;
        }
        consume(in, stats);
    }

    if (json) {
        logstat::print_json(std::cout, stats, top_n);
    } else {
        logstat::print_text(std::cout, stats, top_n);
    }
    return (strict && stats.malformed() > 0) ? 2 : 0;
}
