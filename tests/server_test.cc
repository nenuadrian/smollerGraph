#include "smollergraph/server.h"

#include <httplib.h>

#include <sstream>
#include <string>
#include <thread>

#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "absl/strings/str_cat.h"
#include "gtest/gtest.h"
#include "smollergraph/api.h"
#include "smollergraph/facts.h"
#include "smollergraph/graph.h"

namespace smollergraph {
namespace {

// sg serve's server, on a free port of this machine, listening on a thread of
// its own, which each test asks things, as the UI's page does.
class ServerTest : public ::testing::Test {
 protected:
  void SetUp() override {
    std::istringstream facts(
        "(Red fox:Animal)-[:EATS]->(Rabbit:Animal)\n"
        "(Rabbit)-[:EATS]->(Clover:Plant)\n");
    ASSERT_EQ(LoadFacts(facts, graph_), absl::OkStatus());
    absl::StatusOr<int> port = server_.Bind("127.0.0.1", 0);
    ASSERT_TRUE(port.ok()) << port.status();
    port_ = *port;
    listening_ =
        std::thread([this] { EXPECT_EQ(server_.Listen(), absl::OkStatus()); });
  }

  void TearDown() override {
    if (listening_.joinable()) {
      server_.Stop();
      listening_.join();
    }
  }

  // What the server answers a GET of `path`, with `params` in its query.
  httplib::Result Get(const std::string& path, const httplib::Params& params) {
    httplib::Client client("127.0.0.1", port_);
    return client.Get(path, params, httplib::Headers());
  }

  Graph graph_;
  Server server_{graph_, SMOLLERGRAPH_UI};
  int port_ = 0;
  std::thread listening_;
};

TEST_F(ServerTest, AnswersAQueryWithTheApisJson) {
  std::string query = "MATCH (a)-[:EATS]->(b:Plant) RETURN a.name";
  httplib::Result result = Get("/api/query", {{"q", query}});
  ASSERT_TRUE(result);
  EXPECT_EQ(result->status, 200);
  EXPECT_EQ(result->get_header_value("Content-Type"), "application/json");
  // The JSON starts with how long the query took, which changes from run to
  // run, and the rows come after it.
  EXPECT_NE(result->body.find(R"("rows": [[{"id": 1, "value": "Rabbit"}]])"),
            std::string::npos);
}

TEST_F(ServerTest, SaysWhatsWrongAsJson) {
  httplib::Result result = Get("/api/query", {{"q", "MATCH (a RETURN a.name"}});
  ASSERT_TRUE(result);
  EXPECT_EQ(result->status, 400);
  EXPECT_EQ(result->body, ErrorJson("expected ) at 9, not RETURN"));
  result = Get("/api/node/9", {});
  ASSERT_TRUE(result);
  EXPECT_EQ(result->status, 404);
  EXPECT_EQ(result->body, ErrorJson("there's no node 9"));
  result = Get("/api/similar/0", {});
  ASSERT_TRUE(result);
  EXPECT_EQ(result->status, 400);
  EXPECT_EQ(result->body,
            ErrorJson("the graph has no embeddings, which sg embed keeps"));
}

TEST_F(ServerTest, StopsAQueryThatTakesTooMuch) {
  // Forty people who know each other have over 100 million walks of 5 hops.
  Graph crowd;
  for (int i = 0; i < 40; ++i) crowd.AddNode(absl::StrCat("P", i));
  for (NodeId a = 0; a < 40; ++a) {
    for (NodeId b = 0; b < 40; ++b) {
      if (a != b) crowd.AddRelationship(a, "KNOWS", b);
    }
  }
  Server server(crowd, SMOLLERGRAPH_UI);
  absl::StatusOr<int> port = server.Bind("127.0.0.1", 0);
  ASSERT_TRUE(port.ok()) << port.status();
  std::thread listening(
      [&server] { EXPECT_EQ(server.Listen(), absl::OkStatus()); });
  httplib::Client client("127.0.0.1", *port);
  httplib::Result heavy = client.Get(
      "/api/query", {{"q", "MATCH (a)-[:KNOWS*5]->(b) RETURN count(*)"}},
      httplib::Headers{});
  httplib::Result light = client.Get(
      "/api/query", {{"q", "MATCH (a) RETURN count(*)"}}, httplib::Headers{});
  server.Stop();
  listening.join();
  ASSERT_TRUE(heavy);
  EXPECT_EQ(heavy->status, 400);
  EXPECT_NE(heavy->body.find("start from a name or a label"), std::string::npos)
      << heavy->body;
  ASSERT_TRUE(light);
  EXPECT_EQ(light->status, 200);
}

TEST_F(ServerTest, SuggestsNames) {
  httplib::Result result = Get("/api/names", {{"prefix", "R"}});
  ASSERT_TRUE(result);
  EXPECT_EQ(result->body, R"({"names": ["Rabbit", "Red fox"]})");
}

TEST_F(ServerTest, ServesTheUIsPage) {
  httplib::Result result = Get("/", {});
  ASSERT_TRUE(result);
  EXPECT_EQ(result->status, 200);
  EXPECT_NE(result->body.find("<title>smollerGraph</title>"),
            std::string::npos);
  EXPECT_EQ(result->get_header_value("Cache-Control"), "no-cache");
}

TEST_F(ServerTest, RefusesAPortThatsTaken) {
  Server other(graph_, SMOLLERGRAPH_UI);
  absl::StatusOr<int> port = other.Bind("127.0.0.1", port_);
  EXPECT_EQ(port.status(), absl::UnavailableError(absl::StrCat(
                               "can't listen on 127.0.0.1 port ", port_)));
}

TEST(ServerFolderTest, NeedsTheUIsFolder) {
  Graph graph;
  Server server(graph, "nowhere");
  EXPECT_EQ(server.Bind("127.0.0.1", 0).status(),
            absl::NotFoundError("there's no folder nowhere"));
}

}  // namespace
}  // namespace smollergraph
