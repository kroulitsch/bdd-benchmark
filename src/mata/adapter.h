#ifndef MATA_ADAPTER_H
#define MATA_ADAPTER_H

#include <mata/bdd-cached/bdd-cached.hh>
#include <algorithm>
#include <cstdint>
#include <fstream>
#include <functional>
#include <iostream>
#include <string>
#include <string_view>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>

#include "../common/adapter.h"

class mata_adapter {
public:
    static constexpr std::string_view name = "Mata";
    static constexpr std::string_view dd   = "BDD";

    static constexpr bool needs_extend     = false;
    static constexpr bool needs_frame_rule = false;
    static constexpr bool complement_edges = false;

    using Node         = mata::bdd_cached::Node;
    using dd_t         = mata::bdd_cached::Bdd;
    using build_node_t = mata::bdd_cached::Bdd;

private:
    using u128 = unsigned __int128;

    const int _varcount;
    mutable mata::bdd_cached::BddForest _forest;
    dd_t _latest_build;

    std::vector<int> _permute_relnext;
    std::vector<int> _permute_relprev;

    static u128 _sat_shl(u128 v, long k) {
        if (v == 0 || k <= 0) return v;
        if (k >= 128 || v > (~u128(0) >> k)) return ~u128(0);
        return v << k;
    }

    static u128 _sat_add(u128 a, u128 b) {
        const u128 s = a + b;
        return s < a ? ~u128(0) : s;
    }

    Node _permute_rec(Node u, const std::vector<int>& map_var, std::unordered_map<Node, Node>& memo) {
        if (_forest.is_terminal(u)) {
            return u;
        }
        auto it = memo.find(u);
        if (it != memo.end()) {
            return it->second;
        }

        const size_t old_var = _forest.var_of(u);
        size_t new_var = old_var;
        if (old_var < map_var.size() && map_var[old_var] >= 0) {
            new_var = std::min<size_t>(static_cast<size_t>(map_var[old_var]), _forest.num_of_vars() - 1);
        }

        const Node low_child  = _permute_rec(_forest.low(u), map_var, memo);
        const Node high_child = _permute_rec(_forest.high(u), map_var, memo);

        const bool low_ok  = _forest.is_terminal(low_child)  || _forest.var_of(low_child) > new_var;
        const bool high_ok = _forest.is_terminal(high_child) || _forest.var_of(high_child) > new_var;

        Node result;
        if (low_ok && high_ok) {
            result = _forest.mk(new_var, low_child, high_child);
        } else {
            result = _forest.ite(_forest.ithvar(new_var, true), high_child, low_child);
        }

        memo[u] = result;
        return result;
    }

    u128 _satcount_rec(Node u, size_t total_vars, std::unordered_map<Node, u128>& memo) const {
        if (u == _forest.false_node()) {
            return 0;
        }
        if (u == _forest.true_node()) {
            return 1;
        }
        auto it = memo.find(u);
        if (it != memo.end()) {
            return it->second;
        }

        const size_t u_var = _forest.var_of(u);
        const Node low_child  = _forest.low(u);
        const Node high_child = _forest.high(u);

        const size_t low_var  = _forest.is_terminal(low_child)  ? total_vars : _forest.var_of(low_child);
        const size_t high_var = _forest.is_terminal(high_child) ? total_vars : _forest.var_of(high_child);

        const long skipped_low  = static_cast<long>(low_var)  - static_cast<long>(u_var) - 1;
        const long skipped_high = static_cast<long>(high_var) - static_cast<long>(u_var) - 1;

        const u128 total = _sat_add(
            _sat_shl(_satcount_rec(low_child, total_vars, memo), skipped_low),
            _sat_shl(_satcount_rec(high_child, total_vars, memo), skipped_high)
        );
        memo[u] = total;
        return total;
    }

public:
    explicit mata_adapter(int varcount)
        : _varcount(varcount),
          _forest(varcount > 0 ? static_cast<size_t>(varcount) : 1),
          _latest_build(_forest.constant_false()) {}

    ~mata_adapter() = default;

    template <typename F>
    int run(const F& f) {
        return f();
    }

    size_t allocated_nodes() const {
        return _forest.num_of_nodes();
    }

    void print_stats() const {
        std::cout << "Mata forest nodes: " << _forest.num_of_nodes() << std::endl;
    }

    dd_t top() const {
        return _forest.constant_true();
    }

    dd_t bot() const {
        return _forest.constant_false();
    }

    dd_t ithvar(int i) {
        if (_varcount <= 0) {
            return bot();
        }
        const size_t idx = std::clamp(i, 0, _varcount - 1);
        return _forest.var(idx, true);
    }

    dd_t nithvar(int i) {
        if (_varcount <= 0) {
            return bot();
        }
        const size_t idx = std::clamp(i, 0, _varcount - 1);
        return _forest.var(idx, false);
    }

    template <typename IT>
    dd_t cube(IT rbegin, IT rend) {
        dd_t res = top();
        while (rbegin != rend) {
            const auto lit = *(rbegin++);
            if constexpr (std::is_integral_v<std::decay_t<decltype(lit)>>) {
                const int v = static_cast<int>(lit);
                res = apply_and(res, v < 0 ? nithvar(-v) : ithvar(v));
            } else {
                res = apply_and(res, lit.second ? ithvar(lit.first) : nithvar(lit.first));
            }
        }
        return res;
    }

    dd_t cube(const std::function<bool(int)>& pred) {
        dd_t res = top();
        for (int i = _varcount - 1; i >= 0; --i) {
            if (pred(i)) {
                res = ite(ithvar(i), res, bot());
            }
        }
        return res;
    }

    dd_t apply_not(const dd_t& f) {
        return ~f;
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

    dd_t apply_imp(const dd_t& f, const dd_t& g) {
        return _forest.make_bdd(_forest.apply(mata::bdd_cached::BoolOp::Imp, f.root(), g.root()));
    }

    dd_t apply_xor(const dd_t& f, const dd_t& g) {
        return f ^ g;
    }

    dd_t apply_xnor(const dd_t& f, const dd_t& g) {
        return _forest.make_bdd(_forest.apply(mata::bdd_cached::BoolOp::Xnor, f.root(), g.root()));
    }

    dd_t ite(const dd_t& f, const dd_t& g, const dd_t& h) {
        return f.ite(g, h);
    }

    template <typename IT>
    dd_t extend(const dd_t& f, IT /*begin*/, IT /*end*/) {
        return f;
    }

    dd_t exists(const dd_t& f, int i) {
        if (i < 0 || i >= _varcount) {
            return f;
        }
        return f.exists(static_cast<size_t>(i));
    }

    dd_t exists(const dd_t& f, const std::function<bool(int)>& pred) {
        return f.exists([&pred](size_t idx) {
            return pred(static_cast<int>(idx));
        });
    }

    template <typename IT>
    dd_t exists(const dd_t& f, IT rbegin, IT rend) {
        std::vector<bool> to_remove(_varcount > 0 ? static_cast<size_t>(_varcount) : 0, false);
        while (rbegin != rend) {
            const int idx = static_cast<int>(*(rbegin++));
            if (idx >= 0 && idx < static_cast<int>(to_remove.size())) {
                to_remove[static_cast<size_t>(idx)] = true;
            }
        }
        return f.exists([&to_remove](size_t idx) {
            return idx < to_remove.size() && to_remove[idx];
        });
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
        if (_permute_relnext.empty() && _varcount > 0) {
            _permute_relnext.resize(_varcount);
            for (int x = 0; x < _varcount; ++x) {
                _permute_relnext[x] = (x % 2 == 1) ? (x - 1) : x;
            }
        }
        const dd_t projected = exists(apply_and(states, rel), [](int x) { return x % 2 == 0; });
        std::unordered_map<Node, Node> memo;
        return _forest.make_bdd(_permute_rec(projected.root(), _permute_relnext, memo));
    }

    dd_t relprev(const dd_t& states, const dd_t& rel, const dd_t& /*rel_support*/) {
        if (_permute_relprev.empty() && _varcount > 0) {
            _permute_relprev.resize(_varcount);
            for (int x = 0; x < _varcount; ++x) {
                _permute_relprev[x] = (x % 2 == 0) ? (x + 1) : x;
            }
        }
        std::unordered_map<Node, Node> memo;
        const Node shifted = _permute_rec(states.root(), _permute_relprev, memo);
        return exists(apply_and(_forest.make_bdd(shifted), rel), [](int x) { return x % 2 == 1; });
    }

    uint64_t nodecount(const dd_t& f) const {
        return f.nodecount();
    }

    uint64_t satcount(const dd_t& f) const {
        return satcount(f, _varcount);
    }

    uint64_t satcount(const dd_t& f, const size_t vc) const {
        const Node root = f.root();
        if (root == _forest.false_node()) {
            return 0;
        }
        if (root == _forest.true_node()) {
            const u128 res = _sat_shl(1, static_cast<long>(vc));
            return res > UINT64_MAX ? UINT64_MAX : static_cast<uint64_t>(res);
        }

        const size_t base_vars = _forest.num_of_vars();
        std::unordered_map<Node, u128> memo;

        const size_t root_var = _forest.var_of(root);
        u128 models = _sat_shl(_satcount_rec(root, base_vars, memo), static_cast<long>(root_var));

        const long diff = static_cast<long>(vc) - static_cast<long>(base_vars);
        if (diff > 0) {
            models = _sat_shl(models, diff);
        } else if (diff < 0) {
            models = (-diff >= 127) ? 0 : (models >> (-diff));
        }

        return models > UINT64_MAX ? UINT64_MAX : static_cast<uint64_t>(models);
    }

    dd_t satone(const dd_t& f) {
        const Node root = f.root();
        if (root == _forest.false_node()) {
            return bot();
        }
        if (root == _forest.true_node() || _varcount <= 0) {
            return top();
        }

        std::vector<int> assignment(_varcount, 0);
        Node cur = root;
        while (!_forest.is_terminal(cur)) {
            const size_t v = _forest.var_of(cur);
            const Node low_child = _forest.low(cur);
            if (low_child != _forest.false_node()) {
                assignment[v] = 0;
                cur = low_child;
            } else {
                assignment[v] = 1;
                cur = _forest.high(cur);
            }
        }

        Node result = _forest.true_node();
        for (int i = _varcount - 1; i >= 0; --i) {
            if (assignment[i] == 0) {
                result = _forest.mk(static_cast<size_t>(i), result, _forest.false_node());
            } else {
                result = _forest.mk(static_cast<size_t>(i), _forest.false_node(), result);
            }
        }
        return _forest.make_bdd(result);
    }

    dd_t satone(const dd_t& f, const dd_t& /*c*/) {
        return satone(f);
    }

    std::vector<std::pair<int, char>> pickcube(const dd_t& f) const {
        std::vector<std::pair<int, char>> cube_pairs;
        const Node root = f.root();
        if (root == _forest.false_node() || root == _forest.true_node()) {
            return cube_pairs;
        }

        Node cur = root;
        while (!_forest.is_terminal(cur)) {
            const int v = static_cast<int>(_forest.var_of(cur));
            const Node low_child = _forest.low(cur);
            if (low_child != _forest.false_node()) {
                cube_pairs.emplace_back(v, '0');
                cur = low_child;
            } else {
                cube_pairs.emplace_back(v, '1');
                cur = _forest.high(cur);
            }
        }
        return cube_pairs;
    }

    void print_dot(const dd_t& f, const std::string& filename) const {
        std::ofstream os(filename);
        if (os.is_open()) {
            f.print_to_dot(os);
        }
    }

    void save(const dd_t&, const std::string&) const {
        std::cerr << "No support for storing BDDs (?)" << std::endl;
    }

    dd_t build_node(const bool value) {
        _latest_build = value ? top() : bot();
        return _latest_build;
    }

    dd_t build_node(const int label, const dd_t& low, const dd_t& high) {
        if (label < 0 || label >= _varcount) {
            _latest_build = ite(ithvar(label), high, low);
        } else {
            _latest_build = _forest.make_bdd(_forest.mk(static_cast<size_t>(label), low.root(), high.root()));
        }
        return _latest_build;
    }

    dd_t build() {
        const dd_t res = _latest_build;
        _latest_build = bot();
        return res;
    }
};

#endif