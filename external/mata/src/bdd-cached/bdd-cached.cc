/** @file
 * @brief Standalone BDD operations built directly on @c mata::bdd algorithms.
 */

#include <cmath>
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "mata/bdd-cached/bdd-cached.hh"

using mata::Symbol;

namespace mata::bdd_cached {

const std::string TYPE_BDD = "BDD";

namespace {

size_t pos_of(const mata::bdd::Bdd& f, const State s) {
	return f.levels[s] == 0 ? f.num_of_levels() : static_cast<size_t>(f.levels[s]);
}

mata::bdd::Bdd embed(const mata::bdd::Bdd& small, const size_t target_levels, const std::vector<Level>& placement) {
	mata::bdd::Bdd out(target_levels);
	const size_t n = small.num_of_states();
	const State old_init = *small.initial.begin();
	std::vector<State> remap(n);
	for (State s = 0; s < n; ++s) {
		const Level l = small.levels[s];
		remap[s] = out.add_state_with_level(l == 0 ? (s == old_init ? placement[0] : Level{0}) : placement[l]);
	}
	for (State s = 0; s < n; ++s) {
		for (const auto& sp : small.delta[s]) {
			for (const State t : sp.targets) {
				out.delta.add(remap[s], sp.symbol, remap[t]);
			}
		}
	}
	for (const State f : small.final) {
		out.final.insert(remap[f]);
	}

	if (placement[0] == 0) {
		out.initial.insert(remap[old_init]);
	} else {
		const State w = out.add_state_with_level(0);
		out.delta.add(w, ZERO, remap[old_init]);
		out.delta.add(w, ONE, remap[old_init]);
		out.initial.insert(w);
	}
	return out;
}

std::pair<State, size_t> root_of(const mata::bdd::Bdd& f) {
	const State init = *f.initial.begin();
	const auto& post = f.delta[init];
	const auto z = post.find(ZERO);
	const auto o = post.find(ONE);
	if (z != post.end() && o != post.end() && z->targets.front() == o->targets.front()) {
		const State t = z->targets.front();
		return {t, pos_of(f, t)};
	}
	return {init, 0};
}

} // namespace

bool Bdd::is_bot() const noexcept {
	return initial.empty() || delta[*initial.begin()].size() == 0;
}

bool Bdd::operator==(const Bdd& other) const {
	return mata::bdd::intersection(*this, mata::bdd::complement(other)).is_lang_empty() &&
	       mata::bdd::intersection(other, mata::bdd::complement(*this)).is_lang_empty();
}

Bdd Bdd::operator~() const {
	return Bdd(mata::bdd::intersection(top(num_of_levels()), mata::bdd::complement(*this)).pack());
}

Bdd Bdd::operator&(const Bdd& other) const {
	return Bdd(mata::bdd::intersection(*this, other).pack());
}

Bdd Bdd::operator|(const Bdd& other) const {
	return Bdd(mata::bdd::union_det(*this, other).pack());
}

Bdd Bdd::operator^(const Bdd& other) const {
	return (*this - other) | (other - *this);
}

Bdd Bdd::operator-(const Bdd& other) const {
	return Bdd(mata::bdd::intersection(*this, mata::bdd::complement(other)).pack());
}

Bdd Bdd::ite(const Bdd& then_branch, const Bdd& else_branch) const {
	return (*this & then_branch) | (else_branch - *this);
}

Bdd Bdd::exists(const std::function<bool(Level)>& pred) const {
	if (is_bot()) {
		return *this;
	}
	const size_t L = num_of_levels();
	mata::utils::OrdVector<Level> dropped;
	std::vector<Level> kept;
	for (Level lvl = 0; lvl < L; ++lvl) {
		if (pred(lvl)) dropped.push_back(lvl);
		else kept.push_back(lvl);
	}
	if (dropped.empty()) return *this;
	if (kept.empty()) return top(L);
	return Bdd(embed(mata::bdd::project_out(*this, dropped), L, kept).pack());
}

long double Bdd::satcount(const size_t total_vars) const {
	if (is_bot()) {
		return 0.0L;
	}
	const size_t L = num_of_levels();
	std::vector<long double> cnt(num_of_states(), 0.0L);
	std::vector<std::vector<State>> by_level(L);
	for (State s = 0; s < num_of_states(); ++s) {
		if (levels[s] != 0) by_level[levels[s]].push_back(s);
	}

	long double total = 0.0L;
	auto push = [&](const State s, const long double c) {
		const size_t ls = levels[s];
		for (const auto& sp : delta[s]) {
			for (const State t : sp.targets) {
				const size_t pt = pos_of(*this, t);
				if (pt == L) {
					if (final.contains(t)) {
						total += std::ldexp(c, static_cast<int>(L - ls - 1));
					}
				} else {
					cnt[t] += std::ldexp(c, static_cast<int>(pt - ls - 1));
				}
			}
		}
	};

	for (const State s : initial) push(s, 1.0L);
	for (size_t l = 1; l < L; ++l) {
		for (const State s : by_level[l]) {
			if (cnt[s] > 0.0L) push(s, cnt[s]);
		}
	}

	const long diff = static_cast<long>(total_vars) - static_cast<long>(L);
	return (diff != 0) ? std::ldexp(total, static_cast<int>(diff)) : total;
}

bool Bdd::pick_bits(std::vector<char>& bits) const {
	const size_t L = num_of_levels();
	bits.assign(L, 0);
	if (is_bot()) return false;
	State s = *initial.begin();
	while (true) {
		const auto& post = delta[s];
		auto it = post.find(ZERO);
		Symbol sym = ZERO;
		if (it == post.end()) {
			it = post.find(ONE);
			sym = ONE;
		}
		if (it == post.end()) return false;
		bits[levels[s]] = (sym == ONE) ? 1 : 0;
		const State t = it->targets.front();
		if (levels[t] == 0) return true;
		s = t;
	}
}

Bdd Bdd::top(const size_t num_levels) {
	return conj(num_levels, [](Level) { return -1; });
}

Bdd Bdd::conj(const size_t num_levels, const std::function<int(Level)>& lit) {
	mata::bdd::Bdd r(num_levels);
	const State fin = r.add_state_with_level(0);
	r.final.insert(fin);
	State next = fin;
	for (int i = static_cast<int>(num_levels) - 1; i >= 0; --i) {
		const int v = lit(static_cast<Level>(i));
		if (v < 0) continue;
		const State s = r.add_state_with_level(static_cast<Level>(i));
		r.delta.add(s, v == 1 ? ONE : ZERO, next);
		next = s;
	}
	State init = next;
	if (next == fin || r.levels[next] != 0) {
		init = r.add_state_with_level(0);
		r.delta.add(init, ZERO, next);
		r.delta.add(init, ONE, next);
	}
	r.initial.insert(init);
	return Bdd(std::move(r));
}

Bdd Bdd::mk(const size_t num_levels, const Level level, const Bdd& low, const Bdd& high) {
	if (&low == &high) return low;
	if (low.is_bot() && high.is_bot()) return Bdd(num_levels);

	const size_t lo_lvl = low.is_bot() ? num_levels : root_of(low).second;
	const size_t hi_lvl = high.is_bot() ? num_levels : root_of(high).second;
	if (lo_lvl <= level || hi_lvl <= level) {
		const Bdd var = conj(num_levels, [level](Level l) { return l == level ? 1 : -1; });
		return var.ite(high, low);
	}

	mata::bdd::Bdd out(num_levels);
	auto copy = [&](const mata::bdd::Bdd& f) -> State {
		const size_t n = f.num_of_states();
		std::vector<State> remap(n);
		for (State s = 0; s < n; ++s) remap[s] = out.add_state_with_level(f.levels[s]);
		for (State s = 0; s < n; ++s) {
			for (const auto& sp : f.delta[s]) {
				for (const State t : sp.targets) out.delta.add(remap[s], sp.symbol, remap[t]);
			}
		}
		for (const State s : f.final) out.final.insert(remap[s]);
		return remap[root_of(f).first];
	};

	const State lo_root = low.is_bot() ? 0 : copy(low);
	const State hi_root = high.is_bot() ? 0 : copy(high);
	const State node = out.add_state_with_level(level);
	if (!low.is_bot()) out.delta.add(node, ZERO, lo_root);
	if (!high.is_bot()) out.delta.add(node, ONE, hi_root);
	State init = node;
	if (level > 0) {
		init = out.add_state_with_level(0);
		out.delta.add(init, ZERO, node);
		out.delta.add(init, ONE, node);
	}
	out.initial.insert(init);
	out.pack();
	return Bdd(out);
}

Bdd Bdd::relprod(const Bdd& states, const Bdd& rel, const bool next) {
	const size_t L = states.num_of_levels();
	if (states.is_bot() || rel.is_bot()) return Bdd(L);

	const size_t m = L / 2;
	mata::utils::OrdVector<Level> evens, odds;
	for (Level i = 0; i < L; ++i) {
		if (i % 2 == 0) evens.push_back(i);
		else odds.push_back(i);
	}
	std::vector<Level> to_even(m), to_odd(m);
	for (size_t j = 0; j < m; ++j) {
		to_even[j] = static_cast<Level>(2 * j);
		to_odd[j]  = static_cast<Level>(2 * j + 1);
	}

	if (next) {
		const Bdd both = states & rel;
		if (both.is_bot()) return both;
		return Bdd(embed(mata::bdd::project_out(both, evens), L, to_even).pack());
	}
	const Bdd shifted(embed(mata::bdd::project_out(states, odds), L, to_odd));
	const Bdd both = shifted & rel;
	if (both.is_bot()) return both;
	return Bdd(embed(mata::bdd::project_out(both, odds), L, to_even).pack());
}

} // namespace mata::bdd_cached