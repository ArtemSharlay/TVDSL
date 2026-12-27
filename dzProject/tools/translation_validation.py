#!/usr/bin/env python3
"""Small SMT-based validator for the compiler's two algebraic peephole rules.

Examples:
  python tools/translation_validation.py --rule add-zero
  python tools/translation_validation.py --rule mul-one
  python tools/translation_validation.py --rule add-zero --mutant
  python tools/translation_validation.py --rule mul-one --mutant

Requires the Z3 command-line executable on PATH.
"""
import argparse
import shutil
import subprocess
import sys


def make_smt(rule: str, mutant: bool) -> str:
    if rule == "add-zero":
        before = "(+ x 0)"
        after = "(+ x 1)" if mutant else "x"
    else:
        before = "(* x 1)"
        after = "(* x 2)" if mutant else "x"

    return f"""; Translation validation for peephole rule: {rule}
(set-logic QF_LIA)
(declare-const x Int)
; Find a value for which before and after differ.
(assert (not (= {before} {after})))
(check-sat)
(get-model)
"""


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--rule", choices=("add-zero", "mul-one"), required=True)
    parser.add_argument("--mutant", action="store_true",
                        help="intentionally use an incorrect replacement (expected sat)")
    parser.add_argument("--z3", default="z3", help="path to Z3 executable")
    args = parser.parse_args()

    z3 = shutil.which(args.z3)
    if not z3:
        print("error: Z3 executable not found; install Z3 or pass --z3 PATH", file=sys.stderr)
        return 2

    smt = make_smt(args.rule, args.mutant)
    print("--- SMT-LIB ---")
    print(smt, end="")
    result = subprocess.run([z3, "-in"], input=smt, text=True,
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    print("--- Z3 result ---")
    print(result.stdout, end="")
    if result.returncode != 0:
        return result.returncode

    expected = "sat" if args.mutant else "unsat"
    first = result.stdout.strip().splitlines()[0] if result.stdout.strip() else ""
    if first != expected:
        print(f"FAIL: expected {expected}, got {first or 'no result'}")
        return 1
    print(f"PASS: expected {expected}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
