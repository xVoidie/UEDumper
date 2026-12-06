#pragma once

#include "Core/Reflection/Struct.hpp"

#include <map>
#include <string>
#include <utility>
#include <vector>

namespace Live
{
	class StructGraph
	{
	public:
		using Node = Reflection::Struct*;
		using NodeAndMember = std::pair<Node, std::string>;
		using DestinationNode = Node;

		void Clear();

		bool AddNode(Node newNode);

		bool RemoveNode(Node nodeToRemove);

		[[nodiscard]] bool ContainsNode(Node searchNode) const;

		bool AddEdge(const NodeAndMember& from, DestinationNode to);

		[[nodiscard]] bool ContainsEdge(const NodeAndMember& from, DestinationNode to) const;

		[[nodiscard]] std::vector<std::vector<NodeAndMember>> FindAllPaths(Node start, const NodeAndMember& destination) const;

		[[nodiscard]] const std::vector<Node>& Nodes() const { return nodes; }

		[[nodiscard]] const std::map<NodeAndMember, std::vector<DestinationNode>>& Edges() const { return edges; }

	private:
		std::vector<Node> nodes;
		std::map<NodeAndMember, std::vector<DestinationNode>> edges;
	};
}
