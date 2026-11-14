/* Adapted from the BA vendor backend in gcc-4.7.4-ba-r36379.tar.xz.
   Source: https://github.com/GravisZro/BA2-toolchain/blob/077e3c7483dd3af8f4f5a27af5700afdc5211348/gcc-4.7.4-ba-r36379.tar.xz
   Original copyright and license follow. */
;; GCC machine description for Beyond Architecture DSP instructions.
;; Copyright (C) 2012  Free Software Foundation, Inc.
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

(define_insn "ba2_slls"
  [(set (match_operand:SI 0 "register_operand" "=r,r")
        (ss_ashift:SI (match_operand:SI 1 "register_operand" "r,r")
		      (match_operand:SI 2 "arith_operand" "r,L")))
   (clobber (reg:CC CC_FLAG))]
  "TARGET_DSP"
  "@
   b.slls  \t%0,%1,%2
   b.sllis \t%0,%1,%2")

(define_insn "ba2_sqr"
  [(set (match_operand:SI 0 "register_operand" "=r")
        (sqrt:SI (match_operand:SI 1 "register_operand" "r")))]
  "TARGET_DSP"
  "b.sqr   \t%0,%1")

(define_insn "ba2_sqra"
  [(set (match_operand:SI 0 "register_operand" "=r")
        (unspec:SI [(match_operand:SI 1 "register_operand" "0")
                    (match_operand:SI 2 "register_operand" "r")]
		   UNSPEC_SQRA))]
  "TARGET_DSP"
  "b.sqra  \t%0,%2")

(define_insn "ba2_abs"
  [(set (match_operand:SI 0 "register_operand" "=r")
        (ss_abs:SI (match_operand:SI 1 "register_operand" "r")))
   (clobber (reg:CC CC_FLAG))]
  "TARGET_DSP"
  "b.abs   \t%0,%1")

(define_insn "ba2_neg"
  [(set (match_operand:SI 0 "register_operand" "=r")
        (ss_neg:SI (match_operand:SI 1 "register_operand" "r")))
   (clobber (reg:CC CC_FLAG))]
  "TARGET_DSP"
  "b.neg   \t%0,%1")

(define_insn "ba2_mulas"
  [(set (match_operand:SI 0 "register_operand" "=r")
	(truncate:SI
	  (lshiftrt:DI
	    (mult:DI
	      (sign_extend:DI (match_operand:SI 1 "register_operand" "r"))
	      (sign_extend:DI (match_operand:SI 2 "register_operand" "r")))
	    (match_operand:SI 3 "const_int_operand" "L"))))]
  "TARGET_DSP"
  "b.mulas \t%0,%1,%2,%3")

(define_insn "ba2_muluas"
  [(set (match_operand:SI 0 "register_operand" "=r")
	(truncate:SI
	  (lshiftrt:DI
	    (mult:DI
	      (zero_extend:DI (match_operand:SI 1 "register_operand" "r"))
	      (zero_extend:DI (match_operand:SI 2 "register_operand" "r")))
	    (match_operand:SI 3 "const_int_operand" "L"))))]
  "TARGET_DSP"
  "b.muluas\t%0,%1,%2,%3")

(define_insn "ba2_mulras"
  [(set (match_operand:SI 0 "register_operand" "=r")
        (unspec:SI [(match_operand:SI 1 "register_operand" "r")
		    (match_operand:SI 2 "register_operand" "r")
		    (match_operand:SI 3 "const_int_operand" "L")]
		   UNSPEC_MULRAS))]
  "TARGET_DSP"
  "b.mulras\t%0,%1,%2,%3")

(define_insn "ba2_muluras"
  [(set (match_operand:SI 0 "register_operand" "=r")
        (unspec:SI [(match_operand:SI 1 "register_operand" "r")
		    (match_operand:SI 2 "register_operand" "r")
		    (match_operand:SI 3 "const_int_operand" "L")]
		   UNSPEC_MULURAS))]
  "TARGET_DSP"
  "b.muluras\t%0,%1,%2,%3")

(define_insn "ba2_adds"
  [(set (match_operand:SI 0 "register_operand" "=r")
        (ss_plus:SI (match_operand:SI 1 "register_operand" "r")
		    (match_operand:SI 2 "register_operand" "r")))
   (clobber (reg:CC CC_FLAG))]
  "TARGET_DSP"
  "b.adds  \t%0,%1,%2")

(define_insn "ba2_subs"
  [(set (match_operand:SI 0 "register_operand" "=r")
        (ss_minus:SI (match_operand:SI 1 "register_operand" "r")
		     (match_operand:SI 2 "register_operand" "r")))
   (clobber (reg:CC CC_FLAG))]
  "TARGET_DSP"
  "b.subs  \t%0,%1,%2")

(define_insn "ba2_mulsu"
  [(set (match_operand:SI 0 "register_operand" "=r")
	(truncate:SI
	  (mult:DI
	    (sign_extend:DI (match_operand:SI 1 "register_operand" "r"))
	    (zero_extend:DI (match_operand:SI 2 "register_operand" "r")))))]
  "TARGET_DSP"
  "b.mulsu \t%0,%1,%2")

(define_insn "ba2_mulhsu"
  [(set (match_operand:SI 0 "register_operand" "=r")
	(truncate:SI
	  (lshiftrt:DI
	    (mult:DI
	      (sign_extend:DI (match_operand:SI 1 "register_operand" "r"))
	      (zero_extend:DI (match_operand:SI 2 "register_operand" "r")))
	  (const_int 32))))]
  "TARGET_DSP"
  "b.mulhsu\t%0,%1,%2")

(define_expand "ba2_mulhlsu"
  [(match_operand:DI 0 "register_operand" "")
   (match_operand:SI 1 "register_operand" "")
   (match_operand:SI 2 "register_operand" "")]
  "TARGET_DSP"
{
  rtx high = gen_highpart (SImode, operands[0]);
  rtx low = gen_lowpart (SImode, operands[0]);

  emit_insn (gen_ba2_mulhlsu_1 (high, low, operands[1], operands[2]));
  DONE;
})

(define_insn "ba2_mulhlsu_1"
  [(set (match_operand:SI 0 "register_operand" "=r")
	(truncate:SI
	  (lshiftrt:DI
	    (mult:DI
	      (sign_extend:DI (match_operand:SI 2 "register_operand" "r"))
	      (zero_extend:DI (match_operand:SI 3 "register_operand" "r")))
	  (const_int 32))))
   (set (match_operand:SI 1 "register_operand" "=r")
	(truncate:SI
	  (mult:DI (sign_extend:DI (match_dup 2))
		   (zero_extend:DI (match_dup 3)))))]
  "TARGET_DSP"
  "b.mulhlsu\t%0,%1,%2,%3")

(define_insn "ba2_smultt"
  [(set (match_operand:SI 0 "register_operand" "=r")
	(mult:SI
	  (ashiftrt:SI
	    (match_operand:SI 1 "register_operand" "r") (const_int 16))
	  (ashiftrt:SI
	    (match_operand:SI 2 "register_operand" "r") (const_int 16))))]
  "TARGET_DSP"
  "b.smultt\t%0,%1,%2")

(define_insn "ba2_smultb"
  [(set (match_operand:SI 0 "register_operand" "=r")
	(mult:SI
	  (ashiftrt:SI
	    (match_operand:SI 1 "register_operand" "r") (const_int 16))
	  (sign_extend:SI
	    (truncate:HI (match_operand:SI 2 "register_operand" "r")))))]
  "TARGET_DSP"
  "b.smultb\t%0,%1,%2")

(define_insn "mulhisi3"
  [(set (match_operand:SI 0 "register_operand" "=r")
	(mult:SI
	  (sign_extend:SI (match_operand:HI 1 "register_operand" "r"))
	  (sign_extend:SI (match_operand:HI 2 "register_operand" "r"))))]
  "TARGET_DSP"
  "b.smulbb\t%0,%1,%2")
 
(define_insn "ba2_smulbb"
  [(set (match_operand:SI 0 "register_operand" "=r")
	(mult:SI
	  (sign_extend:SI
	    (truncate:HI (match_operand:SI 1 "register_operand" "r")))
	  (sign_extend:SI
	    (truncate:HI (match_operand:SI 2 "register_operand" "r")))))]
  "TARGET_DSP"
  "b.smulbb\t%0,%1,%2")

(define_insn "ba2_smulwb"
  [(set (match_operand:SI 0 "register_operand" "=r")
  	(ashiftrt:SI
	  (mult:SI
	    (match_operand:SI 1 "register_operand" "r")
	    (sign_extend:SI
	      (truncate:HI (match_operand:SI 2 "register_operand" "r"))))
	  (const_int 16)))]
  "TARGET_DSP"
  "b.smulwb\t%0,%1,%2")

(define_insn "ba2_smulwt"
  [(set (match_operand:SI 0 "register_operand" "=r")
  	(ashiftrt:SI
	  (mult:SI
	    (match_operand:SI 1 "register_operand" "r")
	    (ashiftrt:SI
	      (match_operand:SI 2 "register_operand" "r") (const_int 16)))
	  (const_int 16)))
   (clobber (reg:CC CC_FLAG))]
  "TARGET_DSP"
  "b.smulwt\t%0,%1,%2")

(define_insn "ba2_umultt"
  [(set (match_operand:SI 0 "register_operand" "=r")
	(mult:SI
	  (lshiftrt:SI
	    (match_operand:SI 1 "register_operand" "r") (const_int 16))
	  (lshiftrt:SI
	    (match_operand:SI 2 "register_operand" "r") (const_int 16))))]
  "TARGET_DSP"
  "b.umultt\t%0,%1,%2")

(define_insn "ba2_umultb"
  [(set (match_operand:SI 0 "register_operand" "=r")
	(mult:SI
	  (lshiftrt:SI
	    (match_operand:SI 1 "register_operand" "r") (const_int 16))
	  (zero_extend:SI
	    (truncate:HI (match_operand:SI 2 "register_operand" "r")))))]
  "TARGET_DSP"
  "b.umultb\t%0,%1,%2")

(define_insn "umulhisi3"
  [(set (match_operand:SI 0 "register_operand" "=r")
	(mult:SI
	  (zero_extend:SI (match_operand:HI 1 "register_operand" "r"))
	  (zero_extend:SI (match_operand:HI 2 "register_operand" "r"))))]
  "TARGET_DSP"
  "b.umulbb\t%0,%1,%2")

(define_insn "ba2_umulbb"
  [(set (match_operand:SI 0 "register_operand" "=r")
	(mult:SI
	  (zero_extend:SI
	    (truncate:HI (match_operand:SI 1 "register_operand" "r")))
	  (zero_extend:SI
	    (truncate:HI (match_operand:SI 2 "register_operand" "r")))))]
  "TARGET_DSP"
  "b.umulbb\t%0,%1,%2")

(define_insn "ba2_umulwb"
  [(set (match_operand:SI 0 "register_operand" "=r")
  	(lshiftrt:SI
	  (mult:SI
	    (match_operand:SI 1 "register_operand" "r")
	    (zero_extend:SI
	      (truncate:HI (match_operand:SI 2 "register_operand" "r"))))
	  (const_int 16)))]
  "TARGET_DSP"
  "b.umulwb\t%0,%1,%2")

(define_insn "ba2_umulwt"
  [(set (match_operand:SI 0 "register_operand" "=r")
  	(lshiftrt:SI
	  (mult:SI
	    (match_operand:SI 1 "register_operand" "r")
	    (lshiftrt:SI
	      (match_operand:SI 2 "register_operand" "r") (const_int 16)))
	  (const_int 16)))]
  "TARGET_DSP"
  "b.umulwt\t%0,%1,%2")

(define_expand "smaxsi3"
  [(set (match_operand:SI 0 "register_operand")
        (smax:SI (match_operand:SI 1 "register_operand")
		 (match_operand:SI 2 "register_operand")))]
  "TARGET_DSP")

(define_insn "ba2_max"
  [(set (match_operand:SI 0 "register_operand" "=r")
        (smax:SI (match_operand:SI 1 "register_operand" "r")
		 (match_operand:SI 2 "register_operand" "r")))]
  "TARGET_DSP"
  "b.max   \t%0,%1,%2")

(define_expand "sminsi3"
  [(set (match_operand:SI 0 "register_operand")
        (smin:SI (match_operand:SI 1 "register_operand")
		 (match_operand:SI 2 "register_operand")))]
  "TARGET_DSP")

(define_insn "ba2_min"
  [(set (match_operand:SI 0 "register_operand" "=r")
        (smin:SI (match_operand:SI 1 "register_operand" "r")
		 (match_operand:SI 2 "register_operand" "r")))]
  "TARGET_DSP"
  "b.min   \t%0,%1,%2")

(define_insn "ba2_lim"
  [(set (match_operand:SI 0 "register_operand" "=r")
        (unspec:SI [(match_operand:SI 1 "register_operand" "r")
		    (match_operand:SI 2 "register_operand" "r")]
		   UNSPEC_LIM))
   (clobber (reg:CC CC_FLAG))]
  "TARGET_DSP"
  "b.lim   \t%0,%1,%2")

(define_insn "ba2_smadtt"
  [(set (match_operand:SI 0 "register_operand" "=r")
	(plus: SI
	  (mult:SI
	    (ashiftrt:SI
	      (match_operand:SI 1 "register_operand" "r") (const_int 16))
	    (ashiftrt:SI
	      (match_operand:SI 2 "register_operand" "r") (const_int 16)))
	  (match_operand:SI 3 "register_operand" "r")))]
  "TARGET_DSP"
  "b.smadtt\t%0,%1,%2,%3")

(define_insn "ba2_smadtb"
  [(set (match_operand:SI 0 "register_operand" "=r")
	(plus: SI
	  (mult:SI
	    (ashiftrt:SI
	      (match_operand:SI 1 "register_operand" "r") (const_int 16))
	    (sign_extend:SI
	      (truncate:HI (match_operand:SI 2 "register_operand" "r"))))
	  (match_operand:SI 3 "register_operand" "r")))]
  "TARGET_DSP"
  "b.smadtb\t%0,%1,%2,%3")

(define_insn "maddhisi4"
  [(set (match_operand:SI 0 "register_operand" "=r")
	(plus: SI
	  (mult:SI
	    (sign_extend:SI (match_operand:HI 1 "register_operand" "r"))
	    (sign_extend:SI (match_operand:HI 2 "register_operand" "r")))
	  (match_operand:SI 3 "register_operand" "r")))]
  "TARGET_DSP"
  "b.smadbb\t%0,%1,%2,%3")

(define_insn "ba2_smadbb"
  [(set (match_operand:SI 0 "register_operand" "=r")
	(plus: SI
	  (mult:SI
	    (sign_extend:SI
	      (truncate:HI (match_operand:SI 1 "register_operand" "r")))
	    (sign_extend:SI
	      (truncate:HI (match_operand:SI 2 "register_operand" "r"))))
	  (match_operand:SI 3 "register_operand" "r")))]
  "TARGET_DSP"
  "b.smadbb\t%0,%1,%2,%3")

(define_insn "ba2_smadwb"
  [(set (match_operand:SI 0 "register_operand" "=r")
	(plus: SI
  	  (ashiftrt:SI
	    (mult:SI
	      (match_operand:SI 1 "register_operand" "r")
	      (sign_extend:SI
		(truncate:HI (match_operand:SI 2 "register_operand" "r"))))
	    (const_int 16))
	  (match_operand:SI 3 "register_operand" "r")))]
  "TARGET_DSP"
  "b.smadwb\t%0,%1,%2,%3")

(define_insn "ba2_smadwt"
  [(set (match_operand:SI 0 "register_operand" "=r")
	(plus: SI
  	  (ashiftrt:SI
	    (mult:SI
	      (match_operand:SI 1 "register_operand" "r")
	      (ashiftrt:SI
	        (match_operand:SI 2 "register_operand" "r") (const_int 16)))
	    (const_int 16))
	  (match_operand:SI 3 "register_operand" "r")))]
  "TARGET_DSP"
  "b.smadwt\t%0,%1,%2,%3")

(define_insn "ba2_umadtt"
  [(set (match_operand:SI 0 "register_operand" "=r")
	(plus: SI
	  (mult:SI
	    (lshiftrt:SI
	      (match_operand:SI 1 "register_operand" "r") (const_int 16))
	    (lshiftrt:SI
	      (match_operand:SI 2 "register_operand" "r") (const_int 16)))
	  (match_operand:SI 3 "register_operand" "r")))]
  "TARGET_DSP"
  "b.umadtt\t%0,%1,%2,%3")

(define_insn "ba2_umadtb"
  [(set (match_operand:SI 0 "register_operand" "=r")
	(plus: SI
	  (mult:SI
	    (lshiftrt:SI
	      (match_operand:SI 1 "register_operand" "r") (const_int 16))
	    (zero_extend:SI
	      (truncate:HI (match_operand:SI 2 "register_operand" "r"))))
	  (match_operand:SI 3 "register_operand" "r")))]
  "TARGET_DSP"
  "b.umadtb\t%0,%1,%2,%3")

(define_insn "umaddhisi4"
  [(set (match_operand:SI 0 "register_operand" "=r")
	(plus: SI
	  (mult:SI
	    (zero_extend:SI (match_operand:HI 1 "register_operand" "r"))
	    (zero_extend:SI (match_operand:HI 2 "register_operand" "r")))
	  (match_operand:SI 3 "register_operand" "r")))]
  "TARGET_DSP"
  "b.smadbb\t%0,%1,%2,%3")

(define_insn "ba2_umadbb"
  [(set (match_operand:SI 0 "register_operand" "=r")
	(plus: SI
	  (mult:SI
	    (zero_extend:SI
	      (truncate:HI (match_operand:SI 1 "register_operand" "r")))
	    (zero_extend:SI
	      (truncate:HI (match_operand:SI 2 "register_operand" "r"))))
	  (match_operand:SI 3 "register_operand" "r")))]
  "TARGET_DSP"
  "b.umadbb\t%0,%1,%2,%3")

(define_insn "ba2_umadwb"
  [(set (match_operand:SI 0 "register_operand" "=r")
	(plus: SI
  	  (lshiftrt:SI
	    (mult:SI
	      (match_operand:SI 1 "register_operand" "r")
	      (zero_extend:SI
		(truncate:HI (match_operand:SI 2 "register_operand" "r"))))
	    (const_int 16))
	  (match_operand:SI 3 "register_operand" "r")))]
  "TARGET_DSP"
  "b.umadwb\t%0,%1,%2,%3")

(define_insn "ba2_umadwt"
  [(set (match_operand:SI 0 "register_operand" "=r")
	(plus: SI
  	  (lshiftrt:SI
	    (mult:SI
	      (match_operand:SI 1 "register_operand" "r")
	      (lshiftrt:SI
	        (match_operand:SI 2 "register_operand" "r") (const_int 16)))
	    (const_int 16))
	  (match_operand:SI 3 "register_operand" "r")))]
  "TARGET_DSP"
  "b.umadwt\t%0,%1,%2,%3")


(define_insn "ba2_lwza"
  [(set (match_operand:SI 0 "register_operand" "=r")
  	(mem:SI (post_modify:SI
		  (match_operand:SI 1 "register_operand" "+r")
		  (plus:SI (match_dup 1)
			   (match_operand:SI 2 "const_int_operand" "L")))))]
  "TARGET_DSP"
  "b.lwza  \t%0,%1,%2")

(define_insn "ba2_swa"
    [(set (mem:SI (post_modify:SI
    	  	    (match_operand:SI 0 "register_operand" "+r")
		    (plus:SI (match_dup 0)
			     (match_operand:SI 2 "const_int_operand" "L"))))
	  (match_operand:SI 1 "register_operand" "r"))]
  "TARGET_DSP"
  "b.swa   \t%0,%1,%2")
