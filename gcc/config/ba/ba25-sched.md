/* Adapted from the BA vendor backend in gcc-4.7.4-ba-r36379.tar.xz.
   Source: https://github.com/GravisZro/BA2-toolchain/blob/077e3c7483dd3af8f4f5a27af5700afdc5211348/gcc-4.7.4-ba-r36379.tar.xz
   Original copyright and license follow. */
;; ba25 Scheduling
;;
;; Copyright (C) 2011-2013 Free Software Foundation, Inc.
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
;;
;; The ba25 architecture is one insn issue processor.
;;
;; CPU execution units of the ba25 processor:
;;
;; r		register access
;; e		execute stage
;; l		load stage
;; w		r2r stage
;; m1		multiplier stage1
;; m2		multiplier stage2
;; m3		multiplier stage3
;; d		divider


(define_automaton "ba25")

(define_cpu_unit "r, e, l, w, m1, m2, m3, d" "ba25")
(define_reservation "rewl" "r+e+l+w")
(define_reservation "rel" "r+e+l")

(define_insn_reservation "ba25_alu" 2
			 (and (eq_attr "cpu" "ba25")
			      (eq_attr "type" "logic,add,shift,move,extend,compare"))
			 "r, e, w")

(define_insn_reservation "ba25_load" 3
			(and (eq_attr "cpu" "ba25")
			     (eq_attr "type" "load"))
			"r, e, l, w")

(define_insn_reservation "ba25_store" 1
			(and (eq_attr "cpu" "ba25")
			     (eq_attr "type" "store"))
			"r, e, l")

(define_insn_reservation "ba25_mul" 4
			(and (eq_attr "cpu" "ba25")
			     (eq_attr "type" "mul"))
			"r, m1, m2, m3, w")

(define_insn_reservation "ba25_mac" 4
			(and (eq_attr "cpu" "ba25")
			     (eq_attr "type" "mac"))
			"r, m1, m2, m3")

(define_insn_reservation "ba25_div" 33
			(and (eq_attr "cpu" "ba25")
			     (eq_attr "type" "div"))
			"r, d*33, w")

(define_insn_reservation "ba25_lsjma" 5
			(and (eq_attr "cpu" "ba25")
			     (eq_attr "type" "lsjma"))
			"r, r+e, r+e+w+l, e+l, w")

;; Assume 4 registers are loaded (a typical case)
(define_insn_reservation "ba25_reti" 7
			(and (eq_attr "cpu" "ba25")
			     (eq_attr "type" "reti"))
			"r, r+e, rewl*2, e+l+w, w")

;; Assume 4 registers are stored (a typical case).
(define_insn_reservation "ba25_entri" 1
			(and (eq_attr "cpu" "ba25")
			     (eq_attr "type" "entri"))
			"r, r+e, rel*2, e")

;; Assume 2 registers are loaded (a typical case).
(define_insn_reservation "ba25_mlwz" 4
			(and (eq_attr "cpu" "ba25")
			     (eq_attr "type" "mload"))
			"r, r+e, rewl, e+l+w, w")

;; Assume 2 registers are stored.  The by-pass below will fix it to
;; the correct value for each dependancy combination.
(define_insn_reservation "ba25_msw" 1
			(and (eq_attr "cpu" "ba25")
			     (eq_attr "type" "mstore"))
			"r, r+e, rel, e")

(define_insn_reservation "ba25_jmpbra" 1
			(and (eq_attr "cpu" "ba25")
			     (eq_attr "type" "jump,branch"))
			"r, e")

; No floating point unit for now
;(define_insn_reservation "ba25_fp" 5
;			(and (eq_attr "cpu" "ba25")
;			     (eq_attr "type" "fp"))
;			     "e, f1, f2, f3, f4, w")

;; Be optimistic
(define_insn_reservation "unknown" 2
                         (and (eq_attr "cpu" "ba25")
			      (eq_attr "type" "unknown"))
			 "r, e, w")

