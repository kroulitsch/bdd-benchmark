/** @file
 * @brief Standalone BDD operations built directly on @c mata::bdd algorithms.
 */

#ifndef MATA_BDD_CACHED_HH_
#define MATA_BDD_CACHED_HH_

#include <cstdint>
#include <functional>
#include <string>
#include <utility>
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
using Limits = mata::bdd::Limits;

constexpr Symbol ZERO = mata::bdd::ZERO;
constexpr Symbol ONE  = mata::bdd::ONE;

extern const std::string TYPE_BDD;

/**
 * @brief @c mata::bdd::Bdd extended with boolean operators and BDD utilities.
 *
 * All logical operations delegate directly to native @c mata::bdd algorithms
 * (@c intersection, @c union_det, @c complement, @c project_out, @c pack).
 */
class Bdd : public mata::bdd::Bdd {
  private:
	using super = mata::bdd::Bdd;

  public:
	using super::Bdd;
	explicit Bdd(const super& other) : super(other) {}
	explicit Bdd(super&& other) noexcept : super(std::move(other)) {}

	Bdd() = default;
	Bdd(const Bdd&) = default;
	Bdd(Bdd&&) noexcept = default;
	Bdd& operator=(const Bdd&) = default;
	Bdd& operator=(Bdd&&) noexcept = default;

	bool is_bot() const noexcept;

	bool operator==(const Bdd& other) const;
	bool operator!=(const Bdd& other) const { return !(*this == other); }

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
	Bdd exists(const std::function<bool(Level)>& pred) const;
	Bdd forall(const std::function<bool(Level)>& pred) const { return ~((~*this).exists(pred)); }

	size_t nodecount() const { return num_of_states(); }
	long double satcount(size_t total_vars) const;
	bool pick_bits(std::vector<char>& bits) const;

	static Bdd top(size_t num_levels);
	static Bdd conj(size_t num_levels, const std::function<int(Level)>& lit);
	static Bdd mk(size_t num_levels, Level level, const Bdd& low, const Bdd& high);
	static Bdd relprod(const Bdd& states, const Bdd& rel, bool next);
};

} // namespace mata::bdd_cached

#endif // MATA_BDD_CACHED_HH_