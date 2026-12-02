"""Starter code for Assignment 3, Question 2 -- reducing OBDDs.

An OBDD is a pair (nodes, root).  The terminals are the integers 0 and 1.  `nodes` maps every internal
node id (an integer >= 2) to a triple (level, low, high): `level` is the position of the node's variable
in the variable order (0 = first), `low`/`high` are node ids or terminals.  `root` is a node id or a terminal.

parse(), variables(), eval_formula(), size(), evaluate() and ordering_sizes() are given.  Implement robdd() and count_models().

Run your code on an input file:   python bdd.py [file]     (default: sample_input.txt)
Run the public tests:              python test_bdd.py"""
import ast
import itertools


# ----------------------------------------------------------------- formula parsing
def parse(text):
    """Parse a Python-syntax Boolean formula into nested tuples.
    Operators: & (and), | (or), ^ (xor), ~ (not); helper calls imp(a,b), iff(a,b); constants 0/1/True/False.
    Result grammar: ('var',name) ('const',0|1) ('not',f) ('and',f,g) ('or',f,g) ('xor',f,g) ('imp',f,g) ('iff',f,g)"""
    def conv(n):
        if isinstance(n, ast.Name): return ('var', n.id)
        if isinstance(n, ast.Constant): return ('const', int(bool(n.value)))
        if isinstance(n, ast.UnaryOp) and isinstance(n.op, ast.Invert): return ('not', conv(n.operand))
        if isinstance(n, ast.BinOp):
            op = {ast.BitAnd: 'and', ast.BitOr: 'or', ast.BitXor: 'xor'}.get(type(n.op))
            if op is None: raise ValueError('unsupported operator')
            return (op, conv(n.left), conv(n.right))
        if isinstance(n, ast.Call) and isinstance(n.func, ast.Name) and n.func.id in ('imp', 'iff') and len(n.args) == 2:
            return (n.func.id, conv(n.args[0]), conv(n.args[1]))
        raise ValueError('unsupported syntax: ' + ast.dump(n))
    return conv(ast.parse(text, mode='eval').body)


def variables(f, acc=None):
    acc = set() if acc is None else acc
    if f[0] == 'var': acc.add(f[1])
    elif f[0] != 'const':
        for g in f[1:]: variables(g, acc)
    return acc


def eval_formula(f, env):
    t = f[0]
    if t == 'var': return env[f[1]]
    if t == 'const': return f[1]
    if t == 'not': return 1 - eval_formula(f[1], env)
    a, b = eval_formula(f[1], env), eval_formula(f[2], env)
    return {'and': a & b, 'or': a | b, 'xor': a ^ b, 'imp': (1 - a) | b, 'iff': 1 - (a ^ b)}[t]


# ----------------------------------------------------------------- given helpers
def size(nodes, root):
    """Number of internal (non-terminal) nodes reachable from root."""
    seen, todo = set(), [root]
    while todo:
        u = todo.pop()
        if u > 1 and u not in seen:
            seen.add(u); todo += [nodes[u][1], nodes[u][2]]
    return len(seen)


def evaluate(nodes, root, order, env):
    """Value (0/1) of the diagram under env = {variable name: 0/1}; `order` is the variable order."""
    u = root
    while u > 1:
        level, low, high = nodes[u]
        u = high if env[order[level]] else low
    return u


def ordering_sizes(text, names):
    """ROBDD size of the formula under EVERY permutation of `names`: dictionary {size: number of orders}."""
    res = {}
    for p in itertools.permutations(names):
        nodes, root = robdd(text, list(p))
        k = size(nodes, root)
        res[k] = res.get(k, 0) + 1
    return res


# ----------------------------------------------------------------- the ROBDD construction
def robdd(text, order):
    """Input: a formula `text` (string) and a variable order `order` (list of names; it contains every
    variable of the formula and may contain more).
    Output: (nodes, root), the ROBDD of the formula for that order.
    Terminals are 0 and 1, internal node ids are integers >= 2, nodes[u] = (level, low, high).

    Method: the diagram is built bottom-up over the syntax tree of the formula.  A unique table
    (`unique`) maps every triple (level, low, high) to one node id, and mk() never creates a node with
    low == high; together these two rules keep the diagram reduced at all times, so the result is the
    canonical ROBDD.  Binary connectives are combined with the apply procedure (Shannon expansion on
    the topmost variable of the two operands), memoised in `cache`."""
    formula = parse(text.strip())
    level_of = {v: i for i, v in enumerate(order)}
    nodes = {}                 # id -> (level, low, high)
    unique = {}                # (level, low, high) -> id
    cache = {}                 # (op, u, v) -> id

    def mk(level, low, high):
        if low == high:                      # redundant test: skip the node
            return low
        key = (level, low, high)
        if key not in unique:                # isomorphic nodes are shared
            unique[key] = len(nodes) + 2
            nodes[unique[key]] = key
        return unique[key]

    def lvl(u):
        return nodes[u][0] if u > 1 else len(order)   # terminals sit below every variable

    def neg(u):
        if u < 2:
            return 1 - u
        key = ('not', u, 0)
        if key not in cache:
            level, low, high = nodes[u]
            cache[key] = mk(level, neg(low), neg(high))
        return cache[key]

    def apply(op, u, v):
        if u < 2 and v < 2:
            return {'and': u & v, 'or': u | v, 'xor': u ^ v}[op]
        if op in ('and', 'or', 'xor') and u > v:         # all three are commutative
            u, v = v, u
        key = (op, u, v)
        if key in cache:
            return cache[key]
        level = min(lvl(u), lvl(v))
        u0, u1 = (nodes[u][1], nodes[u][2]) if lvl(u) == level else (u, u)
        v0, v1 = (nodes[v][1], nodes[v][2]) if lvl(v) == level else (v, v)
        cache[key] = mk(level, apply(op, u0, v0), apply(op, u1, v1))
        return cache[key]

    def build(f):
        t = f[0]
        if t == 'const':
            return f[1]
        if t == 'var':
            return mk(level_of[f[1]], 0, 1)
        if t == 'not':
            return neg(build(f[1]))
        a, b = build(f[1]), build(f[2])
        if t == 'imp':
            return apply('or', neg(a), b)
        if t == 'iff':
            return neg(apply('xor', a, b))
        return apply(t, a, b)

    root = build(formula)

    # keep only the nodes reachable from the root and number them 2, 3, 4, ... (children before parents)
    new_id, result = {0: 0, 1: 1}, {}
    def copy(u):
        if u not in new_id:
            level, low, high = nodes[u]
            lo, hi = copy(low), copy(high)
            new_id[u] = len(result) + 2
            result[new_id[u]] = (level, lo, hi)
        return new_id[u]
    return result, copy(root)


def count_models(nodes, root, n):
    """Number of satisfying assignments over all n variables of the order, computed from the diagram.
    count(u) = number of assignments of the variables at levels level(u) .. n-1 that satisfy u.
    A child at a deeper level than level(u)+1 means that the variables in between are skipped (do not
    matter), which doubles the count once per skipped variable."""
    memo = {}
    def lvl(u):
        return nodes[u][0] if u > 1 else n
    def count(u):
        if u < 2:
            return u
        if u not in memo:
            level, low, high = nodes[u]
            memo[u] = (count(low) << (lvl(low) - level - 1)) + (count(high) << (lvl(high) - level - 1))
        return memo[u]
    return count(root) << lvl(root)


# ----------------------------------------------------------------- run on an input file
if __name__ == '__main__':
    # python bdd.py [input file]      (default: sample_input.txt)
    # each line:  formula ; variable order [; expected size ; expected models]   ('#' starts a comment)
    import sys
    for line in open(sys.argv[1] if len(sys.argv) > 1 else 'sample_input.txt'):
        line = line.strip()
        if not line or line.startswith('#'):
            continue
        parts = [p.strip() for p in line.split(';')]
        text, order = parts[0], parts[1].split()
        nodes, root = robdd(text, order)
        sz, models = size(nodes, root), count_models(nodes, root, len(order))
        msg = f'{text}  |  {" ".join(order)}  ->  size {sz}, models {models}'
        if len(parts) >= 4:
            msg += '   ok' if (sz, models) == (int(parts[2]), int(parts[3])) else f'   MISMATCH (expected {parts[2]}, {parts[3]})'
        print(msg)
