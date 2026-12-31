// A minimal test runner: no external framework, so the project builds anywhere with a C++17 compiler.
#include "../src/log_entry.hpp"
#include "../src/stats.hpp"

#include <functional>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace {

int failures = 0;
int checks = 0;

#define CHECK(expr)                                                                       \
    do {                                                                                  \
        ++checks;                                                                         \
        if (!(expr)) {                                                                    \
            ++failures;                                                                   \
            std::cerr << "  FAIL " << __FILE__ << ':' << __LINE__ << "  " #expr << '\n'; \
        }                                                                                 \
    } while (0)

using logstat::parse_line;

struct Test {
    const char* name;
    std::function<void()> fn;
};

std::vector<Test> tests = {
    {"parses Common Log Format", [] {
         auto e = parse_line(R"(127.0.0.1 - frank [10/Oct/2000:13:55:36 -0700] "GET /apache_pb.gif HTTP/1.0" 200 2326)");
         CHECK(e.has_value());
         CHECK(e->ip == "127.0.0.1");
         CHECK(e->user == "frank");
         CHECK(e->hour == 13);
         CHECK(e->method == "GET");
         CHECK(e->path == "/apache_pb.gif");
         CHECK(e->status == 200);
         CHECK(e->bytes == 2326);
         CHECK(e->referrer.empty());
     }},
    {"parses Combined Log Format", [] {
         auto e = parse_line(R"L(10.0.0.5 - - [01/Jan/2026:08:01:02 +0000] "POST /api/login HTTP/1.1" 401 52 "https://example.com/" "Mozilla/5.0 (X11; Linux)")L");
         CHECK(e.has_value());
         CHECK(e->user.empty());
         CHECK(e->method == "POST");
         CHECK(e->status == 401);
         CHECK(e->referrer == "https://example.com/");
         CHECK(e->user_agent == "Mozilla/5.0 (X11; Linux)");
     }},
    {"strips query strings", [] {
         auto e = parse_line(R"(1.2.3.4 - - [01/Jan/2026:00:00:00 +0000] "GET /search?q=c%2B%2B&page=2 HTTP/1.1" 200 10)");
         CHECK(e.has_value());
         CHECK(e->path == "/search");
     }},
    {"treats '-' size as zero bytes", [] {
         auto e = parse_line(R"(1.2.3.4 - - [01/Jan/2026:23:59:59 +0000] "HEAD / HTTP/1.1" 304 -)");
         CHECK(e.has_value());
         CHECK(e->bytes == 0);
         CHECK(e->hour == 23);
     }},
    {"handles escaped quotes in user agent", [] {
         auto e = parse_line(R"(1.2.3.4 - - [01/Jan/2026:12:00:00 +0000] "GET / HTTP/1.1" 200 5 "-" "bot \"v2\"")");
         CHECK(e.has_value());
         CHECK(e->user_agent == "bot \"v2\"");
     }},
    {"ignores trailing CR", [] {
         auto e = parse_line("1.2.3.4 - - [01/Jan/2026:12:00:00 +0000] \"GET / HTTP/1.1\" 200 5\r");
         CHECK(e.has_value());
         CHECK(e->bytes == 5);
     }},
    {"rejects malformed lines", [] {
         CHECK(!parse_line(""));
         CHECK(!parse_line("garbage"));
         CHECK(!parse_line(R"(1.2.3.4 - - 01/Jan/2026:12:00:00 "GET / HTTP/1.1" 200 5)"));     // no brackets
         CHECK(!parse_line(R"(1.2.3.4 - - [01/Jan/2026:12:00:00 +0000] "GET / HTTP/1.1 200 5)")); // open quote
         CHECK(!parse_line(R"(1.2.3.4 - - [01/Jan/2026:12:00:00 +0000] "GET / HTTP/1.1" abc 5)"));
         CHECK(!parse_line(R"(1.2.3.4 - - [01/Jan/2026:12:00:00 +0000] "GET / HTTP/1.1" 999 5)"));
         CHECK(!parse_line(R"(1.2.3.4 - - [01/Jan/2026:25:00:00 +0000] "GET / HTTP/1.1" 200 5)"));
         CHECK(!parse_line(R"(1.2.3.4 - - [01/Jan/2026:12:00:00 +0000] "GET / HTTP/1.1" 200 12x)"));
     }},
    {"aggregates statistics", [] {
         logstat::Stats s;
         const char* lines[] = {
             R"(1.1.1.1 - - [01/Jan/2026:09:00:00 +0000] "GET / HTTP/1.1" 200 100)",
             R"(1.1.1.1 - - [01/Jan/2026:09:10:00 +0000] "GET /about HTTP/1.1" 200 200)",
             R"(2.2.2.2 - - [01/Jan/2026:10:00:00 +0000] "GET / HTTP/1.1" 404 0)",
             R"(3.3.3.3 - - [01/Jan/2026:10:30:00 +0000] "POST /api HTTP/1.1" 500 50)",
         };
         for (const char* l : lines) {
             s.add(*parse_line(l));
         }
         s.add_malformed();
         CHECK(s.requests() == 4);
         CHECK(s.malformed() == 1);
         CHECK(s.unique_ips() == 3);
         CHECK(s.total_bytes() == 350);
         CHECK(s.status_classes()[2] == 2);
         CHECK(s.status_classes()[4] == 1);
         CHECK(s.status_classes()[5] == 1);
         CHECK(s.errors() == 2);
         CHECK(s.hours()[9] == 2);
         CHECK(s.hours()[10] == 2);
         CHECK(s.methods().at("GET") == 3);

         auto paths = s.top_paths(1);
         CHECK(paths.size() == 1);
         CHECK(paths[0].first == "/");
         CHECK(paths[0].second == 2);

         auto ips = s.top_ips(10);
         CHECK(ips.size() == 3);
         CHECK(ips[0].first == "1.1.1.1");
         CHECK(ips[1].first == "2.2.2.2"); // tie broken alphabetically

         auto errors = s.top_error_paths(10);
         CHECK(errors.size() == 2);
         CHECK(errors[0].first == "/");
     }},
    {"formats bytes for humans", [] {
         CHECK(logstat::human_bytes(0) == "0 B");
         CHECK(logstat::human_bytes(1023) == "1023 B");
         CHECK(logstat::human_bytes(1536) == "1.5 KB");
         CHECK(logstat::human_bytes(5ull * 1024 * 1024) == "5.0 MB");
     }},
    {"escapes JSON strings", [] {
         CHECK(logstat::json_escape(R"(a"b\c)") == R"(a\"b\\c)");
         CHECK(logstat::json_escape("line\nbreak") == "line\\nbreak");
         CHECK(logstat::json_escape(std::string("\x01", 1)) == "\\u0001");
     }},
    {"prints a JSON report", [] {
         logstat::Stats s;
         s.add(*parse_line(R"(1.1.1.1 - - [01/Jan/2026:09:00:00 +0000] "GET /x HTTP/1.1" 200 1)"));
         std::ostringstream out;
         logstat::print_json(out, s, 5);
         const std::string json = out.str();
         CHECK(json.find("\"requests\": 1") != std::string::npos);
         CHECK(json.find("{\"path\": \"/x\", \"count\": 1}") != std::string::npos);
         CHECK(json.find("\"2xx\": 1") != std::string::npos);
     }},
};

} // namespace

int main() {
    for (const auto& t : tests) {
        const int before = failures;
        t.fn();
        std::cout << (failures == before ? "ok    " : "FAIL  ") << t.name << '\n';
    }
    std::cout << '\n' << checks << " checks, " << failures << " failed\n";
    return failures == 0 ? 0 : 1;
}
