;; Adapted from the constraint macros in the vendor ba.h.
;; https://github.com/GravisZro/BA2-toolchain/blob/077e3c7483dd3af8f4f5a27af5700afdc5211348/gcc-4.7.4-ba-r36379.tar.xz
;; Distributed under GPL-3.0-or-later with this GCC backend.
(define_register_constraint "Z" "FDPTR_REGS" "Function descriptor register.")
(define_register_constraint "a" "MAC_REGS" "Multiply-accumulate register.")
(define_constraint "I" "Vendor I immediate range."
  (and (match_code "const_int")
       (match_test "ba_const_ok_for_letter (ival, 'I')")))
(define_constraint "J" "Vendor J immediate range."
  (and (match_code "const_int")
       (match_test "ba_const_ok_for_letter (ival, 'J')")))
(define_constraint "K" "Vendor K immediate range."
  (and (match_code "const_int")
       (match_test "ba_const_ok_for_letter (ival, 'K')")))
(define_constraint "L" "Vendor L immediate range."
  (and (match_code "const_int")
       (match_test "ba_const_ok_for_letter (ival, 'L')")))
(define_constraint "M" "Vendor M immediate range."
  (and (match_code "const_int")
       (match_test "ba_const_ok_for_letter (ival, 'M')")))
(define_constraint "N" "Vendor N immediate range."
  (and (match_code "const_int")
       (match_test "ba_const_ok_for_letter (ival, 'N')")))
(define_constraint "O" "Vendor O immediate range."
  (and (match_code "const_int")
       (match_test "ba_const_ok_for_letter (ival, 'O')")))
(define_constraint "P" "Vendor P immediate range."
  (and (match_code "const_int")
       (match_test "ba_const_ok_for_letter (ival, 'P')")))

(define_constraint "G" "Floating-point zero."
  (and (match_code "const_double")
       (match_test "op == CONST0_RTX (GET_MODE (op))")))
(define_constraint "Q" "Symbolic move operand."
  (and (match_test "CONSTANT_P (op) && GET_CODE (op) != HIGH")
       (match_test "move_operand (op, VOIDmode)")))
(define_constraint "R" "Constant outside small data."
  (and (match_test "CONSTANT_P (op)")
       (match_test "!ba_small_data_pattern_p (op)")))
(define_constraint "S" "Global offset table operand."
  (match_test "got_operand (op, VOIDmode)"))
