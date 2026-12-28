import itertools


class Violation(Exception):
    pass


def check(cond, msg):
    if not cond:
        raise Violation(msg)


def min_inv(a, i, m):
    return (
        1 <= i <= len(a)
        and all(m <= a[k] for k in range(i))
        and any(a[j] == m for j in range(i))
    )


def min_elem(a):
    check(len(a) > 0, "pre")

    m = a[0]
    i = 1

    check(min_inv(a, i, m), "inv init")

    while i < len(a):
        v0 = len(a) - i
        check(v0 > 0 and 0 <= i < len(a), "variant > 0 / bounds")

        if a[i] < m:
            m = a[i]

        i = i + 1

        check(min_inv(a, i, m),
              f"inv preserved: a={a} i={i} m={m}")

        check(0 <= len(a) - i < v0, "variant decreases")

    check(
        all(m <= a[k] for k in range(len(a)))
        and any(a[j] == m for j in range(len(a))),
        "post"
    )

    return m

def sum_inv(n, i, s):
    return 0 <= i <= n and 2 * s == i * (i + 1)


def sum_to(n):
    check(n >= 0, "pre")

    s, i = 0, 0

    check(sum_inv(n, i, s), "inv init")

    while i < n:
        v0 = n - i
        check(v0 > 0, "variant > 0")

        i = i + 1
        s = s + i

        check(sum_inv(n, i, s),
              f"inv preserved: n={n} i={i} s={s}")

        check(0 <= n - i < v0, "variant decreases")

    check(2 * s == n * (n + 1), "post")

    return s

def count_inv(n, a, i, c):
    return (
        0 <= i <= n <= len(a)
        and c == sum(1 for k in range(i) if a[k] > 0)
    )


def count_positive(n, a):
    check(0 <= n <= len(a), "pre")

    i, c = 0, 0

    check(count_inv(n, a, i, c), "inv init")

    while i < n:
        v0 = n - i
        check(v0 > 0 and 0 <= i < n, "variant > 0 / bounds")

        if a[i] > 0:
            c = c + 1

        i = i + 1

        check(count_inv(n, a, i, c),
              f"inv preserved: n={n} a={a} i={i} c={c}")

        check(0 <= n - i < v0, "variant decreases")

    check(
        c == sum(1 for k in range(n) if a[k] > 0),
        "post"
    )

    return c

def div_inv(a, b, q, r):
    return a == q * b + r and r >= 0 and b > 0


def divide(a, b):
    check(a >= 0 and b > 0, "pre")

    q, r = 0, a

    check(div_inv(a, b, q, r), "inv init")

    while r >= b:
        v0 = r
        check(v0 > 0, "variant > 0")

        r = r - b
        q = q + 1

        check(div_inv(a, b, q, r),
              f"inv preserved: a={a} b={b} q={q} r={r}")

        check(0 <= r < v0, "variant decreases")

    check(a == q * b + r and 0 <= r < b, "post")

    return q, r

def vc_sum(R=12):
    bad = []

    for n, i, s in itertools.product(range(-R, R), repeat=3):
        if sum_inv(n, i, s) and i < n:
            i2 = i + 1
            s2 = s + i + 1

            if not sum_inv(n, i2, s2):
                bad.append((n, i, s))

    return bad


def vc_div(R=10):
    bad = []

    for a, b, q, r in itertools.product(range(-R, R), repeat=4):
        if div_inv(a, b, q, r) and r >= b:
            if not div_inv(a, b, q + 1, r - b):
                bad.append((a, b, q, r))

    return bad


def vc_count(R=8):
    bad = []

    for n in range(R):
        for a in itertools.product(range(-2, 3), repeat=n):
            for i in range(n):
                c = sum(1 for k in range(i) if a[k] > 0)

                if count_inv(n, a, i, c) and i < n:
                    c2 = c + (1 if a[i] > 0 else 0)

                    if not count_inv(n, a, i + 1, c2):
                        bad.append((n, a, i, c))

    return bad


def vc_min():
    bad = []

    arrays = [
        list(t)
        for L in range(1, 5)
        for t in itertools.product(range(-2, 3), repeat=L)
    ]

    for a in arrays:
        for i in range(1, len(a)):
            m = min(a[:i])

            if min_inv(a, i, m) and i < len(a):
                m2 = min(m, a[i])

                if not min_inv(a, i + 1, m2):
                    bad.append((a, i, m))

    return bad

def main():

    # Test minElem
    arrays = [
        list(t)
        for L in range(1, 6)
        for t in itertools.product(range(-2, 3), repeat=L)
    ]

    for a in arrays:
        min_elem(a)

    print(f"minElem:       OK on {len(arrays)} arrays")

    # Test sumTo
    for n in range(60):
        sum_to(n)

    print("sumTo:         OK for n = 0..59")

    # Test countPositive
    cnt = 0

    for a in arrays:
        count_positive(len(a), a)
        cnt += 1

    print(f"countPositive: OK on {cnt} arrays")

    # Test divide
    cnt = 0

    for a in range(40):
        for b in range(1, 20):
            divide(a, b)
            cnt += 1

    print(f"divide:        OK on {cnt} (a, b) pairs")

    # Verification conditions
    print(
        "VC minElem:       counterexamples:",
        len(vc_min())
    )

    print(
        "VC sumTo:         counterexamples:",
        len(vc_sum())
    )

    print(
        "VC countPositive: counterexamples:",
        len(vc_count())
    )

    print(
        "VC divide:        counterexamples:",
        len(vc_div())
    )


if __name__ == "__main__":
    main()