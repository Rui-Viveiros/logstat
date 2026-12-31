#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace logstat {

// One request from an access log in Common Log Format or Combined Log Format:
//   127.0.0.1 - frank [10/Oct/2000:13:55:36 -0700] "GET /index.html HTTP/1.0" 200 2326 "ref" "agent"
struct LogEntry {
    std::string ip;
    std::string user;
    int hour = 0;           // 0-23, taken from the timestamp
    std::string method;     // GET, POST, ...
    std::string path;       // query string removed
    int status = 0;         // HTTP status code
    std::uint64_t bytes = 0; // "-" in the log counts as 0
    std::string referrer;   // empty when the log uses Common Log Format
    std::string user_agent; // empty when the log uses Common Log Format
};

// Parses one log line. Returns std::nullopt if the line is malformed.
std::optional<LogEntry> parse_line(std::string_view line);

} // namespace logstat
