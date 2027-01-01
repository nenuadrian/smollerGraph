#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <unistd.h>
#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif
#endif

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "absl/strings/numbers.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/str_replace.h"
#include "smollergraph/check.h"
#include "smollergraph/embed.h"
#include "smollergraph/export.h"
#include "smollergraph/facts.h"
#include "smollergraph/graph.h"
#include "smollergraph/parser.h"
#include "smollergraph/plan.h"
#include "smollergraph/query.h"
#include "smollergraph/server.h"

namespace {

using Clock = std::chrono::steady_clock;

int Usage() {
  std::cerr
      << "usage: sg load <graph folder> <facts file>\n"
         "       sg check <graph folder>\n"
         "       sg walk <graph folder> <start> <relationship type> <hops>\n"
         "       sg path <graph folder> <from> <to> <relationship type> "
         "[weight key]\n"
         "       sg embed <graph folder> <relationship type>\n"
         "       sg similar <graph folder> <name> <k>\n"
         "       sg export <graph folder> <folder>\n"
         "       sg bench <graph folder> <starts file> <query with $name>\n"
         "       sg serve <graph folder> <port> [address]\n"
         "       sg shell <graph folder>\n"
         "       sg query <graph folder> <query>\n";
  return 1;
}

// Reads a number of hops, which has to be a whole number that isn't negative.
bool ParseHops(std::string_view text, int& hops) {
  if (absl::SimpleAtoi(text, &hops) && hops >= 0) return true;
  std::cerr << "sg: hops must be a whole number, not " << text << '\n';
  return false;
}

// Adds the facts in the file at `path` to the graph.
int Load(smollergraph::Graph& graph, const char* path) {
  std::ifstream file(path);
  if (!file) {
    std::cerr << "sg: can't open " << path << '\n';
    return 1;
  }
  Clock::time_point start = Clock::now();
  if (absl::Status status = smollergraph::LoadFacts(file, graph);
      !status.ok()) {
    std::cerr << "sg: " << status.message() << '\n';
    return 1;
  }
  // The changed pages are written before the clock stops, so the time
  // includes them.
  graph.Flush();
  std::chrono::duration<double> took = Clock::now() - start;
  std::cout << graph.node_count() << " nodes, " << graph.relationship_count()
            << " relationships, in " << std::fixed << std::setprecision(1)
            << took.count() << " s\n"
            << graph.page_reads() << " pages read, " << graph.page_writes()
            << " written\n";
  return 0;
}

// Prints the nodes `hops` relationships of `type` away from `start`.
int Walk(const smollergraph::Graph& graph, const char* start, const char* type,
         std::string_view text) {
  std::optional<smollergraph::NodeId> node = graph.Find(start);
  if (!node) {
    std::cerr << "sg: there's no node called " << start << '\n';
    return 1;
  }
  int hops = 0;
  if (!ParseHops(text, hops)) return 1;
  for (smollergraph::NodeId found :
       smollergraph::Walk(graph, *node, type, hops)) {
    std::cout << graph.name(found) << '\n';
  }
  return 0;
}

// Prints a shortest path from `from` to `to`, along relationships of `type`
// followed either way, or with a weight's key, a cheapest path, and what
// finding it cost: the nodes the search reached, the time it took and the
// pages it read.
int FindPath(const smollergraph::Graph& graph, const char* from, const char* to,
             const char* type, const char* weight) {
  std::optional<smollergraph::NodeId> start = graph.Find(from);
  std::optional<smollergraph::NodeId> end = graph.Find(to);
  if (!start || !end) {
    std::cerr << "sg: there's no node called " << (start ? to : from) << '\n';
    return 1;
  }
  Clock::time_point begin = Clock::now();
  uint64_t reads = graph.page_reads();
  smollergraph::PathSearch search =
      weight == nullptr
          ? smollergraph::ShortestPath(graph, *start, *end, {type},
                                       smollergraph::Direction::kBoth)
          : smollergraph::CheapestPath(graph, *start, *end, {type},
                                       smollergraph::Direction::kBoth, weight);
  std::chrono::duration<double, std::milli> took = Clock::now() - begin;
  if (search.path) {
    std::cout << smollergraph::PathText(graph, *search.path) << '\n'
              << search.path->relationships.size() << " hops, ";
    if (weight != nullptr) std::cout << "cost " << search.path->cost << ", ";
  } else {
    std::cout << "No path, ";
  }
  std::cout << search.reached << " nodes reached in " << std::fixed
            << std::setprecision(2) << took.count() << " ms, "
            << graph.page_reads() - reads << " pages read\n";
  return 0;
}

// Gives each node an embedding with FastRP, along relationships of `type`,
// and keeps them in the graph's folder, so sg similar can read them.
int Embed(smollergraph::Graph& graph, const char* type) {
  Clock::time_point begin = Clock::now();
  std::vector<smollergraph::Embedding> embeddings =
      smollergraph::FastRP(graph, type, 42);
  for (smollergraph::NodeId node = 0; node < embeddings.size(); ++node) {
    graph.SetEmbedding(node, embeddings[node]);
  }
  graph.Flush();
  std::chrono::duration<double> took = Clock::now() - begin;
  std::cout << embeddings.size() << " embeddings of "
            << smollergraph::kEmbeddingSize << " numbers, in " << std::fixed
            << std::setprecision(1) << took.count() << " s\n"
            << graph.page_reads() << " pages read, " << graph.page_writes()
            << " written\n";
  return 0;
}

// Prints the `text` nodes whose embeddings are most like the node named
// `name`'s, by their cosines.
int Similar(const smollergraph::Graph& graph, const char* name,
            std::string_view text) {
  std::optional<smollergraph::NodeId> node = graph.Find(name);
  if (!node) {
    std::cerr << "sg: there's no node called " << name << '\n';
    return 1;
  }
  int k = 0;
  if (!absl::SimpleAtoi(text, &k) || k < 1) {
    std::cerr << "sg: k is a number of nodes, not " << text << '\n';
    return 1;
  }
  std::vector<smollergraph::Embedding> embeddings = graph.Embeddings();
  if (embeddings.empty()) {
    std::cerr << "sg: the graph has no embeddings, which sg embed keeps\n";
    return 1;
  }
  for (auto [other, cosine] : smollergraph::MostSimilar(embeddings, *node, k)) {
    std::cout << std::fixed << std::setprecision(3) << cosine << "  "
              << graph.name(other) << " (" << graph.label(other) << ")\n";
  }
  return 0;
}

// Writes the graph into the folder at `path`, as sg export, for programs that
// read it, such as a script that trains a model on it.
int ExportTo(const smollergraph::Graph& graph, const char* path) {
  Clock::time_point begin = Clock::now();
  if (absl::Status status = smollergraph::Export(graph, path); !status.ok()) {
    std::cerr << "sg: " << status.message() << '\n';
    return 1;
  }
  std::chrono::duration<double, std::milli> took = Clock::now() - begin;
  std::cout << graph.node_count() << " nodes and " << graph.relationship_count()
            << " relationships, in " << std::fixed << std::setprecision(1)
            << took.count() << " ms\n";
  return 0;
}

// Parses, plans and runs a query, and returns how many rows it returned.
absl::StatusOr<size_t> CountRows(const smollergraph::Graph& graph,
                                 std::string_view text) {
  absl::StatusOr<smollergraph::Query> query = smollergraph::Parse(text);
  if (!query.ok()) return query.status();
  absl::StatusOr<smollergraph::Plan> plan = smollergraph::PlanQuery(*query);
  if (!plan.ok()) return plan.status();
  return smollergraph::Run(*plan, graph).rows.size();
}

// Times a query in our subset of Cypher from each node named in the file at
// `path`, after a first pass that warms the system's caches, and prints how
// long opening the graph and the queries took, as JSON. Our Cypher has no
// parameters, so each name goes into the query in place of $name, in quotes,
// and each query is parsed and planned, as well as run.
int Bench(const smollergraph::Graph& graph, const char* path,
          std::string_view text, double open_ms) {
  std::ifstream file(path);
  if (!file) {
    std::cerr << "sg: can't open " << path << '\n';
    return 1;
  }
  std::vector<std::string> queries;
  for (std::string name; std::getline(file, name);) {
    queries.push_back(
        absl::StrReplaceAll(text, {{"$name", absl::StrCat("'", name, "'")}}));
  }
  if (queries.empty()) {
    std::cerr << "sg: " << path << " names no nodes\n";
    return 1;
  }

  // The first pass checks that each query can be answered, too.
  for (const std::string& query : queries) {
    if (absl::StatusOr<size_t> rows = CountRows(graph, query); !rows.ok()) {
      std::cerr << "sg: " << rows.status().message() << '\n';
      return 1;
    }
  }
  size_t results = 0;
  std::vector<double> micros;
  uint64_t reads_before = graph.page_reads();
  for (const std::string& query : queries) {
    Clock::time_point begin = Clock::now();
    results += CountRows(graph, query).value_or(0);
    std::chrono::duration<double, std::micro> took = Clock::now() - begin;
    micros.push_back(took.count());
  }
  double reads = static_cast<double>(graph.page_reads() - reads_before);
  std::sort(micros.begin(), micros.end());
  std::cout << std::fixed << std::setprecision(1) << "{\"open_ms\": " << open_ms
            << ", \"queries\": " << micros.size()
            << ", \"results\": " << results
            << ", \"median_us\": " << micros[micros.size() / 2]
            << ", \"p95_us\": " << micros[micros.size() * 95 / 100]
            << ", \"page_reads\": " << reads / micros.size() << "}\n";
  return 0;
}

// The folder sg's program is in. Each system has a different way to say where a
// running program is.
std::filesystem::path ProgramFolder() {
#ifdef _WIN32
  wchar_t path[MAX_PATH];
  DWORD size = GetModuleFileNameW(nullptr, path, MAX_PATH);
  return std::filesystem::path(std::wstring(path, size)).parent_path();
#elif defined(__APPLE__)
  uint32_t size = 0;
  _NSGetExecutablePath(nullptr, &size);
  std::string path(size, '\0');
  if (_NSGetExecutablePath(path.data(), &size) != 0) return {};
  // The path sg was started by, which can be a link to it, as in
  // /usr/local/bin. canonical follows the links to where sg is.
  std::error_code error;
  return std::filesystem::canonical(path.c_str(), error).parent_path();
#else
  std::error_code error;
  return std::filesystem::read_symlink("/proc/self/exe", error).parent_path();
#endif
}

// The UI's files: in a folder beside the program, where a download keeps
// them, or else in the source tree this sg was built from.
std::string UiFolder() {
  std::error_code error;
  std::filesystem::path beside = ProgramFolder() / "ui";
  if (std::filesystem::is_directory(beside, error)) return beside.string();
  if (std::filesystem::is_directory(SMOLLERGRAPH_UI, error)) {
    return SMOLLERGRAPH_UI;
  }
  // Neither is there, and the error names the folder a download would have.
  return beside.string();
}

// Serves the graph over HTTP on the port in `text`, until it's stopped. It
// listens on this machine alone, unless it's given another address.
int Serve(const smollergraph::Graph& graph, std::string_view text,
          const char* address) {
  int port = 0;
  if (!absl::SimpleAtoi(text, &port) || port < 1 || port > 65535) {
    std::cerr << "sg: a port is a number from 1 to 65535, not " << text << '\n';
    return 1;
  }
  smollergraph::Server server(graph, UiFolder());
  absl::StatusOr<int> bound = server.Bind(address, port);
  if (!bound.ok()) {
    std::cerr << "sg: " << bound.status().message() << '\n';
    return 1;
  }
  // std::endl flushes, so the line shows straight away in Docker's logs too.
  std::cout << "Serving the graph on http://localhost:" << *bound << std::endl;
  if (absl::Status status = server.Listen(); !status.ok()) {
    std::cerr << "sg: " << status.message() << '\n';
    return 1;
  }
  return 0;
}

// Runs a query in our subset of Cypher, and prints what it returns as a table,
// or prints its plan, when it starts with EXPLAIN.
int RunQuery(const smollergraph::Graph& graph, std::string_view text) {
  Clock::time_point start = Clock::now();
  uint64_t reads = graph.page_reads();
  absl::StatusOr<smollergraph::Query> query = smollergraph::Parse(text);
  absl::StatusOr<smollergraph::Plan> plan =
      query.ok() ? smollergraph::PlanQuery(*query) : query.status();
  if (!plan.ok()) {
    std::cerr << "sg: " << plan.status().message() << '\n';
    return 1;
  }
  if (query->explain) {
    std::cout << smollergraph::Explain(*plan);
    return 0;
  }
  smollergraph::Result result = smollergraph::Run(*plan, graph);
  std::chrono::duration<double, std::milli> took = Clock::now() - start;
  for (size_t i = 0; i < result.columns.size(); ++i) {
    std::cout << (i > 0 ? " | " : "") << result.columns[i];
  }
  std::cout << '\n';
  for (const std::vector<smollergraph::Cell>& row : result.rows) {
    for (size_t i = 0; i < row.size(); ++i) {
      const std::optional<smollergraph::Value>& value = row[i].value;
      std::cout << (i > 0 ? " | " : "")
                << (value ? smollergraph::ValueText(*value) : "null");
    }
    std::cout << '\n';
  }
  // How long the query took, and the pages it read, before the rows were
  // printed.
  uint64_t pages = graph.page_reads() - reads;
  std::cout << result.rows.size()
            << (result.rows.size() == 1 ? " row" : " rows") << " in "
            << std::fixed << std::setprecision(2) << took.count() << " ms, "
            << pages << (pages == 1 ? " page" : " pages") << " read\n";
  return 0;
}

// Keep the prompt out of pipes and redirected output.
bool IsInteractive() {
#ifdef _WIN32
  DWORD mode;
  return GetConsoleMode(GetStdHandle(STD_INPUT_HANDLE), &mode) &&
         GetConsoleMode(GetStdHandle(STD_OUTPUT_HANDLE), &mode);
#else
  return isatty(STDIN_FILENO) && isatty(STDOUT_FILENO);
#endif
}

// Keep the graph open so the next query can use pages already in memory.
int Shell(const smollergraph::Graph& graph) {
  const bool interactive = IsInteractive();
  int status = 0;
  std::string line;
  for (;;) {
    if (interactive) std::cout << "sg> " << std::flush;
    if (!std::getline(std::cin, line)) break;
    if (line.find_first_not_of(" \t\r") == std::string::npos) continue;
    if (RunQuery(graph, line) != 0) status = 1;
  }
  if (std::cin.bad()) {
    std::cerr << "sg: can't read the next query\n";
    return 1;
  }
  return status;
}

#ifdef _WIN32
// Windows' console shows what a program prints in its code page, which
// isn't UTF-8. While sg runs, the console is told that what it prints is
// UTF-8, and it gets its previous code page back when sg returns.
class Utf8Console {
 public:
  Utf8Console() : code_page_(GetConsoleOutputCP()) {
    SetConsoleOutputCP(CP_UTF8);
  }
  ~Utf8Console() { SetConsoleOutputCP(code_page_); }
  Utf8Console(const Utf8Console&) = delete;
  Utf8Console& operator=(const Utf8Console&) = delete;

 private:
  UINT code_page_;
};
#endif

}  // namespace

int main(int argc, char** argv) {
#ifdef _WIN32
  Utf8Console console;
#endif
  std::string_view command = argc > 1 ? argv[1] : "";
  if (command == "check" && argc == 3) {
    if (absl::Status status = smollergraph::CheckGraph(argv[2]); !status.ok()) {
      std::cerr << "sg: " << status.message() << '\n';
      return 1;
    }
    std::cout << "ok: relationship chains and name index agree\n";
    return 0;
  }
  bool load = command == "load" && argc == 4;
  bool walk = command == "walk" && argc == 6;
  bool path = command == "path" && (argc == 6 || argc == 7);
  bool embed = command == "embed" && argc == 4;
  bool similar = command == "similar" && argc == 5;
  bool to_folder = command == "export" && argc == 4;
  bool bench = command == "bench" && argc == 5;
  bool serve = command == "serve" && (argc == 4 || argc == 5);
  bool query = command == "query" && argc == 4;
  bool shell = command == "shell" && argc == 3;
  if (!load && !walk && !path && !embed && !similar && !to_folder && !bench &&
      !serve && !query && !shell) {
    return Usage();
  }

  // sg load makes a graph, in a new folder if need be, and the other commands
  // read one. A folder without a graph's files in it is an error for them, as
  // it's most likely a typo, where opening it would make an empty graph there.
  std::error_code error;
  if (!load && !std::filesystem::is_regular_file(
                   std::filesystem::path(argv[2]) / "nodes", error)) {
    std::cerr << "sg: there's no graph in " << argv[2]
              << ", which sg load makes\n";
    return 1;
  }

  smollergraph::Graph graph;
  Clock::time_point opening = Clock::now();
  if (absl::Status status = graph.Open(argv[2]); !status.ok()) {
    std::cerr << "sg: can't open the graph in " << argv[2] << ": "
              << status.message() << '\n';
    return 1;
  }
  std::chrono::duration<double, std::milli> opened = Clock::now() - opening;
  if (load) return Load(graph, argv[3]);
  if (walk) return Walk(graph, argv[3], argv[4], argv[5]);
  if (path) {
    return FindPath(graph, argv[3], argv[4], argv[5],
                    argc == 7 ? argv[6] : nullptr);
  }
  if (embed) return Embed(graph, argv[3]);
  if (similar) return Similar(graph, argv[3], argv[4]);
  if (to_folder) return ExportTo(graph, argv[3]);
  if (serve) return Serve(graph, argv[3], argc == 5 ? argv[4] : "127.0.0.1");
  if (query) return RunQuery(graph, argv[3]);
  if (shell) return Shell(graph);
  return Bench(graph, argv[3], argv[4], opened.count());
}
