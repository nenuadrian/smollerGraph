#ifndef SMOLLERGRAPH_SERVER_H_
#define SMOLLERGRAPH_SERVER_H_

#include <memory>
#include <semaphore>
#include <string>

#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "smollergraph/graph.h"

namespace httplib {
class Server;
}  // namespace httplib

namespace smollergraph {

// sg serve's server, which answers HTTP requests for the graph, with the
// API's JSON, and the UI's page from the folder `ui`, on several threads at
// once. It takes a port first, then listens until it's stopped, so a test can
// run one on a free port, and stop it.
class Server {
 public:
  Server(const Graph& graph, const std::string& ui);
  ~Server();
  Server(const Server&) = delete;
  Server& operator=(const Server&) = delete;

  // Takes `port` on `address`, or any free port when it's 0, and returns the
  // port it took. Returns an error when there's no folder `ui`, or it can't
  // take the port, as when another program has it.
  absl::StatusOr<int> Bind(const std::string& address, int port);

  // Answers requests until Stop is called, from another thread.
  absl::Status Listen();

  // Stops a server that's listening, once it has started to.
  void Stop();

 private:
  std::string ui_;
  // How many more queries can run now. The others wait, which bounds the
  // memory of them all.
  std::counting_semaphore<> queries_{8};
  std::unique_ptr<httplib::Server> server_;
};

}  // namespace smollergraph

#endif  // SMOLLERGRAPH_SERVER_H_
