#include "smollergraph/plan.h"

#include <chrono>
#include <sstream>
#include <string>
#include <vector>

#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "absl/strings/str_cat.h"
#include "gtest/gtest.h"
#include "smollergraph/facts.h"
#include "smollergraph/parser.h"

namespace smollergraph {
namespace {

// The plan for a query, as EXPLAIN shows it, or the error.
std::string Explained(const std::string& text) {
  absl::StatusOr<Query> query = Parse(text);
  if (!query.ok()) return std::string(query.status().message());
  absl::StatusOr<Plan> plan = PlanQuery(*query);
  if (!plan.ok()) return std::string(plan.status().message());
  return Explain(*plan);
}

TEST(PlanTest, StartsFromTheIndexWhenTheStartHasAName) {
  EXPECT_EQ(Explained("MATCH (a {name: 'Red fox'})-[:EATS*2]->(c) "
                      "RETURN DISTINCT c.name"),
            "NodeIndexSeek (a {name: 'Red fox'})\n"
            "Expand (a)-[:EATS]->(_1)\n"
            "Expand (_1)-[:EATS]->(c)\n"
            "Return DISTINCT c.name\n");
}

TEST(PlanTest, ExpandsTheWayTheArrowPoints) {
  EXPECT_EQ(Explained("MATCH (b {name: 'Field mouse'})<-[:EATS]-(a) "
                      "RETURN a.name"),
            "NodeIndexSeek (b {name: 'Field mouse'})\n"
            "Expand (b)<-[:EATS]-(a)\n"
            "Return a.name\n");
}

TEST(PlanTest, StartsFromTheNodeThatIsCheapestToFind) {
  EXPECT_EQ(Explained("MATCH (a)-[:LIVES_IN]->(p {name: 'Meadow'}) "
                      "RETURN a.name"),
            "NodeIndexSeek (p {name: 'Meadow'})\n"
            "Expand (p)<-[:LIVES_IN]-(a)\n"
            "Return a.name\n");
  // The family has a name, so the plan finds it in the index, and walks down
  // to its species, in place of scanning each species.
  EXPECT_EQ(Explained("MATCH (s:Species)-[:PARENT_TAXON*2]->(f:Family "
                      "{name: 'Manidae'}) WHERE s.status = 'endangered' "
                      "RETURN s.name"),
            "NodeIndexSeek (f {name: 'Manidae'})\n"
            "Filter f:Family\n"
            "Expand (f)<-[:PARENT_TAXON]-(_1)\n"
            "Expand (_1)<-[:PARENT_TAXON]-(s)\n"
            "Filter s:Species\n"
            "Filter s.status = 'endangered'\n"
            "Return s.name\n");
}

TEST(PlanTest, FiltersANodeAsSoonAsItHasASlot) {
  EXPECT_EQ(Explained("MATCH (a {legs: 2})-[:EATS]->(b) "
                      "WHERE b.diet = 'omnivore' AND a.weight_g > 100 "
                      "RETURN b.name"),
            "AllNodesScan (a)\n"
            "Filter a.legs = 2\n"
            "Filter a.weight_g > 100\n"
            "Expand (a)-[:EATS]->(b)\n"
            "Filter b.diet = 'omnivore'\n"
            "Return b.name\n");
}

TEST(PlanTest, ExplainsStringComparisons) {
  EXPECT_EQ(Explained("MATCH (a) WHERE a.name CONTAINS 'ed' AND "
                      "a.diet ENDS WITH 'vore' RETURN a.name"),
            "AllNodesScan (a)\n"
            "Filter a.name CONTAINS 'ed'\n"
            "Filter a.diet ENDS WITH 'vore'\n"
            "Return a.name\n");
}

TEST(PlanTest, ScansALabelOrFiltersOnIt) {
  EXPECT_EQ(Explained("MATCH (a:Animal)-[:EATS]->(b:Plant) RETURN a.name"),
            "NodeByLabelScan (a:Animal)\n"
            "Expand (a)-[:EATS]->(b)\n"
            "Filter b:Plant\n"
            "Return a.name\n");
  // The index finds a name more quickly than a scan finds a label.
  EXPECT_EQ(Explained("MATCH (a:Animal {name: 'Red fox'}) RETURN a.name"),
            "NodeIndexSeek (a {name: 'Red fox'})\n"
            "Filter a:Animal\n"
            "Return a.name\n");
}

TEST(PlanTest, FindsBothEndsOfAShortestPath) {
  EXPECT_EQ(Explained("MATCH p = shortestPath((a {name: 'Tawny owl'})"
                      "-[:EATS*]-(b:Animal)) RETURN b.name, length(p)"),
            "NodeIndexSeek (a {name: 'Tawny owl'})\n"
            "NodeByLabelScan (b:Animal)\n"
            "ShortestPath (a)-[:EATS*]-(b)\n"
            "Return b.name, length(p)\n");
  EXPECT_EQ(Explained("MATCH (a)-[:EATS*]->(b) RETURN b.name"),
            "a relationship with any number of hops needs shortestPath");
}

TEST(PlanTest, WritesSeveralTypesWithBars) {
  EXPECT_EQ(Explained("MATCH p = shortestPath((u:User)-[:MemberOf|AdminTo*]->"
                      "(g {name: 'Domain Admins'})) RETURN u.name"),
            "NodeByLabelScan (u:User)\n"
            "NodeIndexSeek (g {name: 'Domain Admins'})\n"
            "ShortestPath (u)-[:MemberOf|AdminTo*]->(g)\n"
            "Return u.name\n");
}

TEST(PlanTest, FindsACheapestPathWithAWeight) {
  EXPECT_EQ(Explained("MATCH p = (a {name: 'Ada'})-[:KNOWS* WSHORTEST(weight)]"
                      "-(b {name: 'Dee'}) RETURN cost(p)"),
            "NodeIndexSeek (a {name: 'Ada'})\n"
            "NodeIndexSeek (b {name: 'Dee'})\n"
            "CheapestPath (a)-[:KNOWS* WSHORTEST(weight)]-(b)\n"
            "Return cost(p)\n");
  EXPECT_EQ(Explained("MATCH p = (a)-[:KNOWS*]-(b) RETURN p"),
            "a path needs shortestPath, or WSHORTEST with a weight, not both");
  EXPECT_EQ(Explained("MATCH p = shortestPath((a)-[:KNOWS*]-(b)) "
                      "RETURN cost(p)"),
            "a shortest path has no cost, as it counts hops");
}

TEST(PlanTest, RefusesVariablesItCannotPlan) {
  EXPECT_EQ(Explained("MATCH (a) RETURN b.name"),
            "there's no variable called b");
  EXPECT_EQ(Explained("MATCH (a) WHERE b.legs = 2 RETURN a.name"),
            "there's no variable called b");
  EXPECT_EQ(Explained("MATCH (a)-[:EATS]->(a) RETURN a.name"),
            "the variable a is on two nodes");
}

TEST(PlanTest, RefusesWhatItCannotReturn) {
  EXPECT_EQ(Explained("MATCH (a) RETURN a"),
            "a node is returned by its properties, such as a.name");
  EXPECT_EQ(Explained("MATCH p = shortestPath((a)-[:EATS*]-(b)) RETURN p.name"),
            "the path p has no properties");
  EXPECT_EQ(Explained("MATCH p = shortestPath((a)-[:EATS]-(b)) RETURN p"),
            "a path needs two nodes, with a relationship of any number of "
            "hops between them, such as (a)-[:KNOWS*]-(b)");
}

TEST(PlanTest, NamesTheRelationshipEvenWhenExpandingBackwards) {
  EXPECT_EQ(Explained("MATCH (a)-[r:KNOWS|LIKES]->(b {name: 'Bob'}) "
                      "WHERE r.weight < 5 AND a.name = 'Ada' "
                      "RETURN a.name, r.weight"),
            "NodeIndexSeek (b {name: 'Bob'})\n"
            "Expand (b)<-[r:KNOWS|LIKES]-(a)\n"
            "Filter r.weight < 5\n"
            "Filter a.name = 'Ada'\n"
            "Return a.name, r.weight\n");
}

TEST(PlanTest, RefusesAmbiguousRelationshipNamesAndBareRelationships) {
  EXPECT_EQ(Explained("MATCH (a)-[r:KNOWS]-(r) RETURN r.name"),
            "the variable r is on a node and a relationship");
  EXPECT_EQ(Explained("MATCH (a)-[r:KNOWS]-(b)-[r:LIKES]-(c) RETURN r.weight"),
            "the variable r is on two relationships");
  EXPECT_EQ(Explained("MATCH (a)-[r:KNOWS]-(b) RETURN r"),
            "a relationship is returned by its properties, such as r.weight");
}

// The values a query returns, a row to a string, with commas between columns.
std::vector<std::string> Answers(const Graph& graph, const std::string& text) {
  absl::StatusOr<Result> result = Execute(graph, text);
  if (!result.ok()) return {std::string(result.status().message())};
  std::vector<std::string> answers;
  for (const std::vector<Cell>& row : result->rows) {
    std::string answer;
    for (const Cell& cell : row) {
      answer += (answer.empty() ? "" : ", ") +
                (cell.value ? ValueText(*cell.value) : "null");
    }
    answers.push_back(answer);
  }
  return answers;
}

class RunTest : public ::testing::Test {
 protected:
  void SetUp() override {
    std::istringstream facts(
        "(Red fox:Animal {weight_g: 6000, diet: 'omnivore'})\n"
        "(Rabbit:Animal {weight_g: 2000, diet: 'herbivore'})\n"
        "(Field mouse:Animal {weight_g: 25, diet: 'omnivore'})\n"
        "(Tawny owl:Animal {weight_g: 500, diet: 'carnivore'})\n"
        "(Clover:Plant)\n"
        "(Wheat:Plant)\n"
        "(Red fox)-[:EATS]->(Rabbit)\n"
        "(Red fox)-[:EATS]->(Field mouse)\n"
        "(Tawny owl)-[:EATS]->(Field mouse)\n"
        "(Rabbit)-[:EATS]->(Clover)\n"
        "(Field mouse)-[:EATS]->(Wheat)\n"
        "(Rabbit)-[:LIVES_IN]->(Meadow)\n"
        "(Field mouse)-[:LIVES_IN]->(Meadow)\n");
    ASSERT_EQ(LoadFacts(facts, graph_), absl::OkStatus());
  }

  Graph graph_;
};

TEST(PlanTest, ExplainsAggregationBeforeDistinctSortAndLimit) {
  EXPECT_EQ(Explained("MATCH (a)-[:EATS]->(b) RETURN DISTINCT b.name, "
                      "count(a) ORDER BY count(a) DESC, b.name LIMIT 2"),
            "AllNodesScan (a)\n"
            "Expand (a)-[:EATS]->(b)\n"
            "EagerAggregation\n"
            "Return DISTINCT b.name, count(a)\n"
            "Sort count(a) DESC, b.name ASC\n"
            "Limit 2\n");
  EXPECT_EQ(Explained("MATCH (a) RETURN count(b)"),
            "there's no variable called b");
  EXPECT_EQ(Explained("MATCH (a) RETURN count(*) ORDER BY count(a)"),
            "ORDER BY needs a returned count expression, not count(a)");
  EXPECT_EQ(Explained("MATCH p = shortestPath((a)-[:EATS*]-(b)) "
                      "RETURN count(p.name)"),
            "the path p has no properties");
}

TEST_F(RunTest, CountsRowsAndPresentProperties) {
  EXPECT_EQ(Answers(graph_,
                    "MATCH (a) RETURN count(*), count(a), "
                    "count(a.diet), count(a.missing)"),
            (std::vector<std::string>{"7, 7, 4, 0"}));
  EXPECT_EQ(Answers(graph_,
                    "MATCH (a:Unmatched) RETURN count(*), "
                    "count(a), count(a.diet)"),
            (std::vector<std::string>{"0, 0, 0"}));
  EXPECT_TRUE(Answers(graph_,
                      "MATCH (a:Unmatched) RETURN a.name, "
                      "count(*)")
                  .empty());
  auto empty = Execute(graph_, "MATCH (a) RETURN count(*) LIMIT 0");
  ASSERT_TRUE(empty.ok()) << empty.status();
  EXPECT_EQ(empty->columns, (std::vector<std::string>{"count(*)"}));
  EXPECT_TRUE(empty->rows.empty());
}

TEST_F(RunTest, GroupsBeforeDistinctSortAndLimit) {
  EXPECT_EQ(Answers(graph_,
                    "MATCH (a)-[:EATS]->(b) RETURN DISTINCT b.name, "
                    "count(a) ORDER BY count(a) DESC, b.name LIMIT 2"),
            (std::vector<std::string>{"Field mouse, 2", "Clover, 1"}));
  EXPECT_EQ(Answers(graph_, "MATCH (a)-[:EATS]->(b) RETURN count(*) LIMIT 1"),
            (std::vector<std::string>{"5"}));
  EXPECT_EQ(Answers(graph_,
                    "MATCH (a)-[:EATS]->(b) RETURN count(a.weight_g), "
                    "b.name, count(b.weight_g) ORDER BY b.name"),
            (std::vector<std::string>{"1, Clover, 0", "2, Field mouse, 2",
                                      "1, Rabbit, 1", "1, Wheat, 0"}));
}

TEST(AggregationTest, TypedGroupingKeepsNullTogetherAndFirstOrigin) {
  Graph graph;
  NodeId a = graph.AddNode("A");
  NodeId b = graph.AddNode("B");
  NodeId c = graph.AddNode("C");
  NodeId d = graph.AddNode("D");
  graph.AddNode("E");
  graph.SetProperty(a, "group", int64_t{7});
  graph.SetProperty(b, "group", std::string("7"));
  graph.SetProperty(c, "group", int64_t{7});
  graph.SetProperty(a, "kind", std::string("one"));
  graph.SetProperty(c, "kind", std::string("two"));
  graph.SetProperty(b, "kind", std::string("one"));
  auto groups = Execute(graph,
                        "MATCH (a) RETURN a.group, count(a), "
                        "count(a.kind)");
  ASSERT_TRUE(groups.ok()) << groups.status();
  ASSERT_EQ(groups->rows.size(), 3);
  EXPECT_EQ(groups->rows[0][0].node, a);
  EXPECT_EQ(groups->rows[0][0].value, Value(int64_t{7}));
  EXPECT_EQ(groups->rows[0][1].value, Value(int64_t{2}));
  EXPECT_EQ(groups->rows[0][2].value, Value(int64_t{2}));
  EXPECT_EQ(groups->rows[1][0].node, b);
  EXPECT_EQ(groups->rows[1][0].value, Value(std::string("7")));
  EXPECT_EQ(groups->rows[1][1].value, Value(int64_t{1}));
  EXPECT_EQ(groups->rows[2][0].node, d);
  EXPECT_FALSE(groups->rows[2][0].value.has_value());
  EXPECT_EQ(groups->rows[2][1].value, Value(int64_t{2}));
  EXPECT_EQ(groups->rows[2][2].value, Value(int64_t{0}));
  auto multiple = Execute(graph, "MATCH (a) RETURN a.group, a.kind, count(*)");
  ASSERT_TRUE(multiple.ok()) << multiple.status();
  EXPECT_EQ(multiple->rows.size(), 4);
}

TEST(AggregationTest, CountsRelationshipsFromEitherDirection) {
  Graph graph;
  NodeId a = graph.AddNode("A");
  NodeId b = graph.AddNode("B");
  RelationshipId weighted = graph.AddRelationship(a, "LINK", b);
  graph.AddRelationship(a, "LINK", b);
  graph.SetRelationshipProperty(weighted, "weight", int64_t{0});
  EXPECT_EQ(Answers(graph,
                    "MATCH (a)-[r:LINK]->(b {name: 'B'}) "
                    "RETURN count(*), count(r), count(r.weight)"),
            (std::vector<std::string>{"2, 2, 1"}));
  EXPECT_EQ(Answers(graph,
                    "MATCH (a)-[r:LINK]->(b {name: 'B'}) "
                    "RETURN r.weight, count(r) ORDER BY r.weight"),
            (std::vector<std::string>{"0, 1", "null, 1"}));
}

TEST_F(RunTest, CountsMatchedPathsAndGroupsByPathFunction) {
  EXPECT_EQ(Answers(graph_,
                    "MATCH p = shortestPath((a {name: 'Tawny owl'})"
                    "-[:EATS*]-(b:Plant)) RETURN count(p)"),
            (std::vector<std::string>{"2"}));
  EXPECT_EQ(Answers(graph_,
                    "MATCH p = shortestPath((a {name: 'Tawny owl'})"
                    "-[:EATS*]-(b:Plant)) RETURN length(p), count(p) "
                    "ORDER BY length(p)"),
            (std::vector<std::string>{"2, 1", "4, 1"}));
  EXPECT_EQ(Answers(graph_,
                    "MATCH p = shortestPath((a {name: 'Tawny owl'})"
                    "-[:EATS*]-(b:Never)) RETURN count(p)"),
            (std::vector<std::string>{"0"}));
}

TEST_F(RunTest, WalksDownTheFoodChain) {
  EXPECT_EQ(Answers(graph_,
                    "MATCH (a {name: 'Red fox'})-[:EATS*2]->(c) "
                    "RETURN a.name, c.name"),
            (std::vector<std::string>{"Red fox, Clover", "Red fox, Wheat"}));
}

TEST_F(RunTest, FollowsRelationshipsBackwards) {
  // What eats the field mouse, and what eats what eats the wheat.
  EXPECT_EQ(Answers(graph_,
                    "MATCH (b {name: 'Field mouse'})<-[:EATS]-(a) "
                    "RETURN a.name"),
            (std::vector<std::string>{"Red fox", "Tawny owl"}));
  EXPECT_EQ(Answers(graph_,
                    "MATCH (w {name: 'Wheat'})<-[:EATS]-(m)<-[:EATS]-(a) "
                    "RETURN m.name, a.name"),
            (std::vector<std::string>{"Field mouse, Red fox",
                                      "Field mouse, Tawny owl"}));
}

TEST_F(RunTest, StartsInTheMiddle) {
  // The plan finds the field mouse, goes right to what it eats, then left to
  // what eats it.
  EXPECT_EQ(Answers(graph_,
                    "MATCH (a)-[:EATS]->(m {name: 'Field mouse'})-[:EATS]->(w) "
                    "RETURN a.name, w.name"),
            (std::vector<std::string>{"Red fox, Wheat", "Tawny owl, Wheat"}));
}

TEST_F(RunTest, FollowsARelationshipEitherWay) {
  // What the field mouse eats, then what eats it.
  EXPECT_EQ(Answers(graph_,
                    "MATCH (m {name: 'Field mouse'})-[:EATS]-(b) "
                    "RETURN b.name"),
            (std::vector<std::string>{"Wheat", "Red fox", "Tawny owl"}));
}

TEST_F(RunTest, DoesNotComeBackAlongTheSameRelationship) {
  // What else do the animals that eat a field mouse eat?
  EXPECT_EQ(Answers(graph_,
                    "MATCH (m {name: 'Field mouse'})<-[:EATS]-(a)-[:EATS]->(b) "
                    "RETURN a.name, b.name"),
            std::vector<std::string>{"Red fox, Rabbit"});
}

TEST(RelationshipRunTest, UsesEachRelationshipOnceAcrossAllHops) {
  Graph graph;
  NodeId ada = graph.AddNode("Ada");
  NodeId bob = graph.AddNode("Bob");
  graph.AddRelationship(ada, "KNOWS", bob);
  EXPECT_TRUE(Answers(graph,
                      "MATCH (a {name: 'Ada'})-[:KNOWS*2]-(b) "
                      "RETURN b.name")
                  .empty());

  // The plan starts at Bob, follows one relationship to Ada, filters on
  // her name, then follows the other from Bob. Either order works.
  graph.AddRelationship(ada, "KNOWS", bob);
  EXPECT_EQ(Answers(graph,
                    "MATCH (a)-[:KNOWS]-(b {name: 'Bob'})-[:KNOWS]-"
                    "(c {name: 'Ada'}) RETURN a.name, c.name"),
            (std::vector<std::string>{"Ada, Ada", "Ada, Ada"}));
  // A third hop would have to reuse the first or second relationship.
  EXPECT_TRUE(Answers(graph,
                      "MATCH (a {name: 'Ada'})-[:KNOWS*3]-(b) "
                      "RETURN b.name")
                  .empty());
}

TEST_F(RunTest, FollowsAnyOfSeveralTypes) {
  // What the rabbit eats, and where it lives.
  EXPECT_EQ(Answers(graph_,
                    "MATCH (r {name: 'Rabbit'})-[:EATS|LIVES_IN]->(b) "
                    "RETURN b.name"),
            (std::vector<std::string>{"Clover", "Meadow"}));
}

TEST_F(RunTest, FindsAShortestPath) {
  EXPECT_EQ(Answers(graph_,
                    "MATCH p = shortestPath((a {name: 'Tawny owl'})-[:EATS*]-"
                    "(b {name: 'Rabbit'})) RETURN p, length(p)"),
            std::vector<std::string>{
                "(Tawny owl)-[:EATS]->(Field mouse)<-[:EATS]-(Red fox)"
                "-[:EATS]->(Rabbit), 3"});
  // Following the arrows, there's no path from the owl to the rabbit, so
  // there's no row.
  EXPECT_TRUE(Answers(graph_,
                      "MATCH p = shortestPath((a {name: 'Tawny owl'})"
                      "-[:EATS*]->(b {name: 'Rabbit'})) RETURN p")
                  .empty());
}

TEST_F(RunTest, FiltersALaterNodeByName) {
  EXPECT_EQ(Answers(graph_,
                    "MATCH (a)-[:LIVES_IN]->(p {name: 'Meadow'}) "
                    "RETURN a.name"),
            (std::vector<std::string>{"Rabbit", "Field mouse"}));
}

TEST_F(RunTest, ReturnsDistinctRows) {
  // The fox and the owl both eat the field mouse, so it's in two rows, and
  // DISTINCT keeps one.
  EXPECT_EQ(Answers(graph_, "MATCH (a)-[:EATS]->(b) RETURN b.name").size(), 5);
  EXPECT_EQ(
      Answers(graph_, "MATCH (a)-[:EATS]->(b) RETURN DISTINCT b.name"),
      (std::vector<std::string>{"Rabbit", "Field mouse", "Clover", "Wheat"}));
  // DISTINCT compares values: the fox and the field mouse are both omnivores.
  EXPECT_EQ(Answers(graph_, "MATCH (a)-[:EATS]->(b) RETURN DISTINCT a.diet"),
            (std::vector<std::string>{"omnivore", "herbivore", "carnivore"}));
}

TEST(PlanTest, ResolvesSortKeysAgainstReturnedPathFunctions) {
  EXPECT_EQ(
      Explained("MATCH p = (a {name: 'Start'})-[:LINK* WSHORTEST(weight)]->"
                "(b:End) RETURN b.name, length(p), cost(p) "
                "ORDER BY COST(p) DESC, length(p), b.name LIMIT 2"),
      "NodeIndexSeek (a {name: 'Start'})\n"
      "NodeByLabelScan (b:End)\n"
      "CheapestPath (a)-[:LINK* WSHORTEST(weight)]->(b)\n"
      "Return b.name, length(p), cost(p)\n"
      "Sort cost(p) DESC, length(p) ASC, b.name ASC\nLimit 2\n");
  EXPECT_EQ(Explained("MATCH p = shortestPath((a)-[:LINK*]-(b)) "
                      "RETURN b.name ORDER BY length(p)"),
            "ORDER BY needs a returned path function, not length(p)");
  EXPECT_EQ(Explained("MATCH p = shortestPath((a)-[:LINK*]-(b)) "
                      "RETURN cost(p) ORDER BY cost(p)"),
            "a shortest path has no cost, as it counts hops");
}

TEST(PlanTest, ResolvesSortKeysAgainstReturnedProperties) {
  EXPECT_EQ(Explained("MATCH (a) RETURN DISTINCT a.name, a.weight_g "
                      "order by a.weight_g desc, a.name LIMIT 2"),
            "AllNodesScan (a)\nReturn DISTINCT a.name, a.weight_g\n"
            "Sort a.weight_g DESC, a.name ASC\nLimit 2\n");
  EXPECT_EQ(Explained("MATCH (a) RETURN a.name ORDER BY a.weight_g"),
            "ORDER BY needs a returned property, not a.weight_g");
}

TEST_F(RunTest, SortsBySeveralColumnsAndKeepsTiesStable) {
  EXPECT_EQ(
      Answers(graph_,
              "MATCH (a:Animal) RETURN a.name, a.diet "
              "ORDER BY a.diet"),
      (std::vector<std::string>{"Tawny owl, carnivore", "Rabbit, herbivore",
                                "Red fox, omnivore", "Field mouse, omnivore"}));
  EXPECT_EQ(
      Answers(graph_,
              "MATCH (a:Animal) RETURN a.name, a.diet "
              "ORDER BY a.diet DESC, a.name ASC LIMIT 2"),
      (std::vector<std::string>{"Field mouse, omnivore", "Red fox, omnivore"}));
}

TEST_F(RunTest, SortsShortestPathsByLengthBeforeLimiting) {
  const std::string match =
      "MATCH p = shortestPath((a {name: 'Tawny owl'})-[:EATS*]-(b:Plant)) ";
  EXPECT_EQ(
      Answers(graph_, match + "RETURN b.name, length(p) ORDER BY length(p)"),
      (std::vector<std::string>{"Wheat, 2", "Clover, 4"}));
  EXPECT_EQ(Answers(graph_, match + "RETURN b.name, length(p) "
                                    "ORDER BY length(p) DESC LIMIT 1"),
            (std::vector<std::string>{"Clover, 4"}));
  EXPECT_EQ(Answers(graph_, match + "RETURN DISTINCT length(p) "
                                    "ORDER BY length(p) DESC LIMIT 1"),
            (std::vector<std::string>{"4"}));
}

TEST(WeightedRunTest, SortsByCostAndLengthOfCheapestPaths) {
  Graph graph;
  std::istringstream facts(
      "(Ten:End)\n"
      "(TwoB:End)\n"
      "(TwoA:End)\n"
      "(Missing:End)\n"
      "(Start)-[:LINK {weight: 10}]->(Ten)\n"
      "(Start)-[:LINK {weight: 2}]->(TwoB)\n"
      "(Start)-[:LINK {weight: 1}]->(Via)\n"
      "(Via)-[:LINK {weight: 1}]->(TwoA)\n");
  ASSERT_EQ(LoadFacts(facts, graph), absl::OkStatus());
  const std::string match =
      "MATCH p = (a {name: 'Start'})-[:LINK* WSHORTEST(weight)]->(b:End) ";
  const std::string returns = "RETURN b.name, length(p), cost(p) ";
  EXPECT_EQ(
      Answers(graph, match + returns + "ORDER BY cost(p)"),
      (std::vector<std::string>{"TwoB, 1, 2", "TwoA, 2, 2", "Ten, 1, 10"}));
  EXPECT_EQ(Answers(graph, match + returns +
                               "ORDER BY cost(p), length(p) DESC LIMIT 2"),
            (std::vector<std::string>{"TwoA, 2, 2", "TwoB, 1, 2"}));
  EXPECT_EQ(Answers(graph, match + returns + "ORDER BY cost(p) DESC LIMIT 2"),
            (std::vector<std::string>{"Ten, 1, 10", "TwoB, 1, 2"}));
  EXPECT_EQ(
      Answers(graph, match + "RETURN DISTINCT cost(p) ORDER BY cost(p) DESC"),
      (std::vector<std::string>{"10", "2"}));
}

TEST_F(RunTest, SortsNumbersBeforeApplyingTheLimit) {
  EXPECT_EQ(Answers(graph_,
                    "MATCH (a:Animal) RETURN a.name, a.weight_g "
                    "ORDER BY a.weight_g LIMIT 2"),
            (std::vector<std::string>{"Field mouse, 25", "Tawny owl, 500"}));
  EXPECT_EQ(Answers(graph_,
                    "MATCH (a)-[:EATS]->(b) RETURN DISTINCT a.diet "
                    "ORDER BY a.diet LIMIT 2"),
            (std::vector<std::string>{"carnivore", "herbivore"}));
  auto empty =
      Execute(graph_, "MATCH (a) RETURN a.name ORDER BY a.name LIMIT 0");
  ASSERT_TRUE(empty.ok()) << empty.status();
  EXPECT_TRUE(empty->rows.empty());
  EXPECT_EQ(empty->columns, std::vector<std::string>{"a.name"});
}

TEST_F(RunTest, SortsMixedRelationshipPropertiesInBothDirections) {
  Graph graph;
  std::istringstream facts(
      "(A)-[:LINK {rank: 10}]->(Ten)\n"
      "(A)-[:LINK]->(Missing)\n"
      "(A)-[:LINK {rank: '2'}]->(Text)\n"
      "(A)-[:LINK {rank: 2}]->(Two)\n");
  ASSERT_EQ(LoadFacts(facts, graph), absl::OkStatus());
  const std::string query =
      "MATCH (a)-[r:LINK]->(b) RETURN b.name, r.rank "
      "ORDER BY r.rank";
  EXPECT_EQ(Answers(graph, query),
            (std::vector<std::string>{"Text, 2", "Two, 2", "Ten, 10",
                                      "Missing, null"}));
  EXPECT_EQ(Answers(graph, query + " DESC"),
            (std::vector<std::string>{"Missing, null", "Ten, 10", "Two, 2",
                                      "Text, 2"}));
}

TEST_F(RunTest, LimitsReturnedRows) {
  EXPECT_EQ(Explained("MATCH (a) RETURN DISTINCT a.name LIMIT 2"),
            "AllNodesScan (a)\nReturn DISTINCT a.name\nLimit 2\n");
  EXPECT_EQ(Answers(graph_, "MATCH (a:Animal) RETURN a.name limit 2"),
            (std::vector<std::string>{"Red fox", "Rabbit"}));
  // The first two EATS rows have the same diet. Duplicates don't use up LIMIT.
  EXPECT_EQ(Answers(graph_,
                    "MATCH (a)-[:EATS]->(b) "
                    "RETURN DISTINCT a.diet LIMIT 2"),
            (std::vector<std::string>{"omnivore", "herbivore"}));
  EXPECT_EQ(Answers(graph_, "MATCH (p:Plant) RETURN p.name LIMIT 99"),
            (std::vector<std::string>{"Clover", "Wheat"}));
  auto empty = Execute(graph_, "MATCH (a) RETURN a.name LIMIT 0");
  ASSERT_TRUE(empty.ok()) << empty.status();
  EXPECT_TRUE(empty->rows.empty());
  EXPECT_EQ(empty->columns, std::vector<std::string>{"a.name"});
}

TEST_F(RunTest, MatchesLabels) {
  EXPECT_EQ(
      Answers(graph_,
              "MATCH (a:Animal)-[:EATS]->(b:Plant) RETURN a.name, b.name"),
      (std::vector<std::string>{"Rabbit, Clover", "Field mouse, Wheat"}));
}

TEST_F(RunTest, FiltersAndReturnsProperties) {
  EXPECT_EQ(Answers(graph_,
                    "MATCH (a)-[:EATS]->(b) WHERE b.weight_g < 1000 "
                    "RETURN a.name, b.name, b.weight_g"),
            (std::vector<std::string>{"Red fox, Field mouse, 25",
                                      "Tawny owl, Field mouse, 25"}));
  // The clover has no weight, so it returns null.
  EXPECT_EQ(Answers(graph_,
                    "MATCH (a {name: 'Rabbit'})-[:EATS]->(b) "
                    "RETURN b.name, b.weight_g"),
            std::vector<std::string>{"Clover, null"});
}

TEST_F(RunTest, FiltersStrings) {
  auto matching = [this](const std::string& comparison) {
    return Answers(graph_,
                   "MATCH (a) WHERE a." + comparison + " RETURN a.name");
  };
  using Names = std::vector<std::string>;
  EXPECT_EQ(matching("name STARTS WITH 'R'"), Names({"Red fox", "Rabbit"}));
  EXPECT_EQ(matching("diet STARTS WITH 'om' AND a.weight_g < 100"),
            Names({"Field mouse"}));
  EXPECT_EQ(matching("name STARTS WITH 'r'"), Names());
  EXPECT_EQ(matching("diet STARTS WITH ''"),
            Names({"Red fox", "Rabbit", "Field mouse", "Tawny owl"}));
  EXPECT_EQ(matching("weight_g STARTS WITH '2'"), Names());
  EXPECT_EQ(matching("weight_g STARTS WITH 2"), Names());

  EXPECT_EQ(matching("name CONTAINS 'ed f'"), Names({"Red fox"}));
  EXPECT_EQ(matching("name CONTAINS 'Ed f'"), Names());
  EXPECT_EQ(matching("diet CONTAINS 'mni'"), Names({"Red fox", "Field mouse"}));
  EXPECT_EQ(matching("weight_g CONTAINS 2"), Names());
  EXPECT_EQ(matching("name ENDS WITH 'mouse'"), Names({"Field mouse"}));
  EXPECT_EQ(matching("name ENDS WITH 'Mouse'"), Names());
  EXPECT_EQ(matching("name ENDS WITH 'mou'"), Names());
  EXPECT_EQ(matching("diet ENDS WITH 'bivore'"), Names({"Rabbit"}));
  EXPECT_EQ(matching("weight_g ENDS WITH 0"), Names());
  for (const std::string op : {"CONTAINS", "ENDS WITH"}) {
    EXPECT_EQ(matching("diet " + op + " ''"),
              Names({"Red fox", "Rabbit", "Field mouse", "Tawny owl"}));
  }
}

TEST_F(RunTest, ComparesWithEachOperator) {
  // The animals weigh 6000, 2000, 25 and 500 grams, in the order they came.
  auto weighing = [this](const std::string& comparison) {
    return Answers(graph_, "MATCH (a:Animal) WHERE a.weight_g " + comparison +
                               " RETURN a.name");
  };
  using Names = std::vector<std::string>;
  EXPECT_EQ(weighing("= 2000"), Names({"Rabbit"}));
  EXPECT_EQ(weighing("<> 2000"),
            Names({"Red fox", "Field mouse", "Tawny owl"}));
  EXPECT_EQ(weighing("< 2000"), Names({"Field mouse", "Tawny owl"}));
  EXPECT_EQ(weighing("<= 2000"), Names({"Rabbit", "Field mouse", "Tawny owl"}));
  EXPECT_EQ(weighing("> 2000"), Names({"Red fox"}));
  EXPECT_EQ(weighing(">= 2000"), Names({"Red fox", "Rabbit"}));
  // A number and a string are never equal, and have no order.
  EXPECT_EQ(weighing("<> 'heavy'").size(), 4);
  EXPECT_EQ(weighing("< 'heavy'"), Names());
}

TEST_F(RunTest, SaysWhyItCannotExecuteAQuery) {
  // The parser's error, the planner's, and EXPLAIN, which asks for a plan.
  EXPECT_EQ(Answers(graph_, "MATCH (a RETURN a.name"),
            std::vector<std::string>{"expected ) at 9, not RETURN"});
  EXPECT_EQ(Answers(graph_, "MATCH (a) RETURN b.name"),
            std::vector<std::string>{"there's no variable called b"});
  EXPECT_EQ(Answers(graph_, "EXPLAIN MATCH (a) RETURN a.name"),
            std::vector<std::string>{
                "EXPLAIN asks for the plan, which PlanQuery and Explain give"});
}

TEST(WeightedRunTest, AddsUpTheWeightsOfACheapestPath) {
  std::istringstream facts(
      "(Ada)-[:KNOWS {weight: 30}]->(Bob)\n"
      "(Bob)-[:KNOWS {weight: 1}]->(Dee)\n"
      "(Ada)-[:KNOWS {weight: 2}]->(Cy)\n"
      "(Cy)-[:KNOWS {weight: 3}]->(Dee)\n");
  Graph graph;
  ASSERT_EQ(LoadFacts(facts, graph), absl::OkStatus());
  EXPECT_EQ(Answers(graph,
                    "MATCH p = (a {name: 'Ada'})-[:KNOWS* WSHORTEST(weight)]-"
                    "(b {name: 'Dee'}) RETURN p, length(p), cost(p)"),
            std::vector<std::string>{
                "(Ada)-[:KNOWS {weight: 2}]->(Cy)-[:KNOWS {weight: 3}]->(Dee), "
                "2, 5"});
}

TEST(WeightedRunTest, FiltersAndReturnsPropertiesOfTheMatchedRelationship) {
  std::istringstream facts(
      "(Ada)-[:KNOWS {weight: 2, source: 'Book'}]->(Bob)\n"
      "(Ada)-[:KNOWS {weight: 7}]->(Bob)\n"
      "(Ada)-[:KNOWS]->(Cy)\n");
  Graph graph;
  ASSERT_EQ(LoadFacts(facts, graph), absl::OkStatus());
  using Rows = std::vector<std::string>;
  EXPECT_EQ(Answers(graph,
                    "MATCH (a {name: 'Ada'})-[r:KNOWS]->(b) "
                    "RETURN b.name, r.weight"),
            Rows({"Bob, 2", "Bob, 7", "Cy, null"}));
  EXPECT_EQ(Answers(graph,
                    "MATCH (a)-[r:KNOWS]->(b) "
                    "WHERE r.weight < 5 AND r.source STARTS WITH 'Bo' "
                    "RETURN r.source, r.weight"),
            Rows({"Book, 2"}));
  EXPECT_EQ(Answers(graph, "MATCH (a)-[r:KNOWS]->(b) RETURN DISTINCT r.source"),
            Rows({"Book", "null"}));
  // An absent weight fails even the not-equal comparison.
  EXPECT_EQ(Answers(graph,
                    "MATCH (a)-[r:KNOWS]->(b) "
                    "WHERE r.weight <> 2 RETURN b.name, r.weight"),
            Rows({"Bob, 7"}));
  // Both expands start at Bob. Each has to remember which of the two
  // relationships to Ada it followed.
  EXPECT_EQ(Answers(graph,
                    "MATCH (a)-[r:KNOWS]->(b {name: 'Bob'})<-[s:KNOWS]-(c) "
                    "WHERE r.weight < 5 AND s.weight > 5 "
                    "RETURN r.weight, s.weight"),
            Rows({"2, 7"}));
}

TEST(WeightedRunTest, KeepsTheRelationshipIdEvenForAMissingProperty) {
  Graph graph;
  NodeId ada = graph.AddNode("Ada");
  NodeId bob = graph.AddNode("Bob");
  RelationshipId follows = graph.AddRelationship(ada, "FOLLOWS", bob);
  auto result =
      Execute(graph, "MATCH (a)-[r:FOLLOWS]->(b) RETURN b.name, r.weight");
  ASSERT_TRUE(result.ok()) << result.status();
  ASSERT_EQ(result->rows.size(), 1);
  ASSERT_EQ(result->rows[0].size(), 2);
  EXPECT_EQ(result->rows[0][0].node, bob);
  EXPECT_EQ(result->rows[0][0].relationship, kNoRelationship);
  EXPECT_EQ(result->rows[0][1].relationship, follows);
  EXPECT_FALSE(result->rows[0][1].value);
}

// People who all know each other, for patterns with many matches.
class LimitedRunTest : public ::testing::Test {
 protected:
  void SetUp() override {
    for (int i = 0; i < kPeople; ++i) {
      NodeId person = graph_.AddNode(absl::StrCat("P", i));
      graph_.SetLabel(person, "Person");
    }
    for (NodeId a = 0; a < kPeople; ++a) {
      for (NodeId b = 0; b < kPeople; ++b) {
        if (a != b) graph_.AddRelationship(a, "KNOWS", b);
      }
    }
  }

  absl::StatusOr<Result> RunWithin(const std::string& text,
                                   const RunLimits& limits) {
    absl::StatusOr<Query> query = Parse(text);
    if (!query.ok()) return query.status();
    absl::StatusOr<Plan> plan = PlanQuery(*query);
    if (!plan.ok()) return plan.status();
    return smollergraph::Run(*plan, graph_, limits);
  }

  static constexpr int kPeople = 12;
  Graph graph_;
};

TEST_F(LimitedRunTest, AnswersInFullOrWithAnErrorAtEachLimit) {
  // The steps are about a row, as a limit that falls in the last row of a
  // step is the one that could cut an answer short.
  for (const char* text :
       {"MATCH (a)-[:KNOWS]->(b)-[:KNOWS]->(c) RETURN a.name, c.name",
        "MATCH (a {name: 'P1'})-[:KNOWS]->(b)-[:KNOWS]->(c) RETURN c.name",
        "MATCH (a {name: 'P1'})-[:KNOWS]->(b) RETURN count(*)",
        "MATCH (a)-[:KNOWS]->(b)-[:KNOWS]->(c) RETURN count(*)",
        "MATCH (a)-[:KNOWS]->(b) RETURN DISTINCT b.name",
        "MATCH (a)-[:KNOWS]->(b) RETURN b.name, count(a) ORDER BY b.name",
        "MATCH (a)-[:KNOWS]->(b:Person) WHERE b.name <> 'P1' RETURN count(*)",
        "MATCH p = shortestPath((a)-[:KNOWS*]-(b)) RETURN p, length(p)"}) {
    absl::StatusOr<Result> whole = RunWithin(text, {});
    ASSERT_TRUE(whole.ok()) << whole.status();
    int answers = 0;
    int errors = 0;
    for (size_t bytes = 1; bytes < (size_t{1} << 21);
         bytes += bytes / 100 + 40) {
      absl::StatusOr<Result> result = RunWithin(text, {.bytes = bytes});
      if (!result.ok()) {
        EXPECT_TRUE(absl::IsResourceExhausted(result.status()));
        ++errors;
        continue;
      }
      ++answers;
      ASSERT_EQ(result->rows.size(), whole->rows.size()) << bytes << text;
      for (size_t i = 0; i < whole->rows.size(); ++i) {
        for (size_t j = 0; j < whole->rows[i].size(); ++j) {
          ASSERT_EQ(result->rows[i][j].value, whole->rows[i][j].value);
        }
      }
    }
    EXPECT_GT(answers, 0) << text;
    EXPECT_GT(errors, 0) << text;
  }
}

TEST_F(LimitedRunTest, SaysWhichLimitTheQueryPassed) {
  const std::string text = "MATCH (a)-[:KNOWS*5]->(b) RETURN count(*)";
  EXPECT_EQ(RunWithin(text, {.bytes = 1 << 20}).status(),
            absl::ResourceExhaustedError(
                "the query needs more than 1 MB for its rows, so start from a "
                "name or a label, or take fewer hops"));
  EXPECT_EQ(
      RunWithin(text, {.time = std::chrono::milliseconds(2)}).status(),
      absl::DeadlineExceededError("the query takes longer than 2 ms, so start "
                                  "from a name or a label, or take fewer "
                                  "hops"));
}

}  // namespace
}  // namespace smollergraph
