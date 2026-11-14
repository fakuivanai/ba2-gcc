/* Adapted from the BA vendor backend in gcc-4.7.4-ba-r36379.tar.xz.
   Source: https://github.com/GravisZro/BA2-toolchain/blob/077e3c7483dd3af8f4f5a27af5700afdc5211348/gcc-4.7.4-ba-r36379.tar.xz
   Original copyright and license follow. */
;; ba22 Scheduling
;;
;; Copyright (C) 2009 Free Software Foundation, Inc.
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
;; The ba2 architecture is one insn issue processor.
;;
;; CPU execution units of the ba22 processor:
;;
;; _e		describes execute stage
;; _m		describes memory stage
;; _w		describes write back stage
;; _b		describes 'bus' stage


(define_automaton "ba22")

(define_cpu_unit "_e, _m, _w, _f1, _f2, _f3, _f4, _b" "ba22")

(define_reservation "_f" "_f1+_f2+_f3+_f4")


(define_insn_reservation "ba22_alu" 1
			 (and (eq_attr "cpu" "ba22")
			      (eq_attr "type" "logic,add,shift"))
			 "_e, _m, _f, _w")

(define_insn_reservation "ba22_load" 2
			(and (eq_attr "cpu" "ba22")
			     (eq_attr "type" "load"))
			"_e, _m+_f, _b, _w")

(define_insn_reservation "ba22_store" 1
			(and (eq_attr "cpu" "ba22")
			     (eq_attr "type" "store"))
			"_e, _m+_f, _b*2")

(define_insn_reservation "ba22_mul" 2
			(and (eq_attr "cpu" "ba22")
			     (eq_attr "type" "mul"))
			"_e, _m+_f, nothing, _w")

(define_insn_reservation "ba22_div" 10
			(and (eq_attr "cpu" "ba22")
			     (eq_attr "type" "div"))
			"_e, _m*10, nothing, _w")

(define_insn_reservation "ba22_jmpbra" 4
			(and (eq_attr "cpu" "ba22")
			     (eq_attr "type" "jump")
     			     (eq_attr "type" "branch"))
			"_e")

(define_insn_reservation "ba22_fp" 5
			(and (eq_attr "cpu" "ba22")
			     (eq_attr "type" "fp"))
			     "_e, _f1, _f2, _f3, _f4, _w")

;; Be optimistic
(define_insn_reservation "ba22_unknown" 1
                         (and (eq_attr "cpu" "ba22")
			      (eq_attr "type" "unknown"))
			 "_e, _m, _f, _w")
