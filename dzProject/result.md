D:\tldr\TVDSL\dzProject>py tools\translation_validation.py --rule mul-one --z3 C:\z3\bin\z3.exe
--- SMT-LIB ---
; Translation validation for peephole rule: mul-one
(set-logic QF_LIA)
(declare-const x Int)
; Find a value for which before and after differ.
(assert (not (= (* x 1) x)))
(check-sat)
(get-model)
--- Z3 result ---
unsat
(error "line 7 column 10: model is not available")

D:\tldr\TVDSL\dzProject>py tools\translation_validation.py --rule add-zero --z3 C:\z3\bin\z3.exe
--- SMT-LIB ---
; Translation validation for peephole rule: add-zero
(set-logic QF_LIA)
(declare-const x Int)
; Find a value for which before and after differ.
(assert (not (= (+ x 0) x)))
(check-sat)
(get-model)
--- Z3 result ---
unsat
(error "line 7 column 10: model is not available")

D:\tldr\TVDSL\dzProject>py tools\translation_validation.py --rule mul-one --z3 C:\z3\bin\z3.exe
--- SMT-LIB ---
; Translation validation for peephole rule: mul-one
(set-logic QF_LIA)
(declare-const x Int)
; Find a value for which before and after differ.
(assert (not (= (* x 1) x)))
(check-sat)
(get-model)
--- Z3 result ---
unsat
(error "line 7 column 10: model is not available")

D:\tldr\TVDSL\dzProject>py tools\translation_validation.py --rule add-zero --mutant --z3 C:\z3\bin\z3.exe
--- SMT-LIB ---
; Translation validation for peephole rule: add-zero
(set-logic QF_LIA)
(declare-const x Int)
; Find a value for which before and after differ.
(assert (not (= (+ x 0) (+ x 1))))
(check-sat)
(get-model)
--- Z3 result ---
sat
(
  (define-fun x () Int
    0)
)
PASS: expected sat

D:\tldr\TVDSL\dzProject>py tools\translation_validation.py --rule mul-one --mutant --z3 C:\z3\bin\z3.exe
--- SMT-LIB ---
; Translation validation for peephole rule: mul-one
(set-logic QF_LIA)
(declare-const x Int)
; Find a value for which before and after differ.
(assert (not (= (* x 1) (* x 2))))
(check-sat)
(get-model)
--- Z3 result ---
sat
(
  (define-fun x () Int
    1)
)
PASS: expected sat
