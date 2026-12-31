#include "smollergraph/server.h"

#include <httplib.h>

#include <chrono>
#include <memory>
#include <semaphore>
#include <string>

#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "absl/strings/str_cat.h"
#include "smollergraph/api.h"
#include "smollergraph/limits.h"

namespace smollergraph {
namespace {

// What a query over HTTP may use, 64 MB of rows and five seconds.
constexpr RunLimits kQueryLimits = {64 << 20, std::chrono::seconds(5)};

// Sends JSON, or an error as JSON, with the HTTP status that goes with the
// error's code: 404 for something that isn't there, and 400 for a request
// that's wrong or asks for too much.
void Send(const absl::StatusOr<std::string>& json,
          httplib::Response& response) {
  if (!json.ok()) {
    response.status = absl::IsNotFound(json.status()) ? 404 : 400;
    response.set_content(ErrorJson(json.status().message()),
                         "application/json");
    return;
  }
  response.set_content(*json, "application/json");
}

// Waits for a turn to run a query, and gives it back at the end.
class Turn {
 public:
  explicit Turn(std::counting_semaphore<>& turns) : turns_(turns) {
    turns_.acquire();
  }
  ~Turn() { turns_.release(); }
  Turn(const Turn&) = delete;
  Turn& operator=(const Turn&) = delete;

 private:
  std::counting_semaphore<>& turns_;
};

}  // namespace

Server::Server(const Graph& graph, const std::string& ui)
    : ui_(ui), server_(std::make_unique<httplib::Server>()) {
  httplib::Server& server = *server_;
  // cpp-httplib lets several servers share a port by default, so a second sg
  // serve on a busy port would start without a word. SO_REUSEADDR alone lets
  // a restarted server have its port straight back, and refuses a busy one,
  // on Linux and macOS. On Windows, SO_REUSEADDR lets a second program take a
  // port in use, and SO_EXCLUSIVEADDRUSE is the option that refuses it.
  server.set_socket_options([](socket_t fd) {
#ifdef _WIN32
    httplib::set_socket_opt(fd, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, 1);
#else
    httplib::set_socket_opt(fd, SOL_SOCKET, SO_REUSEADDR, 1);
#endif
  });
  // The server answers requests on several threads at once. Nothing writes to
  // the graph while it's served, and the buffer pools' latches keep their
  // reads from getting in each other's way.
  server.Get("/api/names", [&graph](const httplib::Request& request,
                                    httplib::Response& response) {
    response.set_content(NamesJson(graph, request.get_param_value("prefix")),
                         "application/json");
  });
  server.Get("/api/query", [this, &graph](const httplib::Request& request,
                                          httplib::Response& response) {
    Turn turn(queries_);
    Send(QueryJson(graph, request.get_param_value("q"), kQueryLimits),
         response);
  });
  server.Get(R"(/api/node/(\d+))", [&graph](const httplib::Request& request,
                                            httplib::Response& response) {
    Send(NodeJson(graph, request.matches[1].str()), response);
  });
  server.Get(R"(/api/similar/(\d+))", [&graph](const httplib::Request& request,
                                               httplib::Response& response) {
    Send(SimilarJson(graph, request.matches[1].str()), response);
  });
}

Server::~Server() = default;

absl::StatusOr<int> Server::Bind(const std::string& address, int port) {
  // No cache tells the browser to ask whether a file has changed before it
  // uses its copy, so a change to one in the source tree needs a reload, not
  // a new build.
  if (!server_->set_mount_point("/", ui_, {{"Cache-Control", "no-cache"}})) {
    return absl::NotFoundError(absl::StrCat("there's no folder ", ui_));
  }
  // Port 0 asks the system for any free port, and bind_to_any_port says which
  // one it got, or -1.
  int taken = port == 0 ? server_->bind_to_any_port(address)
                        : (server_->bind_to_port(address, port) ? port : -1);
  if (taken < 0) {
    return absl::UnavailableError(
        absl::StrCat("can't listen on ", address, " port ", port));
  }
  return taken;
}

absl::Status Server::Listen() {
  if (!server_->listen_after_bind()) {
    return absl::InternalError("stopped listening");
  }
  return absl::OkStatus();
}

void Server::Stop() {
  server_->wait_until_ready();
  server_->stop();
}

}  // namespace smollergraph
