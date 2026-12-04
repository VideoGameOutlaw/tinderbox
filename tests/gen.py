"""Seeded random snippet generator for the differential runner.

Snippets cover expansion and quoting, IFS field splitting, arithmetic and
control flow. They avoid behaviour POSIX leaves unspecified: no echo with
backslashes, no `local`, no unquoted $@ with an empty IFS, no arithmetic
overflow or division by zero, no ++/-- operators, no comma operator, no
variable assigned twice in one arithmetic expression, and no arithmetic on
a variable that does not hold an integer (see docs/EXCLUSIONS.md).
Each snippet prints with printf '<%s>' so field boundaries are visible.
"""
import random

VALUES = ["", "a", "a b", " lead", "trail ", "x:y", "x::y", ":z:", "*", "a*", "[ab]1",
          "b?", "dir/*", "it's", 'q"q', "1 2 3", "-n", "%s", "  "]
IFS_CHOICES = [None, " ", ":", " :", "x", ": "]
PATTERNS = ["*", "?", "a", "a*", "*:", ":*", "[ab]", "x", "' '*", "\"*\"", "[!a]*", "*[[:space:]]*"]


def q(s):
    return "'" + s.replace("'", "'\\''") + "'"


def word(r, depth=0):
    k = r.randrange(16 if depth < 2 else 11)
    v = r.choice("vwx")
    if k == 0:
        return "$" + v
    if k == 1:
        return '"$' + v + '"'
    if k == 2:
        return "${" + v + ":-" + r.choice(["d", "'d e'", '"$w"', "$w"]) + "}"
    if k == 3:
        return '"${' + v + "-" + r.choice(["d", "d e", "$w"]) + '}"'
    if k == 4:
        return "${" + v + r.choice(["#", "##", "%", "%%"]) + r.choice(PATTERNS) + "}"
    if k == 5:
        return "${#" + v + "}"
    if k == 6:
        return q(r.choice(VALUES))
    if k == 7:
        return r.choice(["lit", "a1", "x=y", "''", '""', "a\\ b", "\\*"])
    if k == 8:
        return '"$@"' if r.random() < 0.5 else '"$*"'
    if k == 9:
        return "${" + v + ":+" + r.choice(["alt", "'a l'", "$v"]) + "}"
    if k == 10:
        return "$((" + arith(r, 2) + "))"
    if k == 11:
        return "$(printf '%s' " + word(r, depth + 1) + ")"
    if k == 12:
        return '"$(printf ' + "'%s'" + ' ' + word(r, depth + 1).replace('"', "'") + ')"'
    if k == 13:
        return word(r, depth + 1) + word(r, depth + 1)
    if k == 14:
        return r.choice(["a*", "b?", "[ab]1", "[!a]*", "*.txt", "dir/*", "[[:digit:]]*", "\\a*", "'a'*"])
    return '"' + word(r, depth + 1).replace('"', "") + '"'


def arith(r, depth, st=None):
    # st["assign"] is cleared once an expression holds an assignment: a
    # second one, or n = ... inside n += ..., modifies n twice without a
    # sequence point, which C (and so XCU 2.6.4) leaves undefined.
    if st is None:
        st = {"assign": True}
    if depth <= 0 or r.random() < 0.3:
        c = r.randrange(4)
        if c == 0:
            return str(r.randrange(0, 50))
        if c == 1:
            return r.choice(["0x1f", "010", "7", "0"])
        if c == 2:
            return r.choice(["n", "m"])
        return "(" + arith(r, depth - 1, st) + ")"
    op = r.choice(["+", "-", "*", "/", "%", "<<", ">>", "<", "<=", ">", ">=", "==", "!=",
                   "&", "|", "^", "&&", "||", "?:", "u-", "u!", "u~", "=", "+="])
    if op in ("=", "+="):
        if st["assign"]:
            st["assign"] = False
        else:
            op = "+"
    a = arith(r, depth - 1, st)
    b = arith(r, depth - 1, st)
    if op in ("/", "%"):
        return "(" + a + ")" + op + str(r.randrange(1, 9))
    if op in ("<<", ">>"):
        return "(" + a + ")" + op + str(r.randrange(0, 6))
    if op == "?:":
        return "(" + a + ")?(" + b + "):(" + arith(r, depth - 1, st) + ")"
    if op[0] == "u":
        return op[1] + "(" + a + ")"
    if op in ("=", "+="):
        return "(n" + op + "(" + a + "))"
    if op == "*":
        return "(" + a + ")*" + str(r.randrange(0, 20))
    return "(" + a + ")" + op + "(" + b + ")"


def prelude(r):
    lines = []
    for v in "vwx":
        if r.random() < 0.85:
            lines.append(f"{v}={q(r.choice(VALUES))}")
    args = " ".join(q(r.choice(VALUES)) for _ in range(r.randrange(0, 4)))
    lines.append("set -- " + args)
    ifs = r.choice(IFS_CHOICES)
    if ifs is not None:
        lines.append("IFS=" + q(ifs))
    lines.append(f"n={r.randrange(0, 20)} m={r.randrange(1, 9)}")
    return lines


def expansion(r):
    lines = prelude(r)
    for _ in range(r.randrange(1, 4)):
        words = " ".join(word(r) for _ in range(r.randrange(1, 4)))
        lines.append("printf '<%s>' " + words + "; printf '\\n'")
    return "\n".join(lines) + "\n"


def arithmetic(r):
    lines = [f"n={r.randrange(0, 30)} m={r.randrange(1, 9)}"]
    for _ in range(r.randrange(1, 5)):
        lines.append("printf '%s\\n' \"$((" + arith(r, 4) + "))\" \"$n\"")
    return "\n".join(lines) + "\n"


def control(r, depth=0):
    # i, j and k only ever hold integers; for loops iterate over w. XCU 2.6.4
    # specifies $((i+1)) only when i holds an integer constant (dash rejects
    # i=a, bash evaluates a as a variable).
    k = r.randrange(7 if depth < 2 else 3)
    v = r.choice("ijk")
    if k == 0:
        return f"printf '%s ' {v}=\"${v}\" s=$?"
    if k == 1:
        return r.choice(["true", "false", "(exit 3)", "test -f a1", "[ -d nope ]"])
    if k == 2:
        return f"{v}=$(({v}+1))"
    if k == 3:
        return (f"if {control(r, depth + 1)}; then {control(r, depth + 1)}; "
                f"else {control(r, depth + 1)}; fi")
    if k == 4:
        items = " ".join(r.choice(["a", "b c", "'d e'", "$v", "*1"]) for _ in range(3))
        return f"for w in {items}; do {control(r, depth + 1)}; " + \
            r.choice(["", "break; ", "continue; ", "[ \"$w\" = a ] && break; "]) + "done"
    if k == 5:
        v = r.choice("ijkw")
        return (f"case \"${v}\" in {r.choice(PATTERNS)}) {control(r, depth + 1)};; "
                f"*) {control(r, depth + 1)};; esac")
    return (f"{v}=0; while [ ${v} -lt {r.randrange(0, 4)} ]; do {control(r, depth + 1)}; "
            f"{v}=$(({v}+1)); done")


def flow(r):
    lines = ["i=0 j=1 k=2 v='a b' w=x"]
    if r.random() < 0.3:
        lines.append("f() { " + control(r, 1) + "; return " + str(r.randrange(0, 4)) + "; }")
        lines.append("f; printf 'f=%s\\n' $?")
    for _ in range(r.randrange(1, 4)):
        c = control(r)
        if r.random() < 0.3:
            c = c + r.choice([" && ", " || "]) + control(r, 2)
        lines.append(c)
    lines.append("printf '\\nend %s %s %s %s %s\\n' \"$i\" \"$j\" \"$k\" \"$w\" $?")
    return "\n".join(lines) + "\n"


def generate(seed, n):
    out = []
    kinds = [("expansion", expansion), ("arith", arithmetic), ("flow", flow)]
    for i in range(n):
        name, fn = kinds[i % len(kinds)]
        r = random.Random(seed * 1000003 + i)
        out.append((name, fn(r)))
    return out
