#include "smollergraph/graph.h"

#include <cstdint>
#include <optional>
#include <random>
#include <sstream>
#include <string>
#include <vector>

#include "absl/status/status.h"
#include "gtest/gtest.h"
#include "smollergraph/facts.h"
#include "smollergraph/query.h"

namespace smollergraph {
namespace {

std::vector<std::string> Names(const Graph& graph,
                               const std::vector<NodeId>& nodes) {
  std::vector<std::string> names;
  for (NodeId node : nodes) names.push_back(graph.name(node));
  return names;
}

TEST(GraphTest, AddsEachNameOnce) {
  Graph graph;
  NodeId rabbit = graph.AddNode("Rabbit");
  EXPECT_EQ(graph.AddNode("Rabbit"), rabbit);
  EXPECT_EQ(graph.node_count(), 1);
}

TEST(GraphTest, NeighboursFollowOneType) {
  Graph graph;
  NodeId fox = graph.AddNode("Red fox");
  graph.AddRelationship(fox, "EATS", graph.AddNode("Rabbit"));
  graph.AddRelationship(fox, "LIVES_IN", graph.AddNode("Forest"));
  EXPECT_EQ(Names(graph, graph.Neighbours(fox, "EATS")),
            std::vector<std::string>{"Rabbit"});
}

TEST(GraphTest, FollowsRelationshipsBothWays) {
  Graph graph;
  NodeId fox = graph.AddNode("Red fox");
  NodeId owl = graph.AddNode("Tawny owl");
  NodeId mouse = graph.AddNode("Field mouse");
  graph.AddRelationship(fox, "EATS", mouse);
  graph.AddRelationship(owl, "EATS", mouse);
  graph.AddRelationship(mouse, "EATS", graph.AddNode("Wheat"));
  // What eats the field mouse, along the chain of relationships that end at
  // it, and what it eats, along the chain of those that start at it.
  EXPECT_EQ(Names(graph, graph.Neighbours(mouse, "EATS", Direction::kIn)),
            (std::vector<std::string>{"Red fox", "Tawny owl"}));
  EXPECT_EQ(Names(graph, graph.Neighbours(mouse, "EATS")),
            std::vector<std::string>{"Wheat"});
  EXPECT_TRUE(graph.Neighbours(mouse, "LIVES_IN", Direction::kIn).empty());
}

TEST(GraphTest, KeepsBothChainsOfARelationshipToItself) {
  Graph graph;
  NodeId snake = graph.AddNode("Ouroboros");
  graph.AddRelationship(snake, "EATS", snake);
  EXPECT_EQ(Names(graph, graph.Neighbours(snake, "EATS")),
            std::vector<std::string>{"Ouroboros"});
  EXPECT_EQ(Names(graph, graph.Neighbours(snake, "EATS", Direction::kIn)),
            std::vector<std::string>{"Ouroboros"});
}

TEST(GraphTest, KeepsPropertiesInAChain) {
  Graph graph;
  NodeId fox = graph.AddNode("Red fox");
  graph.SetProperty(fox, "weight_g", int64_t{5000});
  graph.SetProperty(fox, "diet", std::string("omnivore"));
  // Setting a key again replaces its value, in the record it already has.
  graph.SetProperty(fox, "weight_g", int64_t{6000});
  EXPECT_EQ(graph.FindProperty(fox, "weight_g"), Value(int64_t{6000}));
  EXPECT_EQ(graph.FindProperty(fox, "name"), Value(std::string("Red fox")));
  EXPECT_EQ(graph.FindProperty(fox, "legs"), std::nullopt);
  std::vector<Property> properties = graph.Properties(fox);
  ASSERT_EQ(properties.size(), 2);
  EXPECT_EQ(properties[0].key, "weight_g");
  EXPECT_EQ(properties[1].value, Value(std::string("omnivore")));

  RelationshipId eats =
      graph.AddRelationship(fox, "EATS", graph.AddNode("Rabbit"));
  graph.SetRelationshipProperty(eats, "source", std::string("Wikipedia"));
  ASSERT_EQ(graph.RelationshipProperties(eats).size(), 1);
  EXPECT_EQ(graph.RelationshipProperties(eats)[0].value,
            Value(std::string("Wikipedia")));
}

TEST(GraphTest, KeepsLongNamesAndALabel) {
  Graph graph;
  // The longest English name of a mammal on Wikidata, 42 bytes, and its
  // scientific name, 17: neither fitted last time.
  std::string name = "Ankarana Special Reserve tufted-tailed rat";
  NodeId rat = graph.AddNode(name);
  graph.SetLabel(rat, "Species");
  graph.SetProperty(rat, "taxon", std::string("Eliurus carletoni"));
  EXPECT_EQ(graph.Find(name), rat);
  EXPECT_EQ(graph.name(rat), name);
  EXPECT_EQ(graph.label(rat), "Species");
  EXPECT_EQ(graph.FindProperty(rat, "taxon"),
            Value(std::string("Eliurus carletoni")));
}

TEST(GraphTest, KeepsItsRecordsInAFolder) {
  // A folder with a name of its own, so nothing is left in it from an
  // earlier run, and a run at the same time has another.
  std::string path = ::testing::TempDir() + "graph_test_" +
                     std::to_string(std::random_device()());
  {
    Graph graph;
    ASSERT_EQ(graph.Open(path), absl::OkStatus());
    NodeId rabbit = graph.AddNode("Rabbit");
    graph.AddRelationship(rabbit, "EATS", graph.AddNode("Clover"));
    graph.SetProperty(rabbit, "legs", int64_t{4});
    graph.SetLabel(rabbit, "Animal");
  }
  Graph graph;
  ASSERT_EQ(graph.Open(path), absl::OkStatus());
  std::optional<NodeId> rabbit = graph.Find("Rabbit");
  ASSERT_TRUE(rabbit);
  EXPECT_EQ(Names(graph, graph.Neighbours(*rabbit, "EATS")),
            std::vector<std::string>{"Clover"});
  EXPECT_EQ(Names(graph, graph.Neighbours(*graph.Find("Clover"), "EATS",
                                          Direction::kIn)),
            std::vector<std::string>{"Rabbit"});
  EXPECT_EQ(graph.FindProperty(*rabbit, "legs"), Value(int64_t{4}));
  EXPECT_EQ(graph.label(*rabbit), "Animal");
}

TEST(FactsTest, WalksTwoHopsDownTheFoodChain) {
  std::istringstream facts(
      "# What eats what\n"
      "(Red fox)-[:EATS]->(Rabbit)\n"
      "(Red fox)-[:EATS]->(Field mouse)\n"
      "(Rabbit)-[:EATS]->(Clover)\n"
      "(Field mouse)-[:EATS]->(Wheat)\n");
  Graph graph;
  ASSERT_EQ(LoadFacts(facts, graph), absl::OkStatus());
  EXPECT_EQ(Names(graph, Walk(graph, *graph.Find("Red fox"), "EATS", 2)),
            (std::vector<std::string>{"Clover", "Wheat"}));
}

TEST(FactsTest, ReadsALabelAndPropertiesInBraces) {
  std::istringstream facts(
      "(Red fox:Animal {legs: 4, diet: 'omnivore'})\n"
      "(Red fox)-[:EATS {source: 'Wikipedia'}]->(Rabbit {legs: 4})\n");
  Graph graph;
  ASSERT_EQ(LoadFacts(facts, graph), absl::OkStatus());
  NodeId fox = *graph.Find("Red fox");
  EXPECT_EQ(graph.label(fox), "Animal");
  EXPECT_EQ(graph.FindProperty(fox, "diet"), Value(std::string("omnivore")));
  EXPECT_EQ(graph.FindProperty(*graph.Find("Rabbit"), "legs"),
            Value(int64_t{4}));
  ASSERT_EQ(graph.RelationshipProperties(0).size(), 1);
  EXPECT_EQ(graph.RelationshipProperties(0)[0].value,
            Value(std::string("Wikipedia")));
  EXPECT_EQ(graph.FindRelationshipProperty(0, "source"),
            Value(std::string("Wikipedia")));
  EXPECT_EQ(graph.FindRelationshipProperty(0, "weight"), std::nullopt);
}

TEST(FactsTest, ReadsAByteOrderMarkAndWindowsLineEndings) {
  std::istringstream facts(
      "\xEF\xBB\xBF(Red fox:Animal)\r\n"
      "\r\n"
      "(Red fox)-[:EATS]->(Rabbit)  \r\n"
      "(Clover) \t");
  Graph graph;
  ASSERT_EQ(LoadFacts(facts, graph), absl::OkStatus());
  EXPECT_EQ(graph.node_count(), 3);
  std::optional<NodeId> fox = graph.Find("Red fox");
  ASSERT_TRUE(fox.has_value());
  EXPECT_EQ(graph.label(*fox), "Animal");
  EXPECT_EQ(Names(graph, graph.Neighbours(*fox, "EATS")),
            std::vector<std::string>{"Rabbit"});
}

TEST(FactsTest, ReportsTheBadLineAfterAWindowsBlankLine) {
  std::istringstream facts("\xEF\xBB\xBF# Animals\r\n\r\nRabbit \r\n");
  Graph graph;
  absl::Status status = LoadFacts(facts, graph);
  EXPECT_TRUE(absl::IsInvalidArgument(status));
  EXPECT_EQ(status.message(), "line 3: expected '(': Rabbit ");
}

TEST(FactsTest, StopsAtALineThatIsNotAFact) {
  // Not a pattern, a value that isn't a string or a number, and a name set
  // as a property.
  for (std::string line : {"(Red fox) EATS (Rabbit)", "(Red fox {legs: four})",
                           "(Red fox {name: 'Fox'})"}) {
    std::istringstream facts(line + "\n");
    Graph graph;
    absl::Status status = LoadFacts(facts, graph);
    EXPECT_TRUE(absl::IsInvalidArgument(status));
    EXPECT_TRUE(status.message().starts_with("line 1: "));
    EXPECT_TRUE(status.message().ends_with(line));
  }
}

TEST(FactsTest, CountsCommentsAndBlankLinesAndStopsBeforeTheBadFact) {
  std::istringstream facts(
      "# Animals\n(Rabbit)\n\n(Red fox)-[:EATS]->(Field mouse:)\n(Clover)\n");
  Graph graph;
  absl::Status status = LoadFacts(facts, graph);
  EXPECT_TRUE(absl::IsInvalidArgument(status));
  EXPECT_EQ(status.message(),
            "line 4: empty label: (Red fox)-[:EATS]->(Field mouse:)");
  EXPECT_TRUE(graph.Find("Rabbit").has_value());
  EXPECT_EQ(graph.node_count(), 1);
  EXPECT_EQ(graph.relationship_count(), 0);
}

TEST(FactsTest, NamesTheLimitThatWasExceeded) {
  auto check = [](const std::string& prefix, size_t limit,
                  const std::string& suffix, const std::string& field) {
    Graph graph;
    std::istringstream valid(prefix + std::string(limit, 'a') + suffix);
    EXPECT_EQ(LoadFacts(valid, graph), absl::OkStatus());
    std::string line = prefix + std::string(limit + 1, 'a') + suffix;
    std::istringstream invalid(line);
    absl::Status status = LoadFacts(invalid, graph);
    EXPECT_TRUE(absl::IsInvalidArgument(status));
    EXPECT_EQ(status.message(), "line 1: " + field + " exceeds " +
                                    std::to_string(limit) + " bytes: " + line);
  };
  check("(", Graph::kMaxName, ")", "node name");
  check("(Fox:", Graph::kMaxLabel, ")", "label");
  check("(Fox)-[:", Graph::kMaxType, "]->(Rabbit)", "relationship type");
  check("(Fox {", Graph::kMaxKey, ": 1})", "property key");
  check("(Fox)-[:EATS {source: '", Graph::kMaxString, "'}]->(Rabbit)",
        "string value");
}

}  // namespace
}  // namespace smollergraph
