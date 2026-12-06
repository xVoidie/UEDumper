#include "Core/Live/StructGraph.hpp"

#include <algorithm>
#include <deque>
#include <unordered_set>

namespace
{
	using NodeAndMember = Live::StructGraph::NodeAndMember;

	std::string UniqueKeyForPath(const std::vector<NodeAndMember>& path)
	{
		std::string key = std::to_string(path.size());

		for (const auto& [node, member] : path)
			key += ":" + node->cppName + ":" + member;

		return key;
	}
}

void Live::StructGraph::Clear()
{
	nodes.clear();
	edges.clear();
}

bool Live::StructGraph::AddNode(const Node newNode)
{
	if (ContainsNode(newNode))
		return false;

	nodes.push_back(newNode);

	return true;
}

bool Live::StructGraph::RemoveNode(const Node nodeToRemove)
{
	const auto node = std::ranges::find(nodes, nodeToRemove);
	if (node == nodes.end())
		return false;

	nodes.erase(node);

	std::erase_if(edges,
	              [nodeToRemove](const auto& edge)
	              {
		              return edge.first.first == nodeToRemove || std::ranges::find(edge.second, nodeToRemove) != edge.second.end();
	              });

	return true;
}

bool Live::StructGraph::ContainsNode(const Node searchNode) const
{
	return std::ranges::find(nodes, searchNode) != nodes.end();
}

bool Live::StructGraph::AddEdge(const NodeAndMember& from, const DestinationNode to)
{
	AddNode(from.first);
	AddNode(to);

	if (ContainsEdge(from, to))
		return false;

	edges[from].push_back(to);

	return true;
}

bool Live::StructGraph::ContainsEdge(const NodeAndMember& from, const DestinationNode to) const
{
	const auto destinations = edges.find(from);
	if (destinations == edges.end())
		return false;

	return std::ranges::find(destinations->second, to) != destinations->second.end();
}

std::vector<std::vector<Live::StructGraph::NodeAndMember>> Live::StructGraph::FindAllPaths(const Node start, const NodeAndMember& destination) const
{
	std::vector<std::vector<NodeAndMember>> allPaths;
	std::unordered_set<std::string> visitedPaths;
	std::deque<std::pair<NodeAndMember, std::vector<NodeAndMember>>> queue;

	for (const auto& member : start->definedMembers)
	{
		NodeAndMember queuedNode(start, member.name);
		queue.emplace_back(queuedNode, std::vector{ queuedNode });
	}

	while (!queue.empty())
	{
		auto [node, path] = std::move(queue.front());
		queue.pop_front();

		if (node.first == destination.first && (node.second == destination.second || destination.second.empty()))
		{
			auto key = UniqueKeyForPath(path);
			if (visitedPaths.contains(key))
				continue;

			allPaths.push_back(path);
			visitedPaths.insert(std::move(key));
			continue;
		}

		const auto neighbours = edges.find(node);
		if (neighbours == edges.end())
			continue;

		bool cycleDetected = false;

		for (const auto neighbour : neighbours->second)
		{
			for (const auto& neighbourMember : neighbour->definedMembers)
			{
				NodeAndMember nextNode(neighbour, neighbourMember.name);

				if (std::ranges::find(path, nextNode) != path.end())
					cycleDetected = true;

				if (cycleDetected)
					continue;

				auto nextPath = path;
				nextPath.push_back(nextNode);
				queue.emplace_back(std::move(nextNode), std::move(nextPath));
			}
		}
	}

	return allPaths;
}
