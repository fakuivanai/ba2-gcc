/* Adapted from the BA vendor backend in gcc-4.7.4-ba-r36379.tar.xz.
   Source: https://github.com/GravisZro/BA2-toolchain/blob/077e3c7483dd3af8f4f5a27af5700afdc5211348/gcc-4.7.4-ba-r36379.tar.xz
   Original copyright and license follow. */
;; GCC machine description for Beyond Architecture sync instructions.
;; Copyright (C) 2009, 2010, 2011  Free Software Foundation, Inc.
;;
;; This file is part of GCC.
;;
;; GCC is free software; you can redistribute it and/or modify
;; it under the terms of the GNU General Public License as published by
;; the Free Software Foundation; either version 3, or (at your option)
;; any later version.
;;
;; GCC is distributed in the hope that it will be useful,
;; but WITHOUT ANY WARRANTY; without even the implied warranty of
;; MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
;; GNU General Public License for more details.
;;
;; You should have received a copy of the GNU General Public License
;; along with GCC; see the file COPYING3.  If not see
;; <http://www.gnu.org/licenses/>.

(define_expand "sync_compare_and_swapsi"
  [(parallel
    [(set (match_operand:SI 0 "register_operand" "")
	  (match_operand:SI 1 "memory_operand" ""))
     (set (match_dup 1)
	  (unspec_volatile:SI [(match_dup 1)
			       (match_operand:SI 2 "register_operand" "")
			       (match_operand:SI 3 "register_operand" "")]
	   UNSPECV_COMPARE_AND_SWAP))
     (clobber (reg:CC CC_FLAG))
     (clobber (match_scratch:SI 4 ""))])]
  "TARGET_HARD_ATOMICS"
{
  rtx addr = force_reg (SImode, XEXP (operands[1], 0));
  operands[1] = replace_equiv_address (operands[1], addr);
})

(define_insn "*sync_compare_and_swapsi"
  [(set (match_operand:SI 0 "register_operand" "=r")
	(mem:SI (match_operand:SI 1 "register_operand" "r")))
   (set (mem:SI (match_dup 1))
	(unspec_volatile:SI [(mem:SI (match_dup 1))
			     (match_operand:SI 2 "register_operand" "r")
			     (match_operand:SI 3 "register_operand" "r")]
	 UNSPECV_COMPARE_AND_SWAP))
   (clobber (reg:CC CC_FLAG))
   (clobber (match_scratch:SI 4 "=&r"))]
  "TARGET_HARD_ATOMICS"
  "b.mov\t%4,%2\;b.cmpxchg\t%4,%3,%1\;b.cmov\t%0,%4,%2")

(define_expand "sync_compare_and_swap_ccsi"
  [(parallel
    [(set (match_operand:SI 0 "register_operand" "")
	  (match_operand:SI 1 "memory_operand" ""))
     (set (match_dup 1)
	  (unspec_volatile:SI [(match_dup 1)
			       (match_operand:SI 2 "register_operand" "")
			       (match_operand:SI 3 "register_operand" "")]
	   UNSPECV_COMPARE_AND_SWAP))
     (set (match_dup 4)
	  (compare:CC
	    (unspec_volatile:SI
	      [(match_dup 1) (match_dup 2) (match_dup 3)]
	      UNSPECV_COMPARE_AND_SWAP)
	    (match_dup 2)))
     (clobber (match_scratch:SI 5 ""))])]
  "TARGET_HARD_ATOMICS"
{
  rtx addr = force_reg (SImode, XEXP (operands[1], 0));
  operands[1] = replace_equiv_address (operands[1], addr);

  operands[4] = gen_rtx_REG (CCmode, CC_FLAG);
  ba_compare_op0 = operands[3];
  ba_compare_op1 = NULL_RTX;
  ba_compare_emitted = operands[4];
})

(define_insn "*sync_compare_and_swap_ccsi"
  [(set (match_operand:SI 0 "register_operand" "=r")
	(mem:SI (match_operand:SI 1 "register_operand" "r")))
   (set (mem:SI (match_dup 1))
	(unspec_volatile:SI [(mem:SI (match_dup 1))
			     (match_operand:SI 2 "register_operand" "r")
			     (match_operand:SI 3 "register_operand" "r")]
	 UNSPECV_COMPARE_AND_SWAP))
   (set (reg:CC CC_FLAG)
	(compare:CC
	  (unspec_volatile:SI
	    [(mem:SI (match_dup 1)) (match_dup 2) (match_dup 3)]
	    UNSPECV_COMPARE_AND_SWAP)
	  (match_dup 2)))
   (clobber (match_scratch:SI 4 "=&r"))]
  "TARGET_HARD_ATOMICS"
  "b.mov\t%4,%2\;b.cmpxchg\t%4,%3,%1\;b.cmov\t%0,%4,%2")

(define_insn "*sync_compare_and_swap_cconlysi"
  [(set (reg:CC CC_FLAG)
	(compare:CC
	  (unspec_volatile:SI
	    [(mem:SI (match_operand:SI 1 "register_operand" "r"))
	     (match_operand:SI 2 "register_operand" "0")
	     (match_operand:SI 3 "register_operand" "r")]
	    UNSPECV_COMPARE_AND_SWAP)
	  (match_dup 2)))
   (clobber (match_scratch:SI 0 "=r"))]
  "TARGET_HARD_ATOMICS"
  "b.cmpxchg\t%0,%3,%1")

(define_expand "sync_new_addsi"
  [(parallel
    [(set (match_operand:SI 0 "register_operand" "")
          (plus:SI (match_operand:SI 1 "memory_operand" "")
		   (match_operand:SI 2 "register_operand" "")))
     (set (match_dup 1)
	  (unspec_volatile:SI
	    [(plus:SI (match_dup 1) (match_dup 2))]
	   UNSPECV_SYNC_NEW_OP))])]
  "TARGET_HARD_ATOMICS"
{
  rtx addr = force_reg (SImode, XEXP (operands[1], 0));
  operands[1] = replace_equiv_address (operands[1], addr);
})

(define_insn "*sync_new_addsi"
  [(set (match_operand:SI 0 "register_operand" "=r")
        (plus:SI (mem:SI (match_operand:SI 1 "register_operand" "r"))
		 (match_operand:SI 2 "register_operand" "r")))
   (set (mem:SI (match_dup 1))
	(unspec_volatile:SI
	  [(plus:SI (mem:SI (match_dup 1)) (match_dup 2))]
	 UNSPECV_SYNC_NEW_OP))]
  "TARGET_HARD_ATOMICS"
  "b.aadd  \t%0,%2,%1")