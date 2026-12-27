#ifndef MATA_ADAPTER_H
#define MATA_ADAPTER_H

#include <mata/bdd/bdd.hh>
#include <cmath>
#include <vector>
#include <fstream>
#include <iostream>
#include <sys/resource.h>
#include <functional>
#include <string_view>
#include <string>
#include <utility>
#include <cstdint>

#include "../common/adapter.h"

namespace mata::bdd {
    inline Bdd reduce(Bdd f) {
        f.pack(); return f;
    }

    inline Bdd make_top(size_t levels) {
        Bdd f{levels};
        const State init = f.add_state();
        const State fin = f.add_state();
        f.initial.insert(init);
        f.final.insert(fin);
        f.delta.add(init, ZERO, fin);
        f.delta.add(init, ONE, fin);
        return f;
    }

    inline Bdd make_bot(size_t levels) {
        Bdd f{levels};
        const State s = f.add_state();
        f.initial.insert(s);
        return f;
    }

    inline Bdd operator~(const Bdd& aut) {
        return reduce(intersection(make_top(aut.num_of_levels()), complement(aut)));
    }

    inline Bdd operator&(const Bdd& lhs, const Bdd& rhs) {
        return reduce(intersection(lhs, rhs));
    }

    inline Bdd operator|(const Bdd& lhs, const Bdd& rhs) {
        return reduce(union_det(lhs, rhs));
    }

    inline Bdd operator^(const Bdd& lhs, const Bdd& rhs) {
        return reduce(union_det(intersection(lhs, complement(rhs)), intersection(complement(lhs), rhs)));
    }

    inline Bdd operator-(const Bdd& lhs, const Bdd& rhs) {
        return reduce(intersection(lhs, complement(rhs)));
    }

    inline Bdd& operator&=(Bdd& lhs, const Bdd& rhs) {
        return lhs = reduce(intersection(lhs, rhs));
    }

    inline Bdd& operator|=(Bdd& lhs, const Bdd& rhs) {
        return lhs = reduce(union_det(lhs, rhs));
    }

    inline Bdd& operator^=(Bdd& lhs, const Bdd& rhs) {
        return lhs = reduce(union_det(intersection(lhs, complement(rhs)), intersection(complement(lhs), rhs)));
    }

    inline Bdd& operator-=(Bdd& lhs, const Bdd& rhs) {
        return lhs = reduce(intersection(lhs, complement(rhs)));
    }

    inline bool operator==(const Bdd& lhs, const Bdd& rhs) {
        if (&lhs == &rhs) {
            return true;
        }

        return intersection(lhs, complement(rhs)).is_lang_empty() &&
            intersection(rhs, complement(lhs)).is_lang_empty();
    }

    inline bool operator!=(const Bdd& lhs, const Bdd& rhs) {
        return !(lhs == rhs);
    }
}

class mata_adapter {
public:
    static constexpr std::string_view name = "Mata";
    static constexpr std::string_view dd   = "BDD";

    static constexpr bool needs_extend     = false;
    static constexpr bool needs_frame_rule = false;
    static constexpr bool complement_edges = false;

    using dd_t = mata::bdd::Bdd;
    using build_node_t = mata::bdd::Bdd;
    using State = mata::bdd::State;
    using Level = mata::bdd::Level;

private:
    const int _varcount;
    const dd_t const_top;
    const dd_t const_bot;
    dd_t _latest_build;

    template <typename Pred>
    dd_t conj(Pred&& pred, mata::Symbol sym) const {
        const size_t n = static_cast<size_t>(_varcount);
        dd_t f{n};
        const State init = f.add_state();
        const State acc  = f.add_state();
        f.initial.insert(init);
        f.final.insert(acc);

        State prev = init;
        bool has_lvl0 = pred(0);
        bool has_any = has_lvl0;

        for (size_t i = 1; i < n; ++i) {
            if (!pred(static_cast<int>(i))) continue;
            has_any = true;
            const State node = f.add_state_with_level(static_cast<Level>(i));
            if (prev == init && !has_lvl0) {
                f.delta.add(init, mata::bdd::ZERO, node);
                f.delta.add(init, mata::bdd::ONE, node);
            } else {
                f.delta.add(prev, sym, node);
            }
            prev = node;
        }

        if (!has_any) {
            f.delta.add(init, mata::bdd::ZERO, acc);
            f.delta.add(init, mata::bdd::ONE, acc);
        } else {
            f.delta.add(prev, sym, acc);
        }

        return f;
    }

public:
    explicit mata_adapter(int varcount)
        : _varcount(varcount > 0 ? varcount : 1),
          const_top(mata::bdd::make_top(static_cast<size_t>(_varcount))),
          const_bot(mata::bdd::make_bot(static_cast<size_t>(_varcount))),
          _latest_build(const_bot) {
        if (M > 0) {
            struct rlimit rl;
            const rlim_t bytes = static_cast<rlim_t>(M) * 1024ULL * 1024ULL;
            rl.rlim_cur = bytes;
            rl.rlim_max = bytes;
            setrlimit(RLIMIT_AS, &rl);
        }
    }

    template <typename F> int run(const F& f) { return f(); }
    size_t allocated_nodes() const { return 0; }
    void print_stats() const {}

    dd_t bot() const {
        return const_bot;
    };

     dd_t top() const {
        return const_top;
     }

    dd_t ithvar(int i) const {
        return conj([i](int v) { return v == i; }, mata::bdd::ONE);
    }

    dd_t nithvar(int i) const {
        return conj([i](int v) { return v == i; }, mata::bdd::ZERO);
    }

    dd_t apply_not(const dd_t& f) {
        return reduce(mata::bdd::intersection(const_top, mata::bdd::complement(f)));
    }

    dd_t apply_and(const dd_t& f, const dd_t& g) {
        return f & g;
    }

    dd_t apply_or(const dd_t& f, const dd_t& g) {
        return f | g;
    }

    dd_t apply_diff(const dd_t& f, const dd_t& g) {
        return f - g;
    }

    dd_t apply_xor(const dd_t& f, const dd_t& g) {
        return f ^ g;
    }

    dd_t apply_imp(const dd_t& f, const dd_t& g) {
        return mata::bdd::reduce(mata::bdd::union_det(apply_not(f), g));
    }

    dd_t apply_xnor(const dd_t& f, const dd_t& g) {
        return mata::bdd::reduce(apply_not(apply_xor(f, g)));
    }

    dd_t ite(const dd_t& f, const dd_t& g, const dd_t& h) {
        return mata::bdd::reduce(mata::bdd::union_det(
            mata::bdd::intersection(f, g),
            mata::bdd::intersection(mata::bdd::complement(f), h)
        ));
    }

    dd_t restore_levels(const dd_t& projected, const std::vector<Level>& kept, size_t n) const {
        if (projected.is_lang_empty()) {
            return const_bot;
        }

        if (kept.empty()) {
            return const_top;
        }

        dd_t res{n};
        const State old_init = *projected.initial.begin();
        std::vector<State> map(projected.num_of_states());
        for (State s = 0; s < map.size(); ++s) {
            const Level l = projected.levels[s];
            map[s] = res.add_state_with_level(l == 0 ? (s == old_init ? kept[0] : Level{0}) : kept[l]);
        }

        for (State s = 0; s < map.size(); ++s) {
            for (const auto& sp : projected.delta[s]) {
                for (State t : sp.targets) {
                    res.delta.add(map[s], sp.symbol, map[t]);
                }
            }
        }

        for (State f : projected.final) {
            res.final.insert(map[f]);
        }
        if (kept[0] == 0) {
            res.initial.insert(map[old_init]);
        } else {
            const State w = res.add_state();
            res.delta.add(w, mata::bdd::ZERO, map[old_init]);
            res.delta.add(w, mata::bdd::ONE, map[old_init]);
            res.initial.insert(w);
        }

        res.pack();
        return res;
    }

    dd_t exists(const dd_t& f, const std::function<bool(int)>& pred) {
        mata::utils::OrdVector<Level> to_project;
        std::vector<Level> kept_levels;
        for (int i = 0; i < _varcount; ++i) {
            if (pred(i)) {
                to_project.push_back(static_cast<Level>(i));
            } else {
                kept_levels.push_back(static_cast<Level>(i));
            }
        }

        if (to_project.empty()) {
            return f;
        }

        if (kept_levels.empty()) {
            return f.is_lang_empty() ? const_bot : const_top;
        }

        dd_t projected = mata::bdd::project_out(f, to_project);
        return restore_levels(projected, kept_levels, static_cast<size_t>(_varcount));
    }

    dd_t exists(const dd_t& f, int i) {
        return exists(f, [i](int n) { return n == i; });
    }

    template <typename IT>
    dd_t exists(const dd_t& f, IT rbegin, IT rend) {
        std::vector<bool> mask(static_cast<size_t>(_varcount), false);
        for (auto it = rbegin; it != rend; ++it) {
            const int v = static_cast<int>(*it);
            if (v >= 0 && v < _varcount) {
                mask[static_cast<size_t>(v)] = true;
            }
        }
        return exists(f, [&mask](int v) { return mask[static_cast<size_t>(v)]; });
    }

    dd_t forall(const dd_t& f, int i) {
        return apply_not(exists(apply_not(f), i));
    }

    dd_t forall(const dd_t& f, const std::function<bool(int)>& pred) {
        return apply_not(exists(apply_not(f), pred));
    }

    template <typename IT>
    dd_t forall(const dd_t& f, IT rbegin, IT rend) {
        return apply_not(exists(apply_not(f), rbegin, rend));
    }

    dd_t relnext(const dd_t& states, const dd_t& rel, const dd_t& /*rel_support*/) {
        if(states.is_lang_empty() || rel.is_lang_empty()) {
            return const_bot;
        }

        const dd_t prod = states & rel;
        if(prod.is_lang_empty()) {
            return const_bot;
        }

        mata::utils::OrdVector<Level> even_levels;
        std::vector<Level> target_levels;
        for(int i = 0; i < _varcount; i++) {
            if(i % 2 == 0) {
                even_levels.push_back(static_cast<Level>(i));
                target_levels.push_back(static_cast<Level>(i));
            }
        }

        if (target_levels.empty()) {
            return const_top;
        }

        const dd_t projected = mata::bdd::project_out(prod, even_levels);
        if (projected.is_lang_empty()) {
            return const_bot;
        }

        return restore_levels(projected, target_levels, static_cast<size_t>(_varcount));
    }

    dd_t relprev(const dd_t& states, const dd_t& rel, const dd_t& /*rel_support*/) {
        if(states.is_lang_empty() || rel.is_lang_empty()) {
            return const_bot;
        }

        mata::utils::OrdVector<Level> odd_levels;
        std::vector<Level> target_levels;
        for(int i = 0; i < _varcount; i++) {
            if(i % 2 == 1) {
                odd_levels.push_back(static_cast<Level>(i));
                target_levels.push_back(static_cast<Level>(i));
            }
        }

        if (odd_levels.empty()) {
            return const_bot;
        }

        const dd_t states_no_odd = mata::bdd::project_out(states, odd_levels);
        if (states_no_odd.is_lang_empty()) {
            return const_bot;
        }
        const dd_t states_primed = restore_levels(states_no_odd, target_levels, static_cast<size_t>(_varcount));

        const dd_t prod = states_primed & rel;
        return exists(prod, [](int i) { return i % 2 == 1; });
    }

    uint64_t nodecount(const dd_t& f) const {
        return f.num_of_states();
    }

    uint64_t satcount(const dd_t& f) const {
        return satcount(f, static_cast<size_t>(_varcount));
    }

    uint64_t satcount(const dd_t& f, const size_t vc) const {
        if (f.initial.empty() || f.final.empty()) {
            return 0;
        }

        const size_t L = f.num_of_levels();
        std::vector<long double> cnt(f.num_of_states(), 0.0L);
        std::vector<std::vector<State>> by_level(L);
        for (State s = 0; s < f.num_of_states(); ++s) {
            if (f.levels[s] != 0) by_level[f.levels[s]].push_back(s);
        }

        long double total = 0.0L;
            auto push = [&](const State s, const long double c) {
            const size_t ls = f.levels[s];
            for (const auto& sp : f.delta[s]) {
                for (const State t : sp.targets) {
                    const size_t pt = (f.levels[t] == 0) ? L : static_cast<size_t>(f.levels[t]);
                    if (pt == L) {
                        if (f.final.contains(t)) {
                            total += std::ldexp(c, static_cast<int>(L - ls - 1));
                        }
                    } else {
                        cnt[t] += std::ldexp(c, static_cast<int>(pt - ls - 1));
                    }
                }
            }
        };

        for (const State s : f.initial) {
            push(s, 1.0L);
        }

        for (size_t l = 1; l < L; ++l) {
            for (const State s : by_level[l]) {
                if (cnt[s] > 0.0L) push(s, cnt[s]);
            }
        }

        const long diff = static_cast<long>(vc) - static_cast<long>(L);
        const long double models = (diff != 0) ? std::ldexp(total, static_cast<int>(diff)) : total;
        if (models >= static_cast<long double>(UINT64_MAX)){
            return UINT64_MAX;
        }

        return static_cast<uint64_t>(models + 0.5L);
    }

    dd_t cube(const std::function<bool(int)>& pred) {
        return conj(pred, mata::bdd::ONE);
    }

    template <typename IT>
    dd_t cube(IT rbegin, IT rend) {
        std::vector<bool> mask(static_cast<size_t>(_varcount), false);
        for (auto it = rbegin; it != rend; ++it) {
            const int v = static_cast<int>(*it);
            if (v >= 0 && v < _varcount) {
                mask[static_cast<size_t>(v)] = true;
            }
        }
        return cube([&mask](int v) { return mask[static_cast<size_t>(v)]; });
    }

    dd_t satone(const dd_t& f) {
        if (f.is_lang_empty()) {
            return const_bot;
        }

        if(_varcount <= 0) {
            return const_top;
        }

        dd_t curr = f;
        for(int i = 0; i < _varcount; i++) {
            dd_t test0 = curr & nithvar(i);
            if (!test0.is_lang_empty()) {
                curr = std::move(test0);
            } else {
                curr &= ithvar(i);
            }
        }

        return curr;
    }

    dd_t satone(const dd_t& f, const dd_t& /*c*/) {
        return satone(f);
    }

    std::vector<std::pair<int, char>> pickcube(const dd_t& f) const {
        if (f.is_lang_empty() || _varcount <= 0) {
            return {};
        }

        dd_t curr = f;
        std::vector<std::pair<int, char>> res;
        res.reserve(static_cast<size_t>(_varcount));

        for(int i = 0; i < _varcount; i++) {
            dd_t test0 = curr & nithvar(i);
            if (!test0.is_lang_empty()) {
                curr = std::move(test0);
                res.emplace_back(i, '0');
            } else {
                curr &= ithvar(i);
                res.emplace_back(i, '1');
            }
        }

        return res;
    }

    dd_t build_node(const bool value) {
        _latest_build = value ? const_top : const_bot;
        return _latest_build;
    }

    dd_t build_node(const int label, const dd_t& low, const dd_t& high) {
        _latest_build = ite(ithvar(label), high, low);
        return _latest_build;
    }

    dd_t build() {
        const dd_t res = _latest_build;
        _latest_build = const_bot;
        return res;
    }

    void print_dot(const dd_t& f, const std::string& filename) const {
        std::ofstream os(filename);
        if (os.is_open()) f.print_to_dot(os);
    }
    void save(const dd_t&, const std::string&) const {
        std::cerr << "No support for storing BDDs" << std::endl;
    }
};

#endif