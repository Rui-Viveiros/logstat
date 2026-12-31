# logstat

[![CI](https://github.com/Rui-Viveiros/logstat/actions/workflows/ci.yml/badge.svg)](https://github.com/Rui-Viveiros/logstat/actions/workflows/ci.yml)

A fast, dependency-free command-line tool that summarises web server access logs. Point it at an Nginx or Apache log and it tells you how much traffic you had, where it came from, which pages are popular and which ones are failing.

Written in C++17 with only the standard library.

```text
$ logstat --top 5 samples/access.log
Requests      600
Malformed     2
Unique IPs    53
Data sent     6.9 MB

Status codes
  2xx       550  91.7%
  3xx         7  1.2%
  4xx        40  6.7%
  5xx         3  0.5%

Top paths with 4xx/5xx errors
        20  /api/login
        12  /wp-login.php
         8  /.env
         3  /api/tasks

Requests by hour
  ...
  09        48  ########################################
  ...
```

## Features

- Reads **Common Log Format** and **Combined Log Format** (the Nginx and Apache defaults).
- Reports totals, unique IPs, data sent, status code classes, HTTP methods, top paths, top IPs, the paths producing errors, and a traffic histogram by hour.
- `--json` output for scripts and dashboards.
- Reads files or standard input, so it works in pipelines: `zcat access.log.*.gz | logstat`.
- Counts malformed lines instead of crashing on them. `--strict` turns them into a non-zero exit code for CI checks.
- Handles query strings, `-` sizes, escaped quotes in user agents and Windows line endings.

## Build

You need a C++17 compiler (GCC 9+ or Clang 10+) and `make`.

```bash
make            # builds ./build/logstat
make test       # builds and runs the unit tests
make sample     # runs logstat on samples/access.log
sudo make install   # copies the binary to /usr/local/bin
```

## Usage

```text
Usage: logstat [options] [FILE...]

  -n, --top N     how many entries to show in each ranking (default 10)
  -j, --json      print the report as JSON
  -s, --strict    exit with status 2 if any line is malformed
  -h, --help      show this help
  -v, --version   show the version
```

Examples:

```bash
logstat /var/log/nginx/access.log
logstat --json --top 20 access.log > report.json
zcat /var/log/nginx/access.log.*.gz | logstat -n 3
```

## Design

```
src/log_entry.{hpp,cpp}   parse_line(): one pass over a std::string_view, no regex, no allocations for skipped fields
src/stats.{hpp,cpp}       Stats: running totals, rankings with stable tie-breaking, text and JSON reports
src/main.cpp              argument parsing and file handling
tests/test_main.cpp       unit tests with a tiny built-in runner (no framework to install)
```

- The parser is a hand-written scanner rather than a regex, which keeps it fast on large logs and makes each failure case explicit.
- Rankings sort by count and then alphabetically, so the same input always produces the same output. That makes the tool safe to diff and to test.
- CI builds with GCC and Clang on Linux and macOS, and runs the test suite under AddressSanitizer and UndefinedBehaviorSanitizer.

## How this was built

I built this project with agentic programming: I wrote the spec and the design constraints (no dependencies, no regex, deterministic output, malformed lines must never crash it), an AI coding agent did most of the implementation and the test cases, and I reviewed the code, ran it against real logs, and checked it under the sanitizers before merging.

## License

[MIT](LICENSE)
