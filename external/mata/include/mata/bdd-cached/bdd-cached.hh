/** @file
 * @brief Shared-Forest BDD built on top of @c mata::bdd structures.
 */

#ifndef MATA_BDD_CACHED_HH_
#define MATA_BDD_CACHED_HH_

#include <cstdint>
#include <functional>
#include <ostream>
#include <string>
#include <unordered_map>
#include <vector>

#include "mata/bdd/bdd.hh"
#include "mata/bdd/delta.hh"
#include "mata/bdd/types.hh"
#include "mata/nft/nft.hh"

namespace mata::bdd_cached {

using State  = mata::bdd::State;
using Level  = mata::bdd::Level;
using Levels = mata::bdd::Levels;
using Delta  = mata::bdd::Delta;
using Symbol = mata::Symbol;

constexpr Symbol ZERO = mata::bdd::ZERO;
constexpr Symbol ONE  = mata::bdd::ONE;

extern const std::string TYPE_BDD;

/**
 * @brief Lightweight node ID inside @c BddForest.
 */
struct Node {
	State id{0};

	constexpr Node() = default;
	constexpr Node(State state_id) noexcept : id(state_id) {}
	constexpr operator State() const noexcept { return id; }
};

struct NodeKey {
	Level level;
	State low;
	State high;

	bool operator==(const NodeKey& other) const noexcept {
		return level == other.level && low == other.low && high == other.high;
	}
};

struct NodeKeyHash {
	size_t operator()(const NodeKey& k) const noexcept {
		uint64_t h = static_cast<uint64_t>(k.level) * 1099511628211ULL;
		h ^= static_cast<uint64_t>(k.low)  + 0x9e3779b97f4a7c15ULL + (h << 6) + (h >> 2);
		h ^= static_cast<uint64_t>(k.high) + 0x9e3779b97f4a7c15ULL + (h << 6) + (h >> 2);
		return static_cast<size_t>(h);
	}
};

enum class BoolOp : uint8_t {
	And,
	Or,
	Xor,
	Diff,
	Imp,
	Xnor
};

struct OpKey {
	BoolOp op;
	State lhs;
	State rhs;

	bool operator==(const OpKey& other) const noexcept {
		return op == other.op && lhs == other.lhs && rhs == other.rhs;
	}
};

struct OpKeyHash {
	size_t operator()(const OpKey& k) const noexcept {
		uint64_t h = static_cast<uint64_t>(k.op) * 14695981039346656037ULL;
		h ^= static_cast<uint64_t>(k.lhs) + 0x9e3779b97f4a7c15ULL + (h << 6) + (h >> 2);
		h ^= static_cast<uint64_t>(k.rhs) + 0x9e3779b97f4a7c15ULL + (h << 6) + (h >> 2);
		return static_cast<size_t>(h);
	}
};

class BddForest;

/**
 * @brief @c mata::bdd::Bdd extended with a shared @c BddForest pointer and boolean operators.
 *
 * Keeps all existing @c mata::bdd::Bdd functionality intact (standalone mode when @c forest_ == nullptr).
 */
class Bdd : public mata::bdd::Bdd {
  private:
	using super = mata::bdd::Bdd;

	BddForest* forest_{nullptr};
	Node root_{0};

  public:
	using super::Bdd;
	explicit Bdd(const super& other) : super(other) {}
	explicit Bdd(super&& other) noexcept : super(std::move(other)) {}

	Bdd() = default;
	Bdd(BddForest* forest, Node root) noexcept
		: super(1), forest_(forest), root_(root) {}

	Bdd(const Bdd&) = default;
	Bdd(Bdd&&) noexcept = default;
	Bdd& operator=(const Bdd&) = default;
	Bdd& operator=(Bdd&&) noexcept = default;

	bool has_forest() const noexcept { return forest_ != nullptr; }
	BddForest* forest() const noexcept { return forest_; }
	Node root() const noexcept { return root_; }

	bool operator==(const Bdd& other) const noexcept {
		return forest_ == other.forest_ && root_.id == other.root_.id;
	}
	bool operator!=(const Bdd& other) const noexcept {
		return !(*this == other);
	}

	Bdd operator~() const;
	Bdd operator&(const Bdd& other) const;
	Bdd operator|(const Bdd& other) const;
	Bdd operator^(const Bdd& other) const;
	Bdd operator-(const Bdd& other) const;

	Bdd& operator&=(const Bdd& other) { return *this = *this & other; }
	Bdd& operator|=(const Bdd& other) { return *this = *this | other; }
	Bdd& operator^=(const Bdd& other) { return *this = *this ^ other; }
	Bdd& operator-=(const Bdd& other) { return *this = *this - other; }

	Bdd ite(const Bdd& then_branch, const Bdd& else_branch) const;
	Bdd exists(size_t var) const;
	Bdd exists(const std::function<bool(size_t)>& pred) const;
	Bdd forall(size_t var) const { return ~((~*this).exists(var)); }
	Bdd forall(const std::function<bool(size_t)>& pred) const { return ~((~*this).exists(pred)); }

	size_t nodecount() const;
	mata::bdd::Bdd export_bdd() const;
	mata::nft::Nft to_nft() const;
	std::string print_to_dot() const;
	void print_to_dot(std::ostream& output) const;
};

class BddForest {
  public:
	using Node = mata::bdd_cached::Node;

  private:
	size_t num_vars_;
	mata::bdd::Bdd storage_;

	Node false_node_{0};
	Node true_node_{0};

	std::vector<Node> low_child_{};
	std::vector<Node> high_child_{};

	std::unordered_map<NodeKey, Node, NodeKeyHash> unique_table_{};
	std::unordered_map<OpKey, Node, OpKeyHash> apply_cache_{};
	std::unordered_map<State, Node> not_cache_{};

  public:
	explicit BddForest(size_t num_vars = 1);

	BddForest(const BddForest&) = default;
	BddForest(BddForest&&) noexcept = default;
	BddForest& operator=(const BddForest&) = default;
	BddForest& operator=(BddForest&&) noexcept = default;

	size_t num_of_vars() const noexcept { return num_vars_; }
	size_t num_of_levels() const noexcept { return storage_.num_of_levels(); }
	size_t num_of_nodes() const noexcept { return storage_.num_of_states(); }

	Node false_node() const noexcept { return false_node_; }
	Node true_node() const noexcept { return true_node_; }

	bool is_terminal(Node u) const noexcept { return u == false_node_ || u == true_node_; }

	Level level_of(Node u) const noexcept { return storage_.levels[u]; }
	size_t var_of(Node u) const noexcept { return static_cast<size_t>(storage_.levels[u]) - 1; }

	Node low(Node u) const noexcept { return low_child_[u]; }
	Node high(Node u) const noexcept { return high_child_[u]; }

	const mata::bdd::Bdd& raw_bdd() const noexcept { return storage_; }

	bool is_valid() const;

	Node mk(size_t var, Node low, Node high);
	Node ithvar(size_t var, bool polarity = true);

	Node apply_not(Node u);
	Node apply(BoolOp op, Node u, Node v);
	Node ite(Node f, Node g, Node h);

	Node exists(Node u, size_t var);
	Node exists(Node u, const std::function<bool(size_t)>& pred);

	Bdd constant_false() noexcept { return Bdd(this, false_node_); }
	Bdd constant_true() noexcept { return Bdd(this, true_node_); }
	Bdd var(size_t idx, bool polarity = true) { return Bdd(this, ithvar(idx, polarity)); }
	Bdd make_bdd(Node root) noexcept { return Bdd(this, root); }

	size_t subgraph_nodecount(Node root) const;

	mata::bdd::Bdd export_bdd(Node root) const;
	mata::nft::Nft to_nft(Node root) const;

	std::string print_to_dot(Node root) const;
	void print_to_dot(Node root, std::ostream& output) const;

	void clear();

  private:
	static constexpr State INVALID_STATE = static_cast<State>(-1);

	void init_terminals_();
	Node eval_terminal_(BoolOp op, Node u, Node v) const noexcept;
};

} // namespace mata::bdd_cached

namespace std {
template <>
struct hash<mata::bdd_cached::Node> {
	size_t operator()(mata::bdd_cached::Node n) const noexcept {
		return std::hash<mata::bdd::State>{}(n.id);
	}
};
} // namespace std

#endif // MATA_BDD_CACHED_HH_