#include "smollergraph/parser.h"

#include <cstdint>
#include <string>
#include <vector>

#include "absl/status/statusor.h"
#include "gtest/gtest.h"

namespace smollergraph {
namespace {

TEST(ParserTest, ReadsAPattern) {
  absl::StatusOr<Query> query = Parse(
      "MATCH (a {name: 'Red fox'})-[:EATS]->(b)-[:EATS*2]->(c) "
      "RETURN DISTINCT b.name, c.name");
  ASSERT_TRUE(query.ok()) << query.status();
  ASSERT_EQ(query->nodes.size(), 3);
  EXPECT_EQ(query->nodes[0].variable, "a");
  ASSERT_EQ(query->nodes[0].properties.size(), 1);
  EXPECT_EQ(query->nodes[0].properties[0].value, Value(std::string("Red fox")));
  EXPECT_TRUE(query->nodes[2].properties.empty());
  ASSERT_EQ(query->relationships.size(), 2);
  EXPECT_EQ(query->relationships[0].types, std::vector<std::string>{"EATS"});
  EXPECT_EQ(query->relationships[1].hops, 2);
  EXPECT_TRUE(query->distinct);
  ASSERT_EQ(query->returns.size(), 2);
  EXPECT_EQ(query->returns[1].variable, "c");
  EXPECT_EQ(query->returns[1].key, "name");
}

TEST(ParserTest, ReadsARelationshipThatPointsLeft) {
  absl::StatusOr<Query> query =
      Parse("MATCH (b {name: 'Field mouse'})<-[:EATS]-(a) RETURN a.name");
  ASSERT_TRUE(query.ok()) << query.status();
  ASSERT_EQ(query->relationships.size(), 1);
  EXPECT_EQ(query->relationships[0].types, std::vector<std::string>{"EATS"});
  EXPECT_EQ(query->relationships[0].direction, Direction::kIn);
  EXPECT_EQ(query->nodes[1].variable, "a");
}

TEST(ParserTest, ReadsANamedRelationship) {
  absl::StatusOr<Query> query = Parse(
      "MATCH (a)<-[r:KNOWS|LIKES]-(b)-[:KNOWS]-(c) "
      "WHERE r.weight < 5 RETURN r.weight");
  ASSERT_TRUE(query.ok()) << query.status();
  ASSERT_EQ(query->relationships.size(), 2);
  EXPECT_EQ(query->relationships[0].variable, "r");
  EXPECT_EQ(query->relationships[0].direction, Direction::kIn);
  EXPECT_EQ(query->relationships[0].types,
            (std::vector<std::string>{"KNOWS", "LIKES"}));
  EXPECT_TRUE(query->relationships[1].variable.empty());
}

TEST(ParserTest, RefusesANamedListOfRelationships) {
  // Even *1 binds a list in Cypher.
  for (std::string hops : {"*", "*1", "*2"}) {
    auto query = Parse("MATCH (a)-[r:KNOWS" + hops + "]-(b) RETURN r.weight");
    EXPECT_EQ(query.status().message(),
              "expected ] (a variable can't name a list of relationships yet) "
              "at 18, not *");
  }
}

TEST(ParserTest, TellsAVariableNamedDistinctFromTheKeyword) {
  auto query = Parse("MATCH ()-[distinct:EATS]->() RETURN distinct.source");
  ASSERT_TRUE(query.ok()) << query.status();
  EXPECT_FALSE(query->distinct);
  EXPECT_EQ(query->returns[0].variable, "distinct");
  query = Parse("MATCH ()-[distinct:EATS]->() RETURN DISTINCT distinct.source");
  ASSERT_TRUE(query.ok()) << query.status();
  EXPECT_TRUE(query->distinct);
}

TEST(ParserTest, ReadsAShortestPath) {
  absl::StatusOr<Query> query = Parse(
      "MATCH p = shortestPath((a {name: 'Tawny owl'})-[:EATS*]-(b {name: "
      "'Rabbit'})) RETURN p, length(p)");
  ASSERT_TRUE(query.ok()) << query.status();
  EXPECT_EQ(query->path, "p");
  ASSERT_EQ(query->relationships.size(), 1);
  EXPECT_EQ(query->relationships[0].hops, kAnyHops);
  EXPECT_EQ(query->relationships[0].direction, Direction::kBoth);
  ASSERT_EQ(query->returns.size(), 2);
  EXPECT_EQ(query->returns[0].variable, "p");
  EXPECT_EQ(query->returns[0].key, "");
  EXPECT_EQ(query->returns[1].function, "length");
}

TEST(ParserTest, ReadsACheapestPath) {
  absl::StatusOr<Query> query = Parse(
      "MATCH p = (a {name: 'Ada'})-[:KNOWS* WSHORTEST(weight)]-(b {name: "
      "'Dee'}) RETURN p, cost(p)");
  ASSERT_TRUE(query.ok()) << query.status();
  EXPECT_EQ(query->path, "p");
  EXPECT_FALSE(query->shortest);
  ASSERT_EQ(query->relationships.size(), 1);
  EXPECT_EQ(query->relationships[0].hops, kAnyHops);
  EXPECT_EQ(query->relationships[0].weight, "weight");
  EXPECT_EQ(query->returns[1].function, "cost");
}

TEST(ParserTest, ReadsSeveralTypes) {
  absl::StatusOr<Query> query = Parse(
      "MATCH p = shortestPath((u {name: 'Ben'})-[:MemberOf|AdminTo*]->"
      "(g {name: 'Domain Admins'})) RETURN p");
  ASSERT_TRUE(query.ok()) << query.status();
  ASSERT_EQ(query->relationships.size(), 1);
  EXPECT_EQ(query->relationships[0].types,
            (std::vector<std::string>{"MemberOf", "AdminTo"}));
  EXPECT_EQ(query->relationships[0].hops, kAnyHops);
}

TEST(ParserTest, ReadsWhereAndProperties) {
  absl::StatusOr<Query> query = Parse(
      "MATCH (a:Animal {legs: 2})-[:EATS]->(b) WHERE b.weight_g < 1000 AND "
      "b.diet <> 'herbivore' RETURN a.name, b.weight_g");
  ASSERT_TRUE(query.ok()) << query.status();
  EXPECT_EQ(query->nodes[0].label, "Animal");
  EXPECT_EQ(query->nodes[0].properties[0].value, Value(int64_t{2}));
  ASSERT_EQ(query->where.size(), 2);
  EXPECT_EQ(query->where[0].property.key, "weight_g");
  EXPECT_EQ(query->where[0].op, "<");
  EXPECT_EQ(query->where[1].value, Value(std::string("herbivore")));
  EXPECT_EQ(query->returns[1].key, "weight_g");
}

TEST(ParserTest, ReadsStartsWithAsOneComparison) {
  absl::StatusOr<Query> query =
      Parse("MATCH (a) WHERE a.name sTaRtS wItH 'Ra' RETURN a.name");
  ASSERT_TRUE(query.ok()) << query.status();
  ASSERT_EQ(query->where.size(), 1);
  EXPECT_EQ(query->where[0].property.key, "name");
  EXPECT_EQ(query->where[0].op, "STARTS WITH");
  EXPECT_EQ(query->where[0].value, Value(std::string("Ra")));
  EXPECT_EQ(Parse("MATCH (a) WHERE a.name STARTS 'Ra' RETURN a.name")
                .status()
                .message(),
            "expected WITH at 30, not Ra");
}

TEST(ParserTest, ReadsContainsAndEndsWith) {
  absl::StatusOr<Query> query = Parse(
      "MATCH (a) WHERE a.name cOnTaInS 'ed' AND a.name eNdS wItH 'fox' "
      "RETURN a.name");
  ASSERT_TRUE(query.ok()) << query.status();
  ASSERT_EQ(query->where.size(), 2);
  EXPECT_EQ(query->where[0].op, "CONTAINS");
  EXPECT_EQ(query->where[1].op, "ENDS WITH");
  EXPECT_EQ(Parse("MATCH (a) WHERE a.name ENDS 'fox' RETURN a.name")
                .status()
                .message(),
            "expected WITH at 28, not fox");
}

TEST(ParserTest, ReadsKeywordsInAnyCase) {
  absl::StatusOr<Query> query =
      Parse("explain match (a)-[:IS_A]->() return a.name");
  ASSERT_TRUE(query.ok()) << query.status();
  EXPECT_TRUE(query->explain);
  EXPECT_EQ(query->nodes[1].variable, "");
}

TEST(ParserTest, ReadsPathFunctionsInSortKeys) {
  auto query = Parse(
      "MATCH p = (a)-[:LINK* WSHORTEST(weight)]-(b) "
      "RETURN b.name, length(p), cost(p) "
      "ORDER BY CoSt(p) DESC, b.name ASC, LENGTH(p) LIMIT 2");
  ASSERT_TRUE(query.ok()) << query.status();
  ASSERT_EQ(query->order_by.size(), 3);
  EXPECT_EQ(query->order_by[0].function, "cost");
  EXPECT_EQ(query->order_by[0].property.variable, "p");
  EXPECT_TRUE(query->order_by[0].property.key.empty());
  EXPECT_TRUE(query->order_by[0].descending);
  EXPECT_TRUE(query->order_by[1].function.empty());
  EXPECT_EQ(query->order_by[1].property.variable, "b");
  EXPECT_EQ(query->order_by[1].property.key, "name");
  EXPECT_FALSE(query->order_by[1].descending);
  EXPECT_EQ(query->order_by[2].function, "length");
  EXPECT_EQ(query->order_by[2].property.variable, "p");
  EXPECT_FALSE(query->order_by[2].descending);
  EXPECT_EQ(query->limit, 2u);
}

TEST(ParserTest, ReadsCountsAndSortKeys) {
  auto query = Parse(
      "MATCH (a) RETURN CoUnT(*), count(a), count(a.legs) "
      "ORDER BY count(a.legs) DESC, COUNT(*) ASC");
  ASSERT_TRUE(query.ok()) << query.status();
  ASSERT_EQ(query->returns.size(), 3);
  EXPECT_EQ(query->returns[0].function, "count");
  EXPECT_EQ(query->returns[0].variable, "*");
  EXPECT_TRUE(query->returns[0].key.empty());
  EXPECT_EQ(query->returns[1].variable, "a");
  EXPECT_TRUE(query->returns[1].key.empty());
  EXPECT_EQ(query->returns[2].variable, "a");
  EXPECT_EQ(query->returns[2].key, "legs");
  ASSERT_EQ(query->order_by.size(), 2);
  EXPECT_EQ(query->order_by[0].function, "count");
  EXPECT_EQ(query->order_by[0].property.key, "legs");
  EXPECT_TRUE(query->order_by[0].descending);
  EXPECT_EQ(query->order_by[1].property.variable, "*");
  EXPECT_FALSE(query->order_by[1].descending);
}

TEST(ParserTest, RefusesDistinctCountExplicitly) {
  EXPECT_EQ(Parse("MATCH (a) RETURN count(DISTINCT a)").status().message(),
            "count(DISTINCT ...) is not supported at 23");
  EXPECT_FALSE(Parse("MATCH (a) RETURN count()").ok());
  EXPECT_FALSE(Parse("MATCH (a) RETURN count(*.name)").ok());
  EXPECT_FALSE(Parse("MATCH (a) RETURN count(length(a))").ok());
  EXPECT_FALSE(Parse("MATCH (a) RETURN count(a, a.name)").ok());
  // DISTINCT can be the actual variable or a property qualifier.
  auto query = Parse(
      "MATCH (distinct) RETURN count(distinct), "
      "count(distinct.name)");
  ASSERT_TRUE(query.ok()) << query.status();
  EXPECT_EQ(query->returns[0].variable, "distinct");
  EXPECT_EQ(query->returns[1].key, "name");
}

TEST(ParserTest, RejectsIncompleteSortKeys) {
  for (const auto& suffix :
       {"ORDER", "ORDER BY", "ORDER BY a.", "ORDER BY a.name,",
        "ORDER BY a.name sideways", "ORDER BY length(", "ORDER BY cost()",
        "ORDER BY length(p.name)", "ORDER BY count(", "ORDER BY p",
        "ORDER BY length(p) + 1"}) {
    const std::string input = std::string("MATCH (a) RETURN a.name ") + suffix;
    EXPECT_FALSE(Parse(input).ok()) << input;
  }
}

TEST(ParserTest, ReportsWhereALimitIsMissingOrInvalid) {
  EXPECT_EQ(Parse("MATCH (a) RETURN a.name LIMIT").status().message(),
            "expected a non-negative row count at 29, not the end");
  EXPECT_EQ(Parse("MATCH (a) RETURN a.name LIMIT -1").status().message(),
            "expected a non-negative row count at 30, not -");
  EXPECT_EQ(
      Parse("MATCH (a) RETURN a.name LIMIT 18446744073709551616")
          .status()
          .message(),
      "expected a non-negative row count at 30, not 18446744073709551616");
}

TEST(ParserTest, SaysWhatItExpected) {
  EXPECT_EQ(Parse("MATCH (a RETURN a.name").status().message(),
            "expected ) at 9, not RETURN");
  EXPECT_EQ(
      Parse("MATCH p = (a)-[:EATS* WSHORTEST]-(b) RETURN p").status().message(),
      "expected ( at 31, not ]");
  EXPECT_EQ(Parse("MATCH (a)<-[:EATS]->(b) RETURN b.name").status().message(),
            "expected ( at 19, not >");
  EXPECT_EQ(Parse("MATCH (a)-[:EATS*20]->(b) RETURN b.name").status().message(),
            "expected a number of hops from 1 to 10 at 17, not 20");
  EXPECT_EQ(Parse("MATCH (a)-[:EATS|]->(b) RETURN b.name").status().message(),
            "expected a relationship type at 17, not ]");
  EXPECT_EQ(
      Parse("MATCH (a) WHERE a.legs is 2 RETURN a.name").status().message(),
      "expected a comparison at 23, not is");
  EXPECT_EQ(Parse("MATCH (a:) RETURN a.name").status().message(),
            "expected a label at 9, not )");
  EXPECT_EQ(Parse("MATCH (a) RETURM a.name").status().message(),
            "expected RETURN at 10, not RETURM");
  EXPECT_EQ(Parse("MATCH p = shortestPath((a)-[:EATS*]-(b)) RETURN size(p)")
                .status()
                .message(),
            "expected length, cost or count at 48, not size");
}

}  // namespace
}  // namespace smollergraph
