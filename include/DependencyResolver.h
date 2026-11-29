#pragma once

#include <functional>

/// DependencyResolver builds a dependency graph for any arbitrary Values
/// and resolves it into a vector of the Values in the order
/// that ensures that dependent Values are placed after those they depend on.
/// <p>
///	<b>Note: If custom Value type does not define overloaded operator `<` you may provide a Comparator functor,
///	that will be used to control the order in which Values will be processed.
///	This Comparator should indicate whether one value is less than the other.</b>
///	</p>
template <typename Value, typename Comparator = std::less<Value>>
class DependencyResolver
{
	/// An object that represents each unique value passed to DependencyResolver
	///	and carries information about it's dependencies.
	struct Node
	{
		const Value value;

		/// Comparator functor that is used to compare Value of two Nodes.
		const Comparator& comparator;

		/// A list of all other nodes that current node depends on.
		///
		/// <p>
		///	<b>Use dependsOn() method to determine whether current node depends on another</b>.
		///	</p>
		std::vector<Node*> dependencies{};

		/// Flag that is used by DependencyResolver during resolution process
		///	to detect whether given Node was already resolved.
		///
		///	<p>
		///	This helps avoid unnecessary iterations over the same nodes,
		///	which might occur when it is a part of several dependencies lists.
		///	</p>
		bool isResolved;

		std::uint32_t visitMark{ 0 };

		Node(Value value, const Comparator& comparator) :
			value(std::move(value)), comparator(comparator), isResolved(false) {}
		~Node() = default;

		bool operator==(const Node& other) const
		{
			return this->value == other.value;
		}

		bool operator<(const Node& other) const
		{
			if (this->dependencies.size() < other.dependencies.size()) {
				return true;
			}
			if (this->dependencies.size() == other.dependencies.size()) {
				return comparator(this->value, other.value);
			}

			return false;
		}
	};

	/// Custom functor that invokes Node's overloaded operator `<`.
	struct node_less
	{
		bool operator()(const Node* lhs, const Node* rhs) const
		{
			return *lhs < *rhs;
		}
	};

	/// A comparator object that will be used to determine whether one value is less than the other.
	///	This comparator is used to determine ordering in which nodes should be processed for the optimal resolution.
	const Comparator comparator;

	/// A container that holds nodes associated with each value that was added to DependencyResolver.
	Map<Value, Node*> nodes{};

	/// Looks up dependencies of a single node and places it into the result vector afterwards.
	void resolveNode(Node* const node, std::vector<Value>& result) const
	{
		if (node->isResolved) {
			return;
		}
		for (const auto& dependency : node->dependencies) {
			resolveNode(dependency, result);
		}
		result.push_back(node->value);
		node->isResolved = true;
	}

	enum class AddResult
	{
		kAdded,
		kSelfReference,
		kCyclic,
		kSuperfluous
	};

	std::uint32_t      visitEpoch{ 0 };
	std::vector<Node*> searchStack{};

	void newSearch()
	{
		if (++visitEpoch == 0) {
			for (const auto& [value, node] : nodes) {
				node->visitMark = 0;
			}
			visitEpoch = 1;
		}
	}

	bool reaches(Node* const from, const Node* const target)
	{
		newSearch();

		searchStack.clear();
		searchStack.push_back(from);
		from->visitMark = visitEpoch;

		while (!searchStack.empty()) {
			const Node* current = searchStack.back();
			searchStack.pop_back();
			for (const auto& dependency : current->dependencies) {
				if (dependency == target) {
					return true;
				}
				if (dependency->visitMark != visitEpoch) {
					dependency->visitMark = visitEpoch;
					searchStack.push_back(dependency);
				}
			}
		}
		return false;
	}

	AddResult tryAddDependency(Node* const parentNode, Node* const dependencyNode)
	{
		if (parentNode == dependencyNode) {
			return AddResult::kSelfReference;
		}
		if (reaches(dependencyNode, parentNode)) {
			return AddResult::kCyclic;
		}
		if (reaches(parentNode, dependencyNode)) {
			return AddResult::kSuperfluous;
		}
		parentNode->dependencies.push_back(dependencyNode);
		return AddResult::kAdded;
	}

	bool findPath(const Node* const from, const Node* const target, std::stack<Value>& path)
	{
		if (std::ranges::find(from->dependencies, target) != from->dependencies.end()) {
			path.push(target->value);
			path.push(from->value);
			return true;
		}
		for (const auto& dependency : from->dependencies) {
			if (dependency->visitMark == visitEpoch) {
				continue;
			}
			if (findPath(dependency, target, path)) {
				path.push(from->value);
				return true;
			}
			dependency->visitMark = visitEpoch;
		}
		return false;
	}

	std::stack<Value> cyclicPath(Node* const parentNode, Node* const dependencyNode)
	{
		std::stack<Value> path;
		newSearch();
		findPath(dependencyNode, parentNode, path);
		path.push(parentNode->value);
		return path;
	}

	Node* getOrCreateNode(const Value& value)
	{
		if (const auto it = nodes.find(value); it != nodes.end()) {
			return it->second;
		}
		const auto node = new Node(value, comparator);
		nodes.try_emplace(value, node);
		return node;
	}

public:
	DependencyResolver(const Comparator comparator = Comparator()) :
		comparator(std::move(comparator)) {}

	DependencyResolver(const std::vector<Value>& values,
		const Comparator                         comparator = Comparator()) :
		DependencyResolver(comparator)
	{
		for (const auto& value : values) {
			nodes.try_emplace(value, new Node(value, comparator));
		}
	}

	~DependencyResolver()
	{
		for (const auto& pair : nodes) {
			delete pair.second;
		}
	}

	/// Attempts to create a dependency rule between `parent` and `dependency` objects.
	///	If either of those objects were not present in the original vector they'll be added in-place.
	///
	/// <p>
	///	<b>May throw one of the following exceptions when Directed Acyclic Graph rules are being violated.</b>
	///	<list>
	///	CyclicDependencyException
	///	SuperfluousDependencyException
	///	SelfReferenceDependencyException
	///	</list>
	///	</p>
	void addDependency(const Value& parent, const Value& dependency)
	{
		const auto parentNode = getOrCreateNode(parent);
		const auto dependencyNode = getOrCreateNode(dependency);

		switch (tryAddDependency(parentNode, dependencyNode)) {
		case AddResult::kSelfReference:
			throw SelfReferenceDependencyException(parentNode->value);
		case AddResult::kCyclic:
			throw CyclicDependencyException(parent, dependency, cyclicPath(parentNode, dependencyNode));
		case AddResult::kSuperfluous:
			{
				std::stack<Value> path;
				newSearch();
				findPath(parentNode, dependencyNode, path);
				throw SuperfluousDependencyException(parent, dependency, path);
			}
		default:
			break;
		}
	}

	/// Wrapper function for addDependency
	void AddDependency(const Value& lhs, const Value& rhs)
	{
		const auto parentNode = getOrCreateNode(lhs);
		const auto dependencyNode = getOrCreateNode(rhs);

		switch (tryAddDependency(parentNode, dependencyNode)) {
		case AddResult::kSelfReference:
			REX::WARN("\t\tINFO - {} is referencing itself", describe(lhs));
			break;
		case AddResult::kCyclic:
			{
				auto               path = cyclicPath(parentNode, dependencyNode);
				std::ostringstream os;
				os << path.top();
				path.pop();
				while (!path.empty()) {
					os << " -> " << path.top();
					path.pop();
				}
				REX::WARN("\t\tINFO - {} and {} may depend on each other. Distribution might not work as expected. Ignore if using names as wildcards", describe(lhs), describe(rhs));
				REX::WARN("\t\t\tFull path: {}", os.str());
			}
			break;
		default:
			break;
		}
	}

	/// Add an isolated object to the resolver's graph.
	///
	/// Isolated object is the one that doesn't have any dependencies on the others.
	/// However, dependencies can be added later using addDependency() method.
	void AddIsolated(const Value& value)
	{
		if (!nodes.contains(value)) {
			nodes.try_emplace(value, new Node(value, comparator));
		}
	}

	/// Creates a vector that contains all values sorted topologically according to dependencies provided with addDependency method.
	[[nodiscard]] std::vector<Value> Resolve() const
	{
		std::vector<Value> result;

		/// A vector of nodes that are ordered in a way that would make resolution the most efficient
		///	by reducing number of lookups for all nodes to resolved the graph.
		std::vector<Node*> orderedNodes;

		std::transform(nodes.begin(), nodes.end(), std::back_inserter(orderedNodes), [](const auto& pair) {
			return pair.second;
		});
		// Sort nodes in correct order of processing.
		std::sort(orderedNodes.begin(), orderedNodes.end(), node_less());

		const auto value_less = [this](const Node* lhs, const Node* rhs) {
			return comparator(lhs->value, rhs->value);
		};
		for (const auto& node : orderedNodes) {
			std::ranges::sort(node->dependencies, value_less);
			node->isResolved = false;
		}

		for (const auto& node : orderedNodes) {
			resolveNode(node, result);
		}

		return result;
	}

	/// An exception thrown when DependencyResolver attempts to add current value as a dependency of itself.
	struct SelfReferenceDependencyException : std::exception
	{
		SelfReferenceDependencyException(const Value& current) :
			current(current)
		{}

		const Value& current;
	};

	/// An exception thrown when DependencyResolver attempts to add a dependency that will create a cycle (e.g. A -> B -> A)
	struct CyclicDependencyException : std::exception
	{
		CyclicDependencyException(Value first, Value second, std::stack<Value> path) :
			first(std::move(first)),
			second(std::move(second)),
			path(std::move(path))
		{}

		const Value             first;
		const Value             second;
		const std::stack<Value> path;
	};

	/// An exception thrown when DependencyResolver attempts to add a dependency that can be inferred implicitly.
	///	For example if (A -> B) and (B -> C) then (A -> C) is a superfluous dependency that is inferred from the first two.
	struct SuperfluousDependencyException : std::exception
	{
		SuperfluousDependencyException(Value current, Value superfluous, std::stack<Value> path) :
			current(std::move(current)),
			superfluous(std::move(superfluous)),
			path(std::move(path))
		{}

		const Value             current;
		const Value             superfluous;
		const std::stack<Value> path;
	};
};
