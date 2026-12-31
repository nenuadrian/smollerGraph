#include "smollergraph/api.h"

#include <cstdint>
#include <string>
#include <vector>

#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "gtest/gtest.h"
#include "smollergraph/embed.h"
#include "smollergraph/graph.h"

namespace smollergraph {
namespace {

TEST(JsonStringTest, EscapesWhatJsonDoesNotAllow) {
  EXPECT_EQ(JsonString("Red fox"), R"("Red fox")");
  EXPECT_EQ(JsonString("a \"b\" \\ c\n"), R"("a \"b\" \\ c\u000a")");
}

TEST(NamesJsonTest, SuggestsNamesThatStartWithWhatsTyped) {
  Graph graph;
  graph.AddNode("Red fox");
  graph.AddNode("Rabbit");
  graph.AddNode("Clover");
  EXPECT_EQ(NamesJson(graph, "R"), R"({"names": ["Rabbit", "Red fox"]})");
  EXPECT_EQ(NamesJson(graph, "Bad"), R"({"names": []})");
}

TEST(NodeJsonTest, ShowsWhereARecordAndItsChainsAreKept) {
  Graph graph;
  NodeId fox = graph.AddNode("Red fox");
  RelationshipId eats =
      graph.AddRelationship(fox, "EATS", graph.AddNode("Rabbit"));
  graph.SetRelationshipProperty(eats, "source", std::string("Wikipedia"));
  graph.AddRelationship(fox, "LIVES_IN", graph.AddNode("Forest"));
  graph.AddRelationship(graph.AddNode("Golden eagle"), "EATS", fox);
  graph.SetProperty(fox, "legs", int64_t{4});
  graph.SetLabel(fox, "Animal");
  absl::StatusOr<std::string> json = NodeJson(graph, "0");
  ASSERT_TRUE(json.ok()) << json.status();
  // The name, padded with zeros, then the label's token, 0, then the first
  // relationship out's id, 1, with its lowest byte first, as x86 and ARM keep
  // numbers, the first relationship in's, 2, and the first property's, 1, as
  // the relationship's source is property 0.
  EXPECT_EQ(
      *json,
      R"({"id": 0, "name": "Red fox", "label": "Animal", "page": 1, )"
      R"("offset": 0, )"
      R"("bytes": "52 65 64 20 66 6f 78 00 00 00 00 00 00 00 00 00)"
      R"(\u000a00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00)"
      R"(\u000a00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00)"
      R"(\u000a00 00 00 00 01 00 00 00 02 00 00 00 01 00 00 00", )"
      R"("outgoing": [{"id": 1, "type": "LIVES_IN", "properties": {}, )"
      R"("node": 2, "name": "Forest", "label": "", "page": 1, )"
      R"("offset": 24}, )"
      R"({"id": 0, "type": "EATS", "properties": )"
      R"({"source": "Wikipedia"}, "node": 1, "name": "Rabbit", )"
      R"("label": "", "page": 1, "offset": 0}], )"
      R"("incoming": [{"id": 2, "type": "EATS", "properties": {}, "node": 3, )"
      R"("name": "Golden eagle", "label": "", "page": 1, )"
      R"("offset": 48}], )"
      R"("properties": [{"id": 1, "key": "legs", "value": 4, )"
      R"("page": 1, "offset": 64}]})");
}

TEST(NodeJsonTest, RefusesANodeTheGraphDoesNotHave) {
  Graph graph;
  graph.AddNode("Red fox");
  EXPECT_TRUE(absl::IsNotFound(NodeJson(graph, "1").status()));
  EXPECT_TRUE(absl::IsNotFound(NodeJson(graph, "fox").status()));
}

// A query's JSON without the time it took, which changes from run to run.
std::string WithoutTime(const std::string& json) {
  return json.substr(json.find("\"pages\""));
}

TEST(QueryJsonTest, AnswersWithRowsOrAPlan) {
  Graph graph;
  NodeId fox = graph.AddNode("Red fox");
  NodeId rabbit = graph.AddNode("Rabbit");
  graph.AddRelationship(fox, "EATS", rabbit);
  graph.AddRelationship(fox, "LIVES_IN", graph.AddNode("Forest"));
  graph.SetProperty(rabbit, "legs", int64_t{4});
  graph.SetLabel(rabbit, "Animal");
  absl::StatusOr<std::string> rows = QueryJson(
      graph,
      "MATCH (a {name: 'Red fox'})-[:EATS]->(b) RETURN b.name, b.legs, a.legs");
  ASSERT_TRUE(rows.ok()) << rows.status();
  // The fox has no legs property here, so a.legs is null. The page draws the
  // fox and the rabbit, and the relationship between them, but not the forest,
  // which no row returns.
  EXPECT_EQ(WithoutTime(*rows),
            R"("pages": 0, "count": 1, )"
            R"("columns": ["b.name", "b.legs", "a.legs"], "rows": )"
            R"([[{"id": 1, "value": "Rabbit"}, {"id": 1, "value": 4}, )"
            R"({"id": 0, "value": null}]], )"
            R"("nodes": [{"id": 1, "name": "Rabbit", "label": "Animal"}, )"
            R"({"id": 0, "name": "Red fox", "label": ""}], )"
            R"("relationships": [{"id": 0, "from": 0, "to": 1, )"
            R"("type": "EATS", "properties": {}}]})");
  absl::StatusOr<std::string> plan =
      QueryJson(graph, "EXPLAIN MATCH (a) RETURN a.name");
  ASSERT_TRUE(plan.ok()) << plan.status();
  EXPECT_EQ(*plan, R"({"plan": "AllNodesScan (a)\u000aReturn a.name\u000a"})");
  EXPECT_TRUE(absl::IsInvalidArgument(
      QueryJson(graph, "MATCH (a RETURN a.name").status()));
}

TEST(QueryJsonTest, CountsHaveNoOriginOrFabricatedGraphNodes) {
  Graph graph;
  NodeId first = graph.AddNode("First");
  NodeId second = graph.AddNode("Second");
  graph.SetProperty(first, "group", std::string("same"));
  graph.SetProperty(second, "group", std::string("same"));
  auto count = QueryJson(graph, "MATCH (a) RETURN count(*)");
  ASSERT_TRUE(count.ok()) << count.status();
  EXPECT_EQ(WithoutTime(*count),
            R"json("pages": 0, "count": 1, "columns": ["count(*)"], )json"
            R"("rows": [[{"value": 2}]], "nodes": [], "relationships": []})");
  auto grouped = QueryJson(graph, "MATCH (a) RETURN a.group, count(a)");
  ASSERT_TRUE(grouped.ok()) << grouped.status();
  EXPECT_EQ(
      WithoutTime(*grouped),
      R"json("pages": 0, "count": 1, "columns": ["a.group", "count(a)"], )json"
      R"("rows": [[{"id": 0, "value": "same"}, {"value": 2}]], )"
      R"("nodes": [{"id": 0, "name": "First", "label": ""}], )"
      R"("relationships": []})");
  auto empty = QueryJson(graph, "MATCH (a:Absent) RETURN count(a.missing)");
  ASSERT_TRUE(empty.ok()) << empty.status();
  EXPECT_EQ(
      WithoutTime(*empty),
      R"json("pages": 0, "count": 1, "columns": ["count(a.missing)"], )json"
      R"("rows": [[{"value": 0}]], "nodes": [], "relationships": []})");
}

TEST(QueryJsonTest, DrawsBothEndsWhenOnlyARelationshipIsReturned) {
  Graph graph;
  NodeId ann = graph.AddNode("Ann");
  NodeId bob = graph.AddNode("Bob");
  graph.AddRelationship(ann, "KNOWS", bob);
  RelationshipId knows = graph.AddRelationship(ann, "KNOWS", bob);
  graph.SetRelationshipProperty(knows, "weight", int64_t{3});
  // The plan starts at Bob. Only one of the two relationships passes the
  // filter, but the page draws both, in their direction from Ann to Bob.
  absl::StatusOr<std::string> rows =
      QueryJson(graph,
                "MATCH (a)-[r:KNOWS]->(b {name: 'Bob'}) "
                "WHERE r.weight < 5 RETURN r.weight");
  ASSERT_TRUE(rows.ok()) << rows.status();
  EXPECT_EQ(WithoutTime(*rows),
            R"("pages": 0, "count": 1, "columns": ["r.weight"], )"
            R"("rows": [[{"relationship": 1, "value": 3}]], )"
            R"("nodes": [{"id": 0, "name": "Ann", "label": ""}, )"
            R"({"id": 1, "name": "Bob", "label": ""}], )"
            R"("relationships": [{"id": 1, "from": 0, "to": 1, )"
            R"("type": "KNOWS", "properties": {"weight": 3}}, )"
            R"({"id": 0, "from": 0, "to": 1, )"
            R"("type": "KNOWS", "properties": {}}]})");
}

TEST(QueryJsonTest, TellsANodeAndARelationshipWithTheSameIdApart) {
  Graph graph;
  NodeId ann = graph.AddNode("Ann");
  graph.AddRelationship(ann, "KNOWS", ann);
  absl::StatusOr<std::string> rows =
      QueryJson(graph, "MATCH (a)-[r:KNOWS]->(b) RETURN a.name, r.weight");
  ASSERT_TRUE(rows.ok()) << rows.status();
  EXPECT_EQ(WithoutTime(*rows),
            R"("pages": 0, "count": 1, "columns": ["a.name", "r.weight"], )"
            R"("rows": [[{"id": 0, "value": "Ann"}, )"
            R"({"relationship": 0, "value": null}]], )"
            R"("nodes": [{"id": 0, "name": "Ann", "label": ""}], )"
            R"("relationships": [{"id": 0, "from": 0, "to": 0, )"
            R"("type": "KNOWS", "properties": {}}]})");
}

TEST(QueryJsonTest, DrawsEachNodeOfAPath) {
  Graph graph;
  NodeId fox = graph.AddNode("Red fox");
  NodeId mouse = graph.AddNode("Field mouse");
  graph.AddRelationship(fox, "EATS", graph.AddNode("Rabbit"));
  graph.AddRelationship(fox, "EATS", mouse);
  graph.AddRelationship(graph.AddNode("Tawny owl"), "EATS", mouse);
  absl::StatusOr<std::string> path =
      QueryJson(graph,
                "MATCH p = shortestPath((a {name: 'Tawny owl'})-[:EATS*]-"
                "(b {name: 'Rabbit'})) RETURN length(p)");
  ASSERT_TRUE(path.ok()) << path.status();
  // The row has the path's length, and the page draws its four nodes, and its
  // three relationships.
  EXPECT_EQ(WithoutTime(*path),
            R"json("pages": 0, "count": 1, "columns": ["length(p)"], )json"
            R"("rows": [[{"id": 3, "value": 3}]], )"
            R"("nodes": [{"id": 3, "name": "Tawny owl", "label": ""}, )"
            R"({"id": 1, "name": "Field mouse", "label": ""}, )"
            R"({"id": 0, "name": "Red fox", "label": ""}, )"
            R"({"id": 2, "name": "Rabbit", "label": ""}], )"
            R"("relationships": [{"id": 2, "from": 3, "to": 1, )"
            R"("type": "EATS", "properties": {}}, {"id": 1, "from": 0, )"
            R"("to": 1, "type": "EATS", "properties": {}}, {"id": 0, )"
            R"("from": 0, "to": 2, )"
            R"("type": "EATS", "properties": {}}]})");
}

TEST(SimilarJsonTest, AnswersWithTheMostSimilarNodes) {
  Graph graph;
  NodeId panthera = graph.AddNode("Panthera");
  graph.AddRelationship(graph.AddNode("Lion"), "PARENT_TAXON", panthera);
  graph.AddRelationship(graph.AddNode("Tiger"), "PARENT_TAXON", panthera);
  // Without embeddings, there's nothing to compare.
  EXPECT_TRUE(absl::IsFailedPrecondition(SimilarJson(graph, "1").status()));
  std::vector<Embedding> embeddings = FastRP(graph, "PARENT_TAXON", 42);
  for (NodeId node = 0; node < embeddings.size(); ++node) {
    graph.SetEmbedding(node, embeddings[node]);
  }
  // The lion and the tiger share their neighbour, so they're alike.
  absl::StatusOr<std::string> similar = SimilarJson(graph, "1");
  ASSERT_TRUE(similar.ok()) << similar.status();
  EXPECT_TRUE(similar->starts_with(
      R"({"similar": [{"id": 2, "name": "Tiger", "label": "", "cosine": 1}, )"));
  EXPECT_TRUE(absl::IsNotFound(SimilarJson(graph, "3").status()));
}

}  // namespace
}  // namespace smollergraph
