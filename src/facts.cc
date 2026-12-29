#include "smollergraph/facts.h"

#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "absl/status/statusor.h"
#include "absl/strings/str_cat.h"
#include "smollergraph/parser.h"

namespace smollergraph {
namespace {

// A node or a relationship type in a fact, with a node's label after a colon,
// and the properties in braces after that, as in "Red fox:Animal {legs: 4}".
struct Part {
  std::string_view text;
  std::string_view label;
  std::vector<Property> properties;
};

absl::Status TooLong(std::string_view field, size_t limit) {
  return absl::InvalidArgumentError(
      absl::StrCat(field, " exceeds ", limit, " bytes"));
}

// The properties are written as in Cypher, so our parser reads them.
absl::Status ReadPart(std::string_view text, std::string_view field, size_t max,
                      Part& part) {
  part = {text, {}, {}};
  if (size_t open = text.find(" {"); open != std::string_view::npos) {
    absl::StatusOr<std::vector<Property>> properties =
        ParseProperties(text.substr(open + 1));
    if (!properties.ok()) return properties.status();
    part = {text.substr(0, open), {}, *std::move(properties)};
  }
  if (size_t colon = part.text.find(':'); colon != std::string_view::npos) {
    part.label = part.text.substr(colon + 1);
    part.text = part.text.substr(0, colon);
    if (part.label.empty()) return absl::InvalidArgumentError("empty label");
    if (part.label.size() > Graph::kMaxLabel) {
      return TooLong("label", Graph::kMaxLabel);
    }
  }
  if (part.text.empty()) {
    return absl::InvalidArgumentError(absl::StrCat("empty ", field));
  }
  if (part.text.size() > max) return TooLong(field, max);
  if (part.text.find_first_of("()[]{}") != std::string_view::npos) {
    return absl::InvalidArgumentError(
        absl::StrCat("unexpected bracket in ", field));
  }
  for (const Property& property : part.properties) {
    const std::string* string = std::get_if<std::string>(&property.value);
    // A node's name is in its record, so it isn't a property to set.
    if (property.key == "name") {
      return absl::InvalidArgumentError("name cannot be set as a property");
    }
    if (property.key.size() > Graph::kMaxKey) {
      return TooLong("property key", Graph::kMaxKey);
    }
    if (string != nullptr && string->size() > Graph::kMaxString) {
      return TooLong("string value", Graph::kMaxString);
    }
  }
  return absl::OkStatus();
}

NodeId AddWithProperties(Graph& graph, const Part& part) {
  NodeId node = graph.AddNode(part.text);
  if (!part.label.empty()) graph.SetLabel(node, part.label);
  for (const Property& property : part.properties) {
    graph.SetProperty(node, property.key, property.value);
  }
  return node;
}

}  // namespace

absl::Status LoadFacts(std::istream& in, Graph& graph) {
  constexpr std::string_view kUtf8Bom = "\xEF\xBB\xBF";
  std::string line;
  size_t number = 0;
  while (std::getline(in, line)) {
    ++number;
    if (number == 1 && line.starts_with(kUtf8Bom)) {
      line.erase(0, kUtf8Bom.size());
    }
    if (line.ends_with('\r')) line.pop_back();
    // Keep the original spacing in the error message.
    std::string_view fact = line;
    while (fact.ends_with(' ') || fact.ends_with('\t')) fact.remove_suffix(1);
    if (fact.empty() || fact.starts_with('#')) continue;
    auto error = [&](std::string_view reason) {
      return absl::InvalidArgumentError(
          absl::StrCat("line ", number, ": ", reason, ": ", line));
    };
    if (!fact.starts_with('(')) return error("expected '('");
    if (!fact.ends_with(')')) return error("expected ')'");
    // What's inside the first and the last bracket.
    std::string_view text = fact.substr(1, fact.size() - 2);
    size_t open = text.find(")-[:");
    size_t close = text.find("]->(");
    // A fact is a node on its own, or a node, a relationship and a node.
    bool single =
        open == std::string_view::npos && close == std::string_view::npos;
    if (!single && (close == std::string_view::npos || open >= close)) {
      return error("expected (node)-[:type]->(node)");
    }
    Part first;
    absl::Status status =
        ReadPart(text.substr(0, open), "node name", Graph::kMaxName, first);
    if (!status.ok()) return error(status.message());
    if (single) {
      AddWithProperties(graph, first);
      continue;
    }
    Part type;
    status = ReadPart(text.substr(open + 4, close - open - 4),
                      "relationship type", Graph::kMaxType, type);
    if (!status.ok()) return error(status.message());
    Part last;
    status =
        ReadPart(text.substr(close + 4), "node name", Graph::kMaxName, last);
    if (!status.ok()) return error(status.message());

    NodeId from = AddWithProperties(graph, first);
    NodeId to = AddWithProperties(graph, last);
    RelationshipId relationship = graph.AddRelationship(from, type.text, to);
    for (const Property& property : type.properties) {
      graph.SetRelationshipProperty(relationship, property.key, property.value);
    }
  }
  return absl::OkStatus();
}

}  // namespace smollergraph
