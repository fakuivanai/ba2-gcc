/* Adapted from the BA vendor backend in gcc-4.7.4-ba-r36379.tar.xz.
   Source: https://github.com/GravisZro/BA2-toolchain/blob/077e3c7483dd3af8f4f5a27af5700afdc5211348/gcc-4.7.4-ba-r36379.tar.xz
   Original copyright and license follow. */
;; Machine description for GNU compiler, Beyond Architecture
;; Copyright (C) 1999-2006, 2008-2013  Free Software Foundation, Inc.
;; Contributed by
;;   Damjan Lampret <lampret@opencores.org> in 1999.
;; Major optimizations by
;;   Matjaz Breskvar <matjaz.breskvar@beyondsemi.com> in 2005
;;   Uros Bizjak <urosb@beyondsemi.com> in 2005, 2006 and 2007.

;; This file is part of GNU CC.

;; GNU CC is free software; you can redistribute it and/or modify
;; it under the terms of the GNU General Public License as published by
;; the Free Software Foundation; either version 1, or (at your option)
;; any later version.

;; GNU CC is distributed in the hope that it will be useful,
;; but WITHOUT ANY WARRANTY; without even the implied warranty of
;; MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
;; GNU General Public License for more details.

;; You should have received a copy of the GNU General Public License
;; along with GNU CC; see the file COPYING.  If not, write to
;; the Free Software Foundation, 59 Temple Place - Suite 330,
;; Boston, MA 02111-1307, USA.

(define_constants
  [(UNSPEC_LOAD		0)
   (UNSPEC_STORE	1)

   (UNSPEC_MACRC	2)
   (UNSPEC_MAC		3)
   (UNSPEC_BITREV	4)
   (UNSPEC_FLB		5)
   (UNSPEC_SWAB		6)

   (UNSPEC_SET_GOT	7)
   (UNSPEC_SET_FDPTR	8)
   (UNSPEC_SET_FDPTR_L	9)
   (UNSPEC_TLS_LDM	10)
   (UNSPEC_LOAD_GOT	11)

   (UNSPEC_EH_RETURN	20)

   (UNSPEC_MACS		30)
   (UNSPEC_MACSU	31)
   (UNSPEC_MACUU	32)
   (UNSPEC_SMACTT	33)
   (UNSPEC_SMACBB	34)
   (UNSPEC_SMACTB	35)
   (UNSPEC_UMACTT	36)
   (UNSPEC_UMACBB	37)
   (UNSPEC_UMACTB	38)
   (UNSPEC_MSU		39)
   (UNSPEC_MSUS		40)

   (UNSPEC_SQRR		50)
   (UNSPEC_SQRA		51)
   (UNSPEC_MULRAS	52)
   (UNSPEC_MULURAS	53)
   (UNSPEC_LIM		54)

   (UNSPEC_FIX_NOTRUNC	60)

   (UNSPEC_ADDRESS_FIRST	100)
  ]
)

(define_constants
  [(UNSPECV_BLOCKAGE		0)
   (UNSPECV_COMPARE_AND_SWAP	1)
   (UNSPECV_SYNC_NEW_OP		2)
  ]
)

;; Registers by name.
(define_constants
  [(LINK_REG			 9)
   (MAC_REG			32)
   (CC_FLAG			33)
  ]
)

;; Processor type to schedule for.
(define_attr "cpu" "none,ba22,ba25"
(const (symbol_ref "ba_schedule")))

(define_attr "type"
  "lsjma,unknown,mload,mstore,load,store,move,extend,logic,add,mul,div,smul,shift,compare,branch,cmpbranch,jump,fp,entri,reti,ba2branch,mac"
  (const_string "unknown"))

;; Number of instructions
(define_attr "length" "" (const_int 1))

;; Delay slot definition

;; (define_delay (eq_attr "type" "branch,jump")
;;                [(and (eq_attr "type" "!branch,jump,reti,mac,smul")
;; 		     (eq_attr "length" "1")) (nil) (nil)])

;; (define_function_unit NAME MULTIPLICITY SIMULTANEITY
;;                       TEST READY-DELAY ISSUE-DELAY [CONFLICT-LIST])
;; MULTIPLICITY - Number of functional units of this type
;; SIMULTANEITY - Zero for pipelined functional unit
;; READY-DELAY - Number of cycles before result is available
;; ISSUE-DELAY - Number of cycles before unit can accept new instruction
;;
;;(define_function_unit "bit_unit" 1 0 (eq_attr "type" "shift") 3 1)
;;(define_function_unit "lsu" 1 0 (eq_attr "type" "load") 3 3)
;;(define_function_unit "lsu" 1 0 (eq_attr "type" "store") 2 1)
;;(define_function_unit "alu" 1 0 (eq_attr "type" "add,logic,extend,move,compare") 2 1)
;;(define_function_unit "mul_unit" 1 0 (eq_attr "type" "mul") 16 16)

;; Scheduling descriptions

(include "ba22-sched.md")
(include "ba25-sched.md")

;; Operand and operator predicates

(include "predicates.md")
(include "constraints.md")


;; Called after register allocation to add any instructions needed for the
;; prologue.  Using a prologue insn is favored compared to putting all of the
;; instructions in output_function_prologue(), since it allows the scheduler
;; to intermix instructions with the saves of the caller saved registers.  In
;; some cases, it might be necessary to emit a barrier instruction as the last
;; insn to prevent such scheduling.

(define_expand "prologue"
  [(const_int 0)]
  ""
{
  ba_expand_prologue ();
  DONE;
})

;; Called after register allocation to add any instructions needed for the
;; epilogue.  Using an epilogue insn is favored compared to putting all of the
;; instructions in output_function_epilogue(), since it allows the scheduler
;; to intermix instructions with the restores of the caller saved registers.
;; In some cases, it might be necessary to emit a barrier instruction as the
;; first insn to prevent such scheduling.
(define_expand "epilogue"
  [(const_int 0)]
  ""
{
  ba_expand_epilogue (false);
  DONE;
})

(define_expand "sibcall_epilogue"
  [(const_int 0)]
  ""
{
  ba_expand_epilogue (true);
  DONE;
})

;; UNSPEC_VOLATILE is considered to use and clobber all hard registers and
;; all of memory.  This blocks insns from being moved across this point.

(define_insn "blockage"
  [(unspec_volatile [(const_int 0)] UNSPECV_BLOCKAGE)]
  ""
  ""
  [(set_attr "length" "0")])

;;
;; movQI
;;

(define_expand "movqi"
  [(set (match_operand:QI 0 "")
	(match_operand:QI 1 ""))]
  ""
{
  if (ba_legitimize_move (QImode, operands[0], operands[1]))
    DONE;
})

(define_insn "*movqi_internal"
  [(set (match_operand:QI 0 "nonimmediate_operand" "=m,r,r,r,r,r")
	(match_operand:QI 1 "move_operand"	   "Or,r,P,J,N,m"))]
  "register_operand (operands[0], QImode)
   || reg_or_0_operand (operands[1], QImode)"
  "@
   b%w0.sb    \t%0,%z1\t   # movqi store
   b.mov   \t%0,%1\t    # movqi
   b.movi  \t%0,%1\t    # movqi imm P
   b.ori   \t%0,r0,%1\t # movqi imm J
   b.addi  \t%0,r0,%1\t # movqi imm N
   b%w1.lbz   \t%0,%1\t    # movqi load"
  [(set_attr "type" "store,move,move,logic,add,load")])

;;
;; movHI
;;

(define_expand "movhi"
  [(set (match_operand:HI 0 "")
	(match_operand:HI 1 ""))]
  ""
{
  if (ba_legitimize_move (HImode, operands[0], operands[1]))
    DONE;
})

(define_insn "*movhi_internal_ba2"
  [(set (match_operand:HI 0 "nonimmediate_operand" "=m,r,r,r,r,r,r,r")
	(match_operand:HI 1 "move_operand"	   "Or,r,P,J,N,I,i,m"))]
  "register_operand (operands[0], HImode)
   || reg_or_0_operand (operands[1], HImode)"
  "@
   b%w0.sh    \t%0,%z1\t   # movhi store
   b.mov   \t%0,%1\t    # movhi
   b.movi  \t%0,%1\t    # movhi imm P
   b.ori   \t%0,r0,%1\t # movhi imm J
   b.addi  \t%0,r0,%1\t # movhi imm N
   b.addi  \t%0,r0,%1\t # movhi imm I
   b.ori   \t%0,r0,%1\t # movhi imm i
   b%w1.lhz   \t%0,%1\t    # movhi load"
  [(set_attr "type" "store,move,move,logic,add,add,logic,load")])

;;
;; movSI
;;

(define_expand "movsi"
  [(set (match_operand:SI 0 "")
	(match_operand:SI 1 ""))]
  ""
{
  if (ba_legitimize_move (SImode, operands[0], operands[1]))
    DONE;
})

(define_insn "*movsi_lo_sum"
  [(set (match_operand:SI 0 "register_operand" "=r")
	(lo_sum:SI (match_operand:SI 1 "register_operand" "r")
                   (match_operand:SI 2 "immediate_operand" "i")))]
  ""
  "b.addi   \t%0,%1,%R2\t # move imm low"
 [(set_attr "type" "logic")
   (set_attr "length" "1")])

(define_insn "*movsi_gottls_off"
  [(set (match_operand:SI 0 "register_operand" "=r")
        (plus:SI (match_operand:SI 1 "register_operand" "r")
                 (match_operand:SI 2 "gottls_operand" "")))]
  ""
  "b.addi   \t%0,%1,%R2\t # move imm gottls off"
 [(set_attr "type" "logic")
   (set_attr "length" "1")])

(define_split
  [(match_operand 0 "small_data_pattern")]
  "reload_completed"
  [(match_dup 0)]
  { operands[0] = ba_rewrite_small_data (operands[0]); })

(define_insn "*movsi_internal"
  [(set (match_operand:SI 0 "nonimmediate_operand" "=m,r,r,r,r,r,r,r")
	(match_operand:SI 1 "move_operand"	   "Or,r,P,J,N,I,i,m"))]
  "register_operand (operands[0], SImode)
   || reg_or_0_operand (operands[1], SImode)"
  "@
   b%w0.sw    \t%0,%z1\t   # movsi store
   b.mov  \t%0,%1\t     # movsi
   b.movi \t%0,%1\t     # movsi imm P
   b.ori  \t%0,r0,%1\t  # movsi imm J
   b.addi \t%0,r0,%1\t  # movsi imm N
   b.addi \t%0,r0,%1\t  # movsi imm I
   b.ori  \t%0,r0,%1\t  # movsi imm i
   b%w1.lwz   \t%0,%1\t    # movsi load"
  [(set_attr "type" "store,move,move,logic,add,add,logic,load")])

;;
;; movDI
;;

(define_expand "movdi"
  [(set (match_operand:DI 0 "")
	(match_operand:DI 1 ""))]
  ""
{
  if (ba_legitimize_move (DImode, operands[0], operands[1]))
    DONE;
})

(define_insn_and_split "*movdi_internal"
  [(set (match_operand:DI 0 "nonimmediate_operand" "=m,r,r,r")
	(match_operand:DI 1 "move_operand"	   "Or,r,i,m"))]
  "register_operand (operands[0], DImode)
   || reg_or_0_operand (operands[1], DImode)"
  "#"
  "&& reload_completed"
  [(const_int 0)]
{
  ba_split_64bit_move (operands[0], operands[1]);
  DONE;
})

;;
;; movSF
;;

(define_expand "movsf"
  [(set (match_operand:SF 0 "")
	(match_operand:SF 1 ""))]
  ""
{
  if (ba_legitimize_move (SFmode, operands[0], operands[1]))
    DONE;
})

(define_insn_and_split "*movsf_internal"
  [(set (match_operand:SF 0 "nonimmediate_operand" "=m,r ,r,r")
	(match_operand:SF 1 "move_operand"	   "Gr,Gr,F,m"))]
  "register_operand (operands[0], SFmode)
   || reg_or_0_operand (operands[1], SFmode)"
  "#"
  "&& reload_completed"
  [(const_int 0)]
{
  rtx dest = ba_subword (SImode, operands[0], 0);
  rtx src = ba_subword (SImode, operands[1], 0);

  emit_move_insn (dest, src);
  DONE;
})

;;
;; movDF
;;

(define_expand "movdf"
  [(set (match_operand:DF 0 "")
	(match_operand:DF 1 ""))]
  ""
{
  if (ba_legitimize_move (DFmode, operands[0], operands[1]))
    DONE;
})

(define_insn_and_split "*movdf_internal"
  [(set (match_operand:DF 0 "nonimmediate_operand" "=m,r ,r,r")
	(match_operand:DF 1 "move_operand"	   "Gr,Gr,F,m"))]
  "register_operand (operands[0], DFmode)
   || reg_or_0_operand (operands[1], DFmode)"
  "#"
  "&& reload_completed"
  [(const_int 0)]
{
  ba_split_64bit_move (operands[0], operands[1]);
  DONE;
})

;;
;; Bit field extract/insert patterns for unaligned load/stores
;;

(define_expand "extv"
  [(set (match_operand 0 "register_operand")
	(sign_extract (match_operand:QI 1 "memory_operand")
		      (match_operand 2 "immediate_operand")
		      (match_operand 3 "immediate_operand")))]
  "TARGET_UNAL"
{
  if (ba_expand_unaligned_load (operands[0], operands[1],
				  INTVAL (operands[2]),
				  INTVAL (operands[3])))
    DONE;
  else
    FAIL;
})

(define_expand "extzv"
  [(set (match_operand 0 "register_operand")
	(zero_extract (match_operand:QI 1 "memory_operand")
		      (match_operand 2 "immediate_operand")
		      (match_operand 3 "immediate_operand")))]
  "TARGET_UNAL"
{
  if (ba_expand_unaligned_load (operands[0], operands[1],
				  INTVAL (operands[2]),
				  INTVAL (operands[3])))
    DONE;
  else
    FAIL;
})

(define_insn "extv_internal"
  [(set (match_operand:SI 0 "register_operand" "=r")
	(unspec:SI [(mem:SI (match_operand:SI 1 "register_operand" "r"))
		    (match_operand:SI 2 "immediate_operand" "")
		    (match_operand:SI 3 "immediate_operand" "")]
		   UNSPEC_LOAD))]
  "TARGET_UNAL"
  "b.mlb   \t%0,%2(%1),%3\t  # unaligned load" 
  [(set_attr "length" "2")])

(define_expand "insv"
  [(set (zero_extract (match_operand:QI 0 "memory_operand")
		      (match_operand 1 "immediate_operand")
		      (match_operand 2 "immediate_operand"))
	(match_operand 3 "reg_or_0_operand"))]
  "TARGET_UNAL"
{
  if (ba_expand_unaligned_store (operands[0], operands[3],
				   INTVAL (operands[1]),
				   INTVAL (operands[2])))
    DONE;
  else 
    FAIL;
})

(define_insn "insv_internal"
  [(set (mem:SI (match_operand:SI 1 "register_operand" "r"))
	(unspec:SI [(match_operand:SI 0 "reg_or_0_operand" "Or")
		    (match_operand:SI 2 "immediate_operand" "")
		    (match_operand:SI 3 "immediate_operand" "")]
		   UNSPEC_STORE))]
  "TARGET_UNAL"
  "b.msb   \t%2(%1),%z0,%3\t  # unaligned store" 
  [(set_attr "length" "2")])


;;
;; Load-multiple insns
;;

(define_insn "*ldmsi"
  [(match_parallel 0 "load_multiple_operation"
    [(set (match_operand:SI 2 "register_operand" "=r")
          (mem:SI (match_operand:SI 1 "register_operand" "r")))])]
  "reload_completed && TARGET_MULTI
   && (XVECLEN (operands[0], 0) == 2
       || XVECLEN (operands[0], 0) == 3
       || XVECLEN (operands[0], 0) == 4
       || XVECLEN (operands[0], 0) == 8)"
  "*
{
  int index;

  switch (XVECLEN (operands[0], 0))
    {
     case 2: index = 0; break;
     case 3: index = 1; break;
     case 4: index = 2; break;
     case 8: index = 3; break;
     default:
       gcc_unreachable();
     }

  operands[3] = GEN_INT (index);

  output_asm_insn(\"b.mlwz  \t%2,0(%1),%3\", operands);
  return \"\";
}"
  [(set_attr "length" "2")
   (set_attr "type" "mload")])

;;
;; Store-multiple insns
;;

(define_insn "*stmsi"
  [(match_parallel 0 "store_multiple_operation"
    [(set (mem:SI (match_operand:SI 1 "register_operand" "r"))
	  (match_operand:SI 2 "register_operand" "r"))])]
  "reload_completed && TARGET_MULTI
   && (XVECLEN (operands[0], 0) == 2
       || XVECLEN (operands[0], 0) == 3
       || XVECLEN (operands[0], 0) == 4
       || XVECLEN (operands[0], 0) == 8)"
  "*
{
  int index;

  switch (XVECLEN (operands[0], 0))
    {
     case 2: index = 0; break;
     case 3: index = 1; break;
     case 4: index = 2; break;
     case 8: index = 3; break;
     default:
       gcc_unreachable();
     }

  operands[3] = GEN_INT (index);

  output_asm_insn(\"b.msw   \t0(%1),%2,%3\", operands);
  return \"\";
}"
  [(set_attr "length" "2")
   (set_attr "type" "mstore")])

; Peepholes to spot possible load- and store-multiples, if the ordering is
; reversed, check that the memory references aren't volatile.

(define_peephole
  [(set (match_operand:SI 0 "register_operand" "=r")
        (match_operand:SI 8 "memory_operand" "m"))
   (set (match_operand:SI 1 "register_operand" "=r")
        (match_operand:SI 9 "memory_operand" "m"))
   (set (match_operand:SI 2 "register_operand" "=r")
        (match_operand:SI 10 "memory_operand" "m"))
   (set (match_operand:SI 3 "register_operand" "=r")
        (match_operand:SI 11 "memory_operand" "m"))
   (set (match_operand:SI 4 "register_operand" "=r")
        (match_operand:SI 12 "memory_operand" "m"))
   (set (match_operand:SI 5 "register_operand" "=r")
        (match_operand:SI 13 "memory_operand" "m"))
   (set (match_operand:SI 6 "register_operand" "=r")
        (match_operand:SI 14 "memory_operand" "m"))
   (set (match_operand:SI 7 "register_operand" "=r")
        (match_operand:SI 15 "memory_operand" "m"))]
  "TARGET_MULTI
   && load_multiple_sequence (operands, 8, NULL, NULL, NULL)"
  "* return emit_ldm_seq (operands, 8);"
  [(set_attr "length" "2")])

(define_peephole
  [(set (match_operand:SI 0 "register_operand" "=r")
        (match_operand:SI 4 "memory_operand" "m"))
   (set (match_operand:SI 1 "register_operand" "=r")
        (match_operand:SI 5 "memory_operand" "m"))
   (set (match_operand:SI 2 "register_operand" "=r")
        (match_operand:SI 6 "memory_operand" "m"))
   (set (match_operand:SI 3 "register_operand" "=r")
        (match_operand:SI 7 "memory_operand" "m"))]
  "TARGET_MULTI
   && load_multiple_sequence (operands, 4, NULL, NULL, NULL)"
  "* return emit_ldm_seq (operands, 4);"
  [(set_attr "length" "2")])

(define_peephole
  [(set (match_operand:SI 0 "register_operand" "=r")
        (match_operand:SI 3 "memory_operand" "m"))
   (set (match_operand:SI 1 "register_operand" "=r")
        (match_operand:SI 4 "memory_operand" "m"))
   (set (match_operand:SI 2 "register_operand" "=r")
        (match_operand:SI 5 "memory_operand" "m"))]
  "TARGET_MULTI
   && load_multiple_sequence (operands, 3, NULL, NULL, NULL)"
  "* return emit_ldm_seq (operands, 3);"
  [(set_attr "length" "2")])

(define_peephole
  [(set (match_operand:SI 0 "register_operand" "=r")
        (match_operand:SI 2 "memory_operand" "m"))
   (set (match_operand:SI 1 "register_operand" "=r")
        (match_operand:SI 3 "memory_operand" "m"))]
  "TARGET_MULTI
   && load_multiple_sequence (operands, 2, NULL, NULL, NULL)"
  "* return emit_ldm_seq (operands, 2);"
  [(set_attr "length" "2")])

(define_peephole
  [(set (match_operand:SI 8 "memory_operand" "=m")
        (match_operand:SI 0 "register_operand" "r"))
   (set (match_operand:SI 9 "memory_operand" "=m")
        (match_operand:SI 1 "register_operand" "r"))
   (set (match_operand:SI 10 "memory_operand" "=m")
        (match_operand:SI 2 "register_operand" "r"))
   (set (match_operand:SI 11 "memory_operand" "=m")
        (match_operand:SI 3 "register_operand" "r"))
   (set (match_operand:SI 12 "memory_operand" "=m")
        (match_operand:SI 4 "register_operand" "r"))
   (set (match_operand:SI 13 "memory_operand" "=m")
        (match_operand:SI 5 "register_operand" "r"))
   (set (match_operand:SI 14 "memory_operand" "=m")
        (match_operand:SI 6 "register_operand" "r"))
   (set (match_operand:SI 15 "memory_operand" "=m")
        (match_operand:SI 7 "register_operand" "r"))]
  "TARGET_MULTI
   && store_multiple_sequence (operands, 8, NULL, NULL, NULL)"
  "* return emit_stm_seq (operands, 8);"
  [(set_attr "length" "2")])

(define_peephole
  [(set (match_operand:SI 4 "memory_operand" "=m")
        (match_operand:SI 0 "register_operand" "r"))
   (set (match_operand:SI 5 "memory_operand" "=m")
        (match_operand:SI 1 "register_operand" "r"))
   (set (match_operand:SI 6 "memory_operand" "=m")
        (match_operand:SI 2 "register_operand" "r"))
   (set (match_operand:SI 7 "memory_operand" "=m")
        (match_operand:SI 3 "register_operand" "r"))]
  "TARGET_MULTI
   && store_multiple_sequence (operands, 4, NULL, NULL, NULL)"
  "* return emit_stm_seq (operands, 4);"
  [(set_attr "length" "2")])

(define_peephole
  [(set (match_operand:SI 3 "memory_operand" "=m")
        (match_operand:SI 0 "register_operand" "r"))
   (set (match_operand:SI 4 "memory_operand" "=m")
        (match_operand:SI 1 "register_operand" "r"))
   (set (match_operand:SI 5 "memory_operand" "=m")
        (match_operand:SI 2 "register_operand" "r"))]
  "TARGET_MULTI
   && store_multiple_sequence (operands, 3, NULL, NULL, NULL)"
  "* return emit_stm_seq (operands, 3);"
  [(set_attr "length" "2")])

(define_peephole
  [(set (match_operand:SI 2 "memory_operand" "=m")
        (match_operand:SI 0 "register_operand" "r"))
   (set (match_operand:SI 3 "memory_operand" "=m")
        (match_operand:SI 1 "register_operand" "r"))]
  "TARGET_MULTI
   && store_multiple_sequence (operands, 2, NULL, NULL, NULL)"
  "* return emit_stm_seq (operands, 2);"
  [(set_attr "length" "2")])

;;
;; Conditional add
;; 

(define_expand "addsicc"
  [(match_operand:SI 0 "register_operand" "")
   (match_operand 1 "cmp_operator" "")
   (match_operand:SI 2 "register_operand" "")
   (match_operand:SI 3 "arith_operand" "")]
  "TARGET_CADD"
  "if (ba_expand_addcc (operands)) DONE; else FAIL;")

(define_insn "cadd"
  [(set (match_operand:SI 0 "register_operand" "=r,r")
	(if_then_else:SI
	 (match_operator 1 "equality_operator"
			 [(match_operand 4 "cc_reg_operand" "")
			  (const_int 0)])
	 (match_operand:SI 2 "register_operand" "r,r")
	 (plus:SI (match_dup 2)
		  (match_operand:SI 3 "arith_operand" "r,n"))))]
  "TARGET_CADD"
  "* return output_cadd (operands);")

;;
;; Conditional move
;;

;; All integer modes
(define_mode_iterator MODEI [QI HI SI])

(define_expand "mov<mode>cc"
   [(set (match_operand:MODEI 0 "register_operand" "")
	 (if_then_else:MODEI (match_operand 1 "cmp_operator" "")
			     (match_operand:MODEI 2 "register_operand" "")
			     (match_operand:MODEI 3 "register_operand" "")))]
  "TARGET_CMOV"
  "if (ba_expand_cmove (operands)) DONE; else FAIL;")

;; We use the BASE_REGS for the cmov input operands because, if rA is
;; 0, the value of 0 is placed in rD upon truth.  Similarly for rB
;; because we may switch the operands and rB may end up being rA.

(define_insn "cmov_<mode>"
  [(set (match_operand:MODEI 0 "register_operand" "=r")
	(if_then_else:MODEI
	 (match_operator 1 "equality_operator"
			 [(match_operand 4 "cc_reg_operand" "")
			  (const_int 0)])
	 (match_operand:MODEI 2 "reg_or_0_operand" "Or")
	 (match_operand:MODEI 3 "reg_or_0_operand" "Or")))]
  "TARGET_CMOV"
  "* return output_cmov (operands);"
  [(set_attr "type" "logic")])

;;
;;  ....................
;;
;;	COMPARISONS
;;
;;  ....................

;; Compare and branch instructions.


(define_expand "cbranchsi4"
  [(set (pc)
	(if_then_else (match_operator 0 "cmp_operator"
		       [(match_operand:SI 1 "register_operand")
		        (match_operand:SI 2 "arith_operand")])
		      (label_ref (match_operand 3 ""))
		      (pc)))]
  ""
{
  ba_compare_op0 = operands[1];
  ba_compare_op1 = operands[2];
  ba_expand_branch (GET_CODE (operands[0]), operands[3]);
  DONE;
})

(define_expand "cbranchsf4"
  [(set (pc)
	(if_then_else (match_operator 0 "float_cmp_operator"
		       [(match_operand:SF 1 "register_operand" "")
			(match_operand:SF 2 "register_operand" "")])
		      (label_ref (match_operand 3 ""))
		      (pc)))]
  "TARGET_HARD_FLOAT"
{
  ba_compare_op0 = operands[1];
  ba_compare_op1 = operands[2];
  ba_expand_branch (GET_CODE (operands[0]), operands[3]);
  DONE;
})

;; Conditional branch instructions

(define_insn "*b_cmp"
  [(set (pc)
	(if_then_else
	 (match_operator 1 "cmp_operator"
			 [(match_operand:SI 2 "register_operand" "r,r")
			  (match_operand:SI 3 "arith_operand" "r,P")])
	 (label_ref (match_operand 0 "" ""))
	 (pc)))]
  ""
  "@
   b.b%C1   \t%2,%3,%l0
   b.b%C1i  \t%2,%3,%l0"
  [(set_attr "type" "cmpbranch")])

(define_insn "*b_cmp_inverted"
  [(set (pc)
	(if_then_else
	 (match_operator 1 "cmp_operator"
			 [(match_operand:SI 2 "register_operand" "r,r")
			  (match_operand:SI 3 "arith_operand" "r,P")])
	 (pc)
	 (label_ref (match_operand 0 "" ""))))]
  ""
  "@
   b.b%N1   \t%2,%3,%l0
   b.b%N1i  \t%2,%3,%l0"
  [(set_attr "type" "cmpbranch")])

;; Conditional branch instructions (float)

(define_insn "*b_cmpf"
  [(set (pc)
	(if_then_else
	 (match_operator 1 "float_cmp_operator"
			 [(match_operand:SF 2 "register_operand" "r")
			  (match_operand:SF 3 "register_operand" "r")])
	 (label_ref (match_operand 0 "" ""))
	 (pc)))]
  "TARGET_HARD_FLOAT"
  "f.b%D1.s  \t%2,%3,%l0"
  [(set_attr "type" "fp")])
  
(define_insn "*b_cmpf_inverted"
  [(set (pc)
	(if_then_else
	 (match_operator 1 "equality_operator"
			 [(match_operand:SF 2 "register_operand" "r")
			  (match_operand:SF 3 "register_operand" "r")])
	 (pc)
	 (label_ref (match_operand 0 "" ""))))]
  "TARGET_HARD_FLOAT"
  "f.b%M1.s  \t%2,%3,%l0"
  [(set_attr "type" "fp")])

;; Set flag from compare instruction

(define_insn "*setf_cmp"
  [(set (reg:CC CC_FLAG)
	(match_operator:CC 0 "cmp_operator"
			[(match_operand:SI 1 "register_operand" "r,r")
			 (match_operand:SI 2 "arith_operand" "r,n")]))]
  ""
  "@
   b.sf%C0   \t%1,%2
   b.sf%C0i  \t%1,%2"
  [(set_attr "type" "compare")])

;; Branch flag instruction

(define_insn "*bf"
  [(set (pc)
	(if_then_else
	 (match_operator 1 "equality_operator"
			 [(match_operand 2 "cc_reg_operand" "")
			  (const_int 0)])
	 (label_ref (match_operand 0 "" ""))
	 (pc)))]
  ""
  "* return output_bf (operands);"
  [(set_attr "type" "ba2branch")
   (set_attr "length" "1")])

;;
;; Setting a register from a comparison
;;

(define_expand "cstoresi4"
  [(set (match_operand:SI 0 "register_operand")
	(match_operator:SI 1 "cmp_operator"
	 [(match_operand:SI 2 "register_operand")
	  (match_operand:SI 3 "arith_operand")]))]
  "TARGET_SETCC"
{
  ba_compare_op0 = operands[2];
  ba_compare_op1 = operands[3];
  ba_expand_setcc (GET_CODE (operands[1]), operands[0]);
  DONE;
})

(define_insn "*set_cmp"
  [(set (match_operand:SI 0 "register_operand" "=r,r")
	(match_operator:SI 1 "cmp_operator"
			[(match_operand:SI 2 "register_operand" "r,r")
			 (match_operand:SI 3 "arith_operand" "r,I")]))]
  "TARGET_SETCC"
  "@
   b.s%C1    \t%0,%2,%3
   b.s%C1i   \t%0,%2,%3"
  [(set_attr "type" "compare")
   (set_attr "length" "1")])

(define_insn "*set_cmp_inverted"
  [(set (match_operand:SI 0 "register_operand" "=r,r")
	(match_operator:SI 1 "cmp_operator"
			[(match_operand:SI 2 "arith_operand" "r,I")
			 (match_operand:SI 3 "register_operand" "r,r")]))]
  "TARGET_SETCC"
  "@
   b.s%N1  \t%0,%3,%2
   b.s%N1i \t%0,%3,%2"
  [(set_attr "type" "compare")
   (set_attr "length" "1")])

;; Store flag instruction

(define_insn "*setf"
  [(set (match_operand:SI 0 "register_operand" "=r")
	(match_operator:SI 1 "equality_operator"
			 [(match_operand 2 "cc_reg_operand" "")
			  (const_int 0)]))]
  "TARGET_SETCC"
  "* return output_setf (operands);"
  [(set_attr "type" "move")
   (set_attr "length" "1")])

;;
;;
;;
;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;
;;
;;

(define_mode_iterator EXTMODE [QI HI])
(define_mode_iterator EXTMODEDI [QI HI SI])
(define_mode_attr extsuffix [(QI "b") (HI "h")])

;;
;; sign_extend<m><n>2
;;

(define_insn "extend<mode>si2"
  [(set (match_operand:SI 0 "register_operand" "=r")
	(sign_extend:SI
	 (match_operand:EXTMODE 1 "register_operand" "r")))]
  ""
  "b.ext<extsuffix>s \t%0,%1"
  [(set_attr "length" "1")
   (set_attr "type" "extend")])

;;
;; zero_extend<m><n>2
;;

;; XXX: you can zero extend into memory!  serial_out() in linux exhibits this
;; behaviour

(define_insn "zero_extend<mode>si2"
  [(set (match_operand:SI 0 "register_operand" "=r,r")
	(zero_extend:SI
	 (match_operand:EXTMODE 1 "nonimmediate_operand" "r,m")))]
  ""
  "@
   b.ext<extsuffix>z \t%0,%1
   b%w1.l<extsuffix>z   \t%0,%1"
  [(set_attr "length" "1,1")
   (set_attr "type" "extend,load")])

;;
;; Shift/rotate operations
;;

(define_insn "ashlsi3"
  [(set (match_operand:SI 0 "register_operand" "=r,r")
        (ashift:SI (match_operand:SI 1 "register_operand" "r,r")
                   (match_operand:SI 2 "arith_operand" "r,L")))]
  ""
  "@
   b.sll   \t%0,%1,%2
   b.slli  \t%0,%1,%2"
  [(set_attr "type" "shift,shift")
   (set_attr "length" "1,1")])

(define_insn "ashrsi3"
  [(set (match_operand:SI 0 "register_operand" "=r,r")
        (ashiftrt:SI (match_operand:SI 1 "register_operand" "r,r")
                   (match_operand:SI 2 "arith_operand" "r,L")))]
  ""
  "@
   b.sra   \t%0,%1,%2
   b.srai  \t%0,%1,%2"
  [(set_attr "type" "shift,shift")
   (set_attr "length" "1,1")])

(define_insn "lshrsi3"
  [(set (match_operand:SI 0 "register_operand" "=r,r")
        (lshiftrt:SI (match_operand:SI 1 "register_operand" "r,r")
                     (match_operand:SI 2 "arith_operand" "r,L")))]
  ""
  "@
   b.srl   \t%0,%1,%2
   b.srli  \t%0,%1,%2"
  [(set_attr "type" "shift,shift")
   (set_attr "length" "1,1")])

(define_insn "rotrsi3"
  [(set (match_operand:SI 0 "register_operand" "=r,r")
        (rotatert:SI (match_operand:SI 1 "register_operand" "r,r")
                   (match_operand:SI 2 "arith_operand" "r,L")))]
  "TARGET_ROR"
  "@
   b.ror   \t%0,%1,%2
   b.rori  \t%0,%1,%2"
  [(set_attr "type" "shift,shift")
   (set_attr "length" "1,1")])

;;
;; Logical bitwise operations
;;

(define_insn "and<mode>3"
  [(set (match_operand:MODEI 0 "register_operand" "=r,r,r")
	(and:MODEI (match_operand:MODEI 1 "register_operand" "%r,r,r")
		   (match_operand:MODEI 2 "arith_operand" "r,N,n")))]
  ""
  "@
   b.and   \t%0,%1,%2
   b.andi  \t%0,%1,%2
   b.andi  \t%0,%1,%2"
  [(set_attr "type" "logic,logic,logic")
   (set_attr "length" "1,1,2")])

(define_insn "ior<mode>3"
  [(set (match_operand:MODEI 0 "register_operand" "=r,r,r")
	(ior:MODEI (match_operand:MODEI 1 "register_operand" "%r,r,r")
		   (match_operand:MODEI 2 "arith_operand" "r,J,n")))]
  ""
  "@
   b.or    \t%0,%1,%2
   b.ori   \t%0,%1,%2
   b.ori   \t%0,%1,%2"
  [(set_attr "type" "logic,logic,logic")
   (set_attr "length" "1,1,2")])

(define_insn "xor<mode>3"
  [(set (match_operand:MODEI 0 "register_operand" "=r")
	(xor:MODEI (match_operand:MODEI 1 "register_operand" "%r")
		   (match_operand:MODEI 2 "register_operand" "r")))]
  ""
  "b.xor   \t%0,%1,%2"
  [(set_attr "type" "logic")
   (set_attr "length" "1")])

(define_insn "one_cmpl<mode>2"
  [(set (match_operand:MODEI 0 "register_operand" "=r")
	(not:MODEI (match_operand:MODEI 1 "register_operand" "r")))]
  ""
  "b.nand  \t%0,%1,%1"
  [(set_attr "type" "logic")
   (set_attr "length" "1")])

(define_insn "*nand<mode>3"
 [(set (match_operand:MODEI 0 "register_operand" "=r")
        (not:MODEI
	  (and:MODEI (match_operand:MODEI 1 "register_operand" "r")
                     (match_operand:MODEI 2 "register_operand" "r"))))]
  ""
  "b.nand  \t%0,%1,%2"
  [(set_attr "type" "logic")
   (set_attr "length" "1")])

;;
;; Arithmetic operations 
;;

;; Forcing input operand in the same register as output operand is
;; needed to avoid writting to partially overlapped input register.

(define_insn "negdi2"
  [(set (match_operand:DI 0 "register_operand" "=r,r")
	(neg:DI (match_operand:DI 1 "arith_operand" "0,I")))]
  "TARGET_SUBB && TARGET_CARRY"
  "* return ba_output_neg_double (operands);"
  [(set_attr "type" "add,add")
   (set_attr "length" "2,2")])

(define_insn "negsi2"
  [(set (match_operand:SI 0 "register_operand" "=r,r,r,r")
	(neg:SI (match_operand:SI 1 "arith_operand" "r,N,I,n")))]
  ""
  "@
   b.sub    \t%0,r0,%1
   b.addi   \t%0,r0,%n1
   b.addi   \t%0,r0,%n1
   b.addi   \t%0,r0,%n1"
  [(set_attr "type" "add,add,add,add")
   (set_attr "length" "1,1,1,2")])

;; Forcing input operand in the same register as output operand is
;; needed to avoid writting to partially overlapped input register.

(define_insn "adddi3"
  [(set (match_operand:DI 0 "register_operand" "=r,r")
	(plus:DI (match_operand:DI 1 "register_operand" "%0,0")
		 (match_operand:DI 2 "arith_operand" "r,I")))]
  "TARGET_CARRY"
  "* return ba_output_add_double (operands);"
  [(set_attr "type" "add,add")
   (set_attr "length" "2,2")])

(define_insn "addsi3"
  [(set (match_operand:SI 0 "register_operand" "=r,r,r,r,r,r,r")
	(plus:SI (match_operand:SI 1 "register_operand" "%0,0,r,r,r,r,r")
		 (match_operand:SI 2 "addsi_operand" "P,r,r,O,N,I,R")))]
  ""
  "@
   b.addi  \t%0,%1,%2
   b.add   \t%0,%1,%2
   b.add   \t%0,%1,%2
   b.mov   \t%0,%1
   b.addi  \t%0,%1,%2
   b.addi  \t%0,%1,%2
   b.addi  \t%0,%1,%2"
  [(set_attr "type" "add,add,add,move,add,add,add")
   (set_attr "length" "1,1,1,1,1,1,2")])

;; In some cases (involving subregs) it is possible to simplify
;; three-operand addition into two operand after reload by
;; swapping its commutative operands.

(define_split
  [(set (match_operand:SI 0 "register_operand" "")
	(plus:SI (match_operand:SI 1 "register_operand" "")
		 (match_operand:SI 2 "register_operand" "")))]
  "reload_completed
   && REGNO (operands[2]) == REGNO (operands[0])"
  [(set (match_dup 0)
	(plus:SI (match_dup 2)
		 (match_dup 1)))]
  "")

;; Forcing input operand in the same register as output operand is
;; needed to avoid writting to partially overlapped input register.

(define_insn "subdi3"
  [(set (match_operand:DI 0 "register_operand" "=r,r")
	(minus:DI (match_operand:DI 1 "register_operand" "0,0")
		  (match_operand:DI 2 "arith_operand" "r,I")))]
  "TARGET_SUBB && TARGET_CARRY"
  "* return ba_output_sub_double (operands);"
  [(set_attr "type" "add,add")
   (set_attr "length" "2,2")])

(define_insn "subsi3"
  [(set (match_operand:SI 0 "register_operand" "=r,r,r,r")
	(minus:SI (match_operand:SI 1 "register_operand" "r,r,r,r")
		  (match_operand:SI 2 "arith_operand" "r,N,I,n")))]
  ""
  "@
   b.sub   \t%0,%1,%2
   b.addi  \t%0,%1,%n2
   b.addi  \t%0,%1,%n2
   b.addi  \t%0,%1,%n2"
  [(set_attr "type" "add,add,add,add")
   (set_attr "length" "1,1,1,2")])

;;
;; mul and div
;;

(define_insn "mulsi3"
  [(set (match_operand:SI 0 "register_operand" "=r")
        (mult:SI (match_operand:SI 1 "register_operand" "%r")
                 (match_operand:SI 2 "register_operand" "r")))]
  "TARGET_HARD_MUL"
  "b.mul   \t%0,%1,%2"
  [(set_attr "type" "mul")
   (set_attr "length" "1")])

(define_insn_and_split "mulsidi3"
  [(set (match_operand:DI 0 "register_operand" "=&r")
	(mult:DI
	 (sign_extend:DI (match_operand:SI 1 "register_operand" "%r"))
	 (sign_extend:DI (match_operand:SI 2 "register_operand" "r"))))]
  "TARGET_HARD_MUL && TARGET_MULH"
  "#"
  "&& reload_completed"
  [(const_int 0)]
{
  rtx hi, lo;

  hi = gen_highpart (SImode, operands[0]);
  lo = gen_lowpart (SImode, operands[0]);

  emit_insn (gen_smulsi3_highpart (hi, operands[1], operands[2]));
  emit_insn (gen_mulsi3 (lo, operands[1], operands[2]));
  DONE;
})

(define_insn "smulsi3_highpart"
  [(set (match_operand:SI 0 "register_operand" "=r")
	(truncate:SI
	 (lshiftrt:DI
	  (mult:DI
	   (sign_extend:DI (match_operand:SI 1 "register_operand" "%r"))
	   (sign_extend:DI (match_operand:SI 2 "register_operand" "r")))
	  (const_int 32))))]
  "TARGET_HARD_MUL && TARGET_MULH"
  "b.mulh  \t%0,%1,%2"
  [(set_attr "type" "mul")
   (set_attr "length" "1")])

(define_insn_and_split "umulsidi3"
  [(set (match_operand:DI 0 "register_operand" "=&r")
	(mult:DI
	 (zero_extend:DI (match_operand:SI 1 "register_operand" "%r"))
	 (zero_extend:DI (match_operand:SI 2 "register_operand" "r"))))]
  "TARGET_HARD_MUL && TARGET_MULHU"
  "#"
  "&& reload_completed"
  [(const_int 0)]
{
  rtx hi, lo;

  hi = gen_highpart (SImode, operands[0]);
  lo = gen_lowpart (SImode, operands[0]);

  emit_insn (gen_umulsi3_highpart (hi, operands[1], operands[2]));
  emit_insn (gen_mulsi3 (lo, operands[1], operands[2]));
  DONE;
})

(define_insn "umulsi3_highpart"
  [(set (match_operand:SI 0 "register_operand" "=r")
	(truncate:SI
	 (lshiftrt:DI
	  (mult:DI
	   (zero_extend:DI (match_operand:SI 1 "register_operand" "%r"))
	   (zero_extend:DI (match_operand:SI 2 "register_operand" "r")))
	  (const_int 32))))]
  "TARGET_HARD_MUL && TARGET_MULHU"
  "b.mulhu \t%0,%1,%2"
  [(set_attr "type" "mul")
   (set_attr "length" "1")])

(define_insn "divsi3"
  [(set (match_operand:SI 0 "register_operand" "=r")
        (div:SI (match_operand:SI 1 "register_operand" "r")
                 (match_operand:SI 2 "register_operand" "r")))]
  "TARGET_HARD_DIV"
  "b.div   \t%0,%1,%2"
  [(set_attr "type" "div")
   (set_attr "length" "1")])

(define_insn "udivsi3"
  [(set (match_operand:SI 0 "register_operand" "=r")
        (udiv:SI (match_operand:SI 1 "register_operand" "r")
                 (match_operand:SI 2 "register_operand" "r")))]
  "TARGET_HARD_DIV"
  "b.divu  \t%0,%1,%2"
  [(set_attr "type" "div")
   (set_attr "length" "1")])

(define_insn "modsi3"
  [(set (match_operand:SI 0 "register_operand" "=r")
        (mod:SI (match_operand:SI 1 "register_operand" "r")
                (match_operand:SI 2 "register_operand" "r")))]
  "TARGET_HARD_DIV"
  "b.mod  \t%0,%1,%2"
  [(set_attr "type" "div")
   (set_attr "length" "1")])

(define_insn "umodsi3"
  [(set (match_operand:SI 0 "register_operand" "=r")
        (umod:SI (match_operand:SI 1 "register_operand" "r")
                 (match_operand:SI 2 "register_operand" "r")))]
  "TARGET_HARD_DIV"
  "b.modu  \t%0,%1,%2"
  [(set_attr "type" "div")
   (set_attr "length" "1")])

;;
;; Jumps 
;;

;; jump

(define_expand "jump"
  [(set (pc)
	(label_ref (match_operand 0 "" "")))]
  ""
  "")

(define_insn "*jump_ba"
  [(set (pc)
	(label_ref (match_operand 0 "" "")))]
  ""
  "b%+.j    \t%l0"
  [(set_attr "type" "ba2branch")
   (set_attr "length" "1")])

;; indirect jump

(define_expand "indirect_jump"
  [(set (pc)
	(match_operand:SI 0 "register_operand" ""))]
  ""
  "")

(define_insn "*indirect_jump_ba"
  [(set (pc)
	(match_operand:SI 0 "register_operand" "r"))]
  ""
  "b.jr    \t%0"
  [(set_attr "type" "ba2branch")
   (set_attr "length" "1")])

;; table jump

(define_expand "tablejump"
  [(parallel
    [(set (pc)
	  (match_operand:SI 0 "register_operand" ""))
     (use (label_ref (match_operand 1 "" "")))])]
  ""
  "
  if (flag_pic)
    {
/* XXX: -mpici can just bypass the got and load the symbols directly.. */
      rtx reg1 = copy_addr_to_reg (gen_rtx_LABEL_REF (Pmode, operands[1]));
      rtx reg2 = gen_reg_rtx (SImode);

      emit_insn (gen_addsi3 (reg2, operands[0], reg1));
      operands[0] = reg2;
    }
  ")

(define_insn "*tablejump_ba"
  [(set (pc)
	(match_operand:SI 0 "register_operand" "r"))
   (use (label_ref (match_operand 1 "" "")))]
  ""
  "b.jr    \t%0"
  [(set_attr "length" "1")])

;; case instruction

(define_expand "casesi"
  [(match_operand:SI 0 "register_operand" "")	; index to jump on
   (match_operand:SI 1 "const_int_operand" "")	; lower bound
   (match_operand:SI 2 "const_int_operand" "")	; total range
   (match_operand:SI 3 "" "")			; table label
   (match_operand:SI 4 "" "")]			; Out of range label
  "TARGET_CASEI"
{
  if (!ba_const_ok_for_letter (INTVAL (operands[2]), 'J'))
    FAIL;

  if (operands[1] != const0_rtx)
    {
      rtx reg = gen_reg_rtx (SImode);

      emit_insn (gen_addsi3 (reg, operands[0],
			     GEN_INT (-INTVAL (operands[1]))));
      operands[0] = reg;
    }

  emit_jump_insn
    (gen_casesi_internal (operands[0], operands[2],
			  operands[3], operands[4]));
  DONE;
})

(define_insn "casesi_internal"
  [(parallel [(set (pc)
	       (if_then_else
		(leu (match_operand:SI 0 "register_operand" "r")
		     (match_operand:SI 1 "immediate_operand" "J"))
		(mem:SI (plus:SI (mult:SI (match_dup 0) (const_int 4))
				 (label_ref (match_operand 2 "" ""))))
		(label_ref (match_operand 3 "" ""))))
	      (clobber (reg:SI LINK_REG))])]
  "TARGET_CASEI"
  "b.casei \t%0,%1,%3"
  [(set_attr "type" "ba2branch")
   (set_attr "length" "2")])

;; Loop (subtract-one-and-jump) insn

(define_expand "doloop_end"
  [(use (match_operand 0 "" ""))  ; loop pseudo
   (use (match_operand 1 "" ""))] ; label
  "TARGET_LOOP"
{
  if (GET_MODE (operands[0]) != SImode)
    FAIL;
  emit_jump_insn (gen_doloop_end_internal (operands[1], operands[0],
                                         operands[0]));
  DONE;
})

(define_insn "doloop_end_internal"
  [(set (pc)
	(if_then_else (ne (match_operand:SI 1 "register_operand" "r,?*r")
			  (const_int 1))
		      (label_ref (match_operand 0 "" ""))
		      (pc)))
   (set (match_operand:SI 2 "nonimmediate_operand" "=1,*m*r")
	(plus:SI (match_dup 1)
		 (const_int -1)))
   (clobber (match_scratch:SI 3 "=X,r"))]
  "TARGET_LOOP"
  "b.loop  \t%1,%l0")

(define_split
  [(set (pc)
	(if_then_else (ne (match_operand:SI 1 "register_operand" "")
			  (const_int 1))
		      (match_operand 0 "" "")
		      (pc)))
   (set (match_operand:SI 2 "nonimmediate_operand" "")
	(plus:SI (match_dup 1)
		 (const_int -1)))
   (clobber (match_scratch:SI 3 ""))]
  "TARGET_LOOP
   && reload_completed
   && (! REG_P (operands[2])
       || ! rtx_equal_p (operands[1], operands[2]))"
  [(set (match_dup 3) (plus:SI (match_dup 1) (const_int -1)))
   (set (reg:CC CC_FLAG)
	(ne:CC (match_dup 3) (const_int 0)))
   (set (match_dup 2) (match_dup 3))
   (set (pc)
	(if_then_else (ne (reg:CC CC_FLAG) (const_int 0))
		      (match_dup 0)
		      (pc)))]
  "")

;;
;; Calls
;;

;; call

(define_expand "call"
  [(parallel
    [(call (match_operand 0 "" "")
	   (match_operand 1 "" ""))
     (clobber (reg:SI LINK_REG))])]
  ""
{
  ba_expand_call(NULL, operands[0], operands[1], false);
  DONE;
})

(define_insn "*call_ba"
  [(call (mem:SI (match_operand 0 "call_insn_operand" ""))
	 (match_operand:SI 1 "" ""))
   (clobber (reg:SI LINK_REG))]
  ""
  "b%+.jal  \t%P0"
  [(set_attr "type" "ba2branch")
   (set_attr "length" "1")])

(define_insn "*call_ba_pic"
  [(call (mem:SI (match_operand 0 "call_insn_operand" ""))
	 (match_operand:SI 1 "" ""))
   (use (match_operand:SI 2 "picreg_operand" ""))
   (clobber (reg:SI LINK_REG))]
  "!TARGET_FDPIC"
  "b%+.jal  \t%P0"
  [(set_attr "type" "ba2branch")
   (set_attr "length" "1")])

(define_insn "*call_ba_fdpic"
  [(call (mem:SI (match_operand 0 "call_insn_operand" ""))
	 (match_operand:SI 1 "" ""))
   (use (match_operand:SI 2 "register_operand" "Z"))
   (clobber (reg:SI LINK_REG))]
  "TARGET_FDPIC"
  "b%+.jal  \t%P0"
  [(set_attr "type" "ba2branch")
   (set_attr "length" "1")])

;; call value

(define_expand "call_value"
  [(parallel
    [(set (match_operand 0 "" "")
  	  (call (match_operand 1 "" "")
		(match_operand 2 "" "")))
     (clobber (reg:SI LINK_REG))])]
  ""
{
  ba_expand_call(operands[0], operands[1], operands[2], false);
  DONE;
})

(define_insn "call_value_ba"
  [(set (match_operand 0 "register_operand" "=r")
  	(call (mem:SI (match_operand 1 "call_insn_operand" ""))
	      (match_operand:SI 2 "" "")))
   (clobber (reg:SI LINK_REG))]
  ""
  "b%+.jal  \t%P1"
  [(set_attr "type" "ba2branch")
   (set_attr "length" "1")])

(define_insn "*call_value_ba_pic"
  [(set (match_operand 0 "register_operand" "=r")
  	(call (mem:SI (match_operand 1 "call_insn_operand" ""))
	      (match_operand:SI 2 "" "")))
   (use (match_operand:SI 3 "picreg_operand" ""))
   (clobber (reg:SI LINK_REG))]
  "!TARGET_FDPIC"
  "b%+.jal  \t%P1"
  [(set_attr "type" "ba2branch")
   (set_attr "length" "1")])

(define_insn "*call_value_ba_fdpic"
  [(set (match_operand 0 "register_operand" "=r")
  	(call (mem:SI (match_operand 1 "call_insn_operand" ""))
	      (match_operand:SI 2 "" "")))
   (use (match_operand:SI 3 "register_operand" "Z"))
   (clobber (reg:SI LINK_REG))]
  "TARGET_FDPIC"
  "b%+.jal  \t%P1"
  [(set_attr "type" "ba2branch")
   (set_attr "length" "1")])

;; indirect call

(define_insn "*call_indirect_ba"
  [(call (mem:SI (match_operand:SI 0 "reg_no_elim_or_0_operand" "Or"))
	 (match_operand:SI 1 "" ""))
   (clobber (reg:SI LINK_REG))]
  ""
  "b.jalr  \t%z0"
  [(set_attr "type" "ba2branch")
   (set_attr "length" "1")])

(define_insn "*call_indirect_ba_fdpic"
  [(call (mem:SI (match_operand:SI 0 "register_no_elim_operand" "r"))
	 (match_operand:SI 1 "" ""))
   (use (match_operand:SI 2 "register_operand" "Z"))
   (clobber (reg:SI LINK_REG))]
  "TARGET_FDPIC"
  "b.jalr  \t%z0"
  [(set_attr "type" "ba2branch")
   (set_attr "length" "1")])

;; indirect call value 

;; XXX: In this case, we need to manually load r2 for the called function
(define_insn "*call_value_indirect_ba"
  [(set (match_operand 0 "register_operand" "=r")
	(call (mem:SI (match_operand:SI 1 "reg_no_elim_or_0_operand" "Or"))
	      (match_operand:SI 2 "" "")))
   (clobber (reg:SI LINK_REG))]
  ""
  "b.jalr  \t%z1"
  [(set_attr "type" "ba2branch")
   (set_attr "length" "1")])

(define_insn "*call_value_indirect_ba_fdpic"
  [(set (match_operand 0 "register_operand" "=r")
	(call (mem:SI (match_operand:SI 1 "register_no_elim_operand" "r"))
	      (match_operand:SI 2 "" "")))
   (use (match_operand:SI 3 "register_operand" "Z"))
   (clobber (reg:SI LINK_REG))]
  "TARGET_FDPIC"
  "b.jalr  \t%z1"
  [(set_attr "type" "ba2branch")
   (set_attr "length" "1")])

;;
;; Return patterns
;;

(define_insn "return"
  [(return)]
  "TARGET_ENTRI
   && ba_can_use_return_insn_p ()"
  "* return output_return (operands, false);"
  [(set_attr "type" "reti")
   (set_attr "length" "1")])

(define_insn "*cond_return"
  [(set (pc)
        (if_then_else (match_operator 0 "equality_operator"
		       [(match_operand 1 "cc_reg_operand" "") (const_int 0)])
                      (return)
                      (pc)))]
  "TARGET_ENTRI
   && ba_can_use_return_insn_p ()"
  "* return output_return (operands, true);"
  [(set_attr "type" "reti")
   (set_attr "length" "1")])

(define_expand "return_internal"
  [(parallel
    [(return)
     (use (match_operand 0 "pmode_register_operand" ""))])]
  ""
  "")

(define_insn "*return_internal_ba"
  [(return)
   (use (match_operand 0 "pmode_register_operand" ""))]
  ""
  "b.jr    \t%0"
  [(set_attr "type" "ba2branch")
   (set_attr "length" "1")])

;; This is used in compiling the unwind routines.
(define_expand "eh_return"
  [(use (match_operand 0 "general_operand"))]
  ""
{
  if (GET_MODE (operands[0]) != word_mode)
    operands[0] = convert_to_mode (word_mode, operands[0], 0);

  emit_insn (gen_eh_set_lr (operands[0]));
  DONE;
})

;; Clobber the return address on the stack.  We can't expand this
;; until we know where it will be put in the stack frame.

(define_insn_and_split "eh_set_lr"
  [(unspec [(match_operand:SI 0 "register_operand" "r")] UNSPEC_EH_RETURN)]
  ""
  "#"
  "&& reload_completed"
  [(const_int 0)]
{
  ba_set_return_address (operands[0], NULL_RTX);
  DONE;
})

;;
;; Sibcalls
;;

(define_expand "sibcall"
  [(call (match_operand 0 "" "")
	 (match_operand 1 "" ""))]
  ""
{
  ba_expand_call (NULL, operands[0], operands[1], true);
  DONE;
})

(define_insn "*sibcall_ba"
  [(call (mem:SI (match_operand:SI 0 "call_insn_operand" ""))
         (match_operand 1 "" ""))]
  ""
  "b%+.j    \t%P0"
  [(set_attr "type" "ba2branch")])

(define_insn "*sibcall_ba_pic"
  [(call (mem:SI (match_operand:SI 0 "call_insn_operand" ""))
         (match_operand 1 "" ""))
   (use (match_operand:SI 2 "picreg_operand" ""))]
  "!TARGET_FDPIC"
  "b%+.j    \t%P0"
  [(set_attr "type" "ba2branch")])

(define_insn "*sibcall_ba_fdpic"
  [(call (mem:SI (match_operand:SI 0 "call_insn_operand" ""))
         (match_operand 1 "" ""))
   (use (match_operand:SI 2 "register_operand" "Z"))]
  "TARGET_FDPIC"
  "b%+.j    \t%P0"
  [(set_attr "type" "ba2branch")])

(define_expand "sibcall_value"
  [(set (match_operand 0 "" "")
        (call (match_operand 1 "" "")
              (match_operand 2 "" "")))]
  ""
{
  ba_expand_call (operands[0], operands[1], operands[2], true);
  DONE;
})

(define_insn "*sibcall_value_ba"
  [(set (match_operand 0 "register_operand" "=r")
	(call (mem:SI (match_operand:SI 1 "call_insn_operand" ""))
	      (match_operand:SI 2 "" "")))]
  ""
  "b%+.j    \t%P1"
  [(set_attr "type" "ba2branch")])

(define_insn "*sibcall_value_ba_pic"
  [(set (match_operand 0 "register_operand" "=r")
	(call (mem:SI (match_operand:SI 1 "call_insn_operand" ""))
	      (match_operand:SI 2 "" "")))
   (use (match_operand:SI 3 "picreg_operand" ""))]
  "!TARGET_FDPIC"
  "b%+.j    \t%P1"
  [(set_attr "type" "ba2branch")])

(define_insn "*sibcall_value_ba_fdpic"
  [(set (match_operand 0 "register_operand" "=r")
	(call (mem:SI (match_operand:SI 1 "call_insn_operand" ""))
	      (match_operand:SI 2 "" "")))
   (use (match_operand:SI 3 "register_operand" "Z"))]
  "TARGET_FDPIC"
  "b%+.j    \t%P1"
  [(set_attr "type" "ba2branch")])

;; indirect sibcall

(define_insn "*sibcall_indirect_ba"
  [(call (mem:SI (match_operand:SI 0 "reg_no_elim_or_0_operand" "Or"))
	 (match_operand:SI 1 "" ""))]
  ""
  "b.jr    \t%z0"
  [(set_attr "type" "ba2branch")
   (set_attr "length" "1")])

(define_insn "*sibcall_indirect_ba_fdpic"
  [(call (mem:SI (match_operand:SI 0 "register_no_elim_operand" "r"))
	 (match_operand:SI 1 "" ""))
   (use (match_operand:SI 2 "register_operand" "Z"))]
  ""
  "b.jr    \t%0"
  [(set_attr "type" "ba2branch")
   (set_attr "length" "1")])

;; indirect call value 

;; XXX: In this case, we need to manually load r2 for the called function
(define_insn "*sibcall_value_indirect_ba"
  [(set (match_operand 0 "register_operand" "=r")
	(call (mem:SI (match_operand:SI 1 "reg_no_elim_or_0_operand" "Or"))
	      (match_operand:SI 2 "" "")))]
  ""
  "b.jr    \t%z1"
  [(set_attr "type" "ba2branch")
   (set_attr "length" "1")])

(define_insn "*sibcall_value_indirect_ba_fdpic"
  [(set (match_operand 0 "register_operand" "=r")
	(call (mem:SI (match_operand:SI 1 "register_no_elim_operand" "r"))
	      (match_operand:SI 2 "" "")))
   (use (match_operand:SI 3 "register_operand" "Z"))]
  ""
  "b.jr    \t%1"
  [(set_attr "type" "ba2branch")
   (set_attr "length" "1")])

;;
;; b.entri and b.reti patterns
;;

;; Save multiple registers to the stack and adjust stack reg.
(define_insn "*func_entri"
  [(match_parallel 4 "entri_pattern"
    [(set (match_operand:SI 0 "register_operand" "=r")
	  (minus:SI (match_dup 0)
		    (match_operand:SI 1 "immediate_operand" "I")))
     (set (mem:SI (plus:SI (match_dup 0)
			   (match_operand:SI 2 "immediate_operand" "I")))
	  (match_operand:SI 3 "register_operand" "r"))])]
  "TARGET_ENTRI"
  "*
{
  operands[5] = GEN_INT (XVECLEN (operands[4], 0) - 1);
  operands[6] = GEN_INT (INTVAL (operands[1]) / UNITS_PER_WORD
			 - INTVAL (operands[5]));

  output_asm_insn(\"b.entri \t%5,%6\", operands);
  return \"\";
}"
  [(set_attr "type" "entri")
   (set_attr "length" "1")])

;; Restore multiple registers from the stack and adjust stack reg.
(define_insn "*func_rtnei"
  [(match_parallel 4 "rtnei_pattern"
    [(set (match_operand:SI 0 "register_operand" "=r")
	  (plus:SI (match_dup 0)
		   (match_operand:SI 1 "immediate_operand" "I")))
     (set (match_operand:SI 3 "register_operand" "=r")
	  (mem:SI (plus:SI (match_dup 0)
			   (match_operand:SI 2 "immediate_operand" "I"))))])]
  "TARGET_ENTRI"
  "*
{
  operands[5] = GEN_INT (XVECLEN (operands[4], 0) - 1);
  operands[6] = GEN_INT (INTVAL (operands[1]) / UNITS_PER_WORD
			 - INTVAL (operands[5]));
  output_asm_insn(\"b.rtnei \t%5,%6\", operands);
  return \"\";
}"
  [(set_attr "type" "reti")
   (set_attr "length" "1")])

;; Restore multiple registers from the stack, adjust stack reg and return.
(define_insn "*func_reti"
  [(match_parallel 4 "reti_pattern"
    [(return)
     (use (match_operand:SI 5 "pmode_register_operand" "r"))
     (set (match_operand:SI 0 "register_operand" "=r")
	  (plus:SI (match_dup 0)
		   (match_operand:SI 1 "immediate_operand" "I")))
     (set (match_operand:SI 3 "register_operand" "=r")
	  (mem:SI (plus:SI (match_dup 0)
			   (match_operand:SI 2 "immediate_operand" "I"))))])]
  "TARGET_ENTRI"
  "*
{
  operands[6] = GEN_INT (XVECLEN (operands[4], 0) - 3);
  operands[7] = GEN_INT (INTVAL (operands[1]) / UNITS_PER_WORD
			 - INTVAL (operands[6]));
  output_asm_insn(\"b.reti  \t%6,%7\", operands);
  return \"\";
}"
  [(set_attr "type" "reti")
   (set_attr "length" "1")])

;; find first set

(define_insn "ffssi2"
  [(set (match_operand:SI 0 "register_operand" "=r")
	(ffs:SI (match_operand:SI 1 "register_operand" "r")))]
  "TARGET_FF1"
  "b.ff1   \t%0,%1"
  [(set_attr "type" "logic")
   (set_attr "length" "1")])

;; count leading zeros

(define_insn "clzsi2"
  [(set (match_operand:SI 0 "register_operand" "=r")
	(clz:SI (match_operand:SI 1 "register_operand" "r")))]
  "TARGET_CLZ"
  "b.clz   \t%0,%1"
  [(set_attr "type" "logic")
   (set_attr "length" "1")])

;; no-op

(define_insn "nop"
  [(const_int 0)]
  ""
  "b.nop"
  [(set_attr "type" "logic")
   (set_attr "length" "1")])

;; bit reverse

(define_insn "bitrev"
  [(set (match_operand:SI 0 "register_operand" "=r")
	(unspec:SI [(match_operand:SI 1 "register_operand" "r")]
		   UNSPEC_BITREV))]
  ""
  "b.bitrev\t%0,%1"
  [(set_attr "type" "logic")
   (set_attr "length" "1")])

;; byte swap

(define_insn "swab"
  [(set (match_operand:SI 0 "register_operand" "=r")
	(unspec:SI [(match_operand:SI 1 "register_operand" "r")]
		   UNSPEC_SWAB))]
  ""
  "b.swab  \t%0,%1"
  [(set_attr "type" "logic")
   (set_attr "length" "1")])

;; count leading bytes

(define_insn "flb"
  [(set (match_operand:SI 0 "register_operand" "=r")
	(unspec:SI [(match_operand:SI 1 "register_operand" "r")
                    (match_operand:SI 2 "register_operand" "r")]
		   UNSPEC_FLB))]
  "TARGET_FLB"
  "b.flb\t%0,%1,%2"
  [(set_attr "type" "logic")
   (set_attr "length" "1")])


;;
;; DSP
;;

(define_insn "ba2_mac"
  [(set (reg:DI MAC_REG)
	(plus:DI
	 (sign_extend:DI
	  (mult:SI
	   (match_operand:SI 0 "register_operand" "%r")
	   (match_operand:SI 1 "register_operand" "r")))
	 (reg:DI MAC_REG)))]
  "TARGET_MAC"
  "b.mac   \t%0,%1"
  [(set_attr "type" "mac")
   (set_attr "length" "1")])

(define_insn "ba2_macs"
  [(set (reg:DI MAC_REG)
        (unspec:DI [(reg:DI MAC_REG)
		    (match_operand:SI 0 "register_operand" "%r")
		    (match_operand:SI 1 "register_operand" "r")]
		   UNSPEC_MACS))
   (set (reg:CC CC_FLAG)
        (unspec:CC [(reg:DI MAC_REG)
		    (match_dup 0) (match_dup 1)] UNSPEC_MACS))]
  "TARGET_MAC && TARGET_DSP"
  "b.macs  \t%0,%1")

(define_insn "ba2_macsu"
  [(set (reg:DI MAC_REG)
        (unspec:DI [(reg:DI MAC_REG)
		    (match_operand:SI 0 "register_operand" "%r")
		    (match_operand:SI 1 "register_operand" "r")]
		   UNSPEC_MACSU))
   (set (reg:CC CC_FLAG)
        (unspec:CC [(reg:DI MAC_REG)
		    (match_dup 0) (match_dup 1)] UNSPEC_MACSU))]
  "TARGET_MAC && TARGET_DSP"
  "b.macsu \t%0,%1")

(define_insn "ba2_macuu"
  [(set (reg:DI MAC_REG)
        (unspec:DI [(reg:DI MAC_REG)
		    (match_operand:SI 0 "register_operand" "%r")
		    (match_operand:SI 1 "register_operand" "r")]
		   UNSPEC_MACUU))
   (set (reg:CC CC_FLAG)
        (unspec:CC [(reg:DI MAC_REG)
		    (match_dup 0) (match_dup 1)] UNSPEC_MACUU))]
  "TARGET_MAC && TARGET_DSP"
  "b.macuu \t%0,%1")

(define_insn "ba2_smactt"
  [(set (reg:DI MAC_REG)
        (unspec:DI [(reg:DI MAC_REG)
		    (match_operand:SI 0 "register_operand" "%r")
		    (match_operand:SI 1 "register_operand" "r")]
		   UNSPEC_SMACTT))
   (set (reg:CC CC_FLAG)
        (unspec:CC [(reg:DI MAC_REG)
		    (match_dup 0) (match_dup 1)] UNSPEC_SMACTT))]
  "TARGET_MAC && TARGET_DSP"
  "b.smactt\t%0,%1")

(define_insn "ba2_smacbb"
  [(set (reg:DI MAC_REG)
        (unspec:DI [(reg:DI MAC_REG)
		    (match_operand:SI 0 "register_operand" "%r")
		    (match_operand:SI 1 "register_operand" "r")]
		   UNSPEC_SMACBB))
   (set (reg:CC CC_FLAG)
        (unspec:CC [(reg:DI MAC_REG)
		    (match_dup 0) (match_dup 1)] UNSPEC_SMACBB))]
  "TARGET_MAC && TARGET_DSP"
  "b.smacbb\t%0,%1")

(define_insn "ba2_smactb"
  [(set (reg:DI MAC_REG)
        (unspec:DI [(reg:DI MAC_REG)
		    (match_operand:SI 0 "register_operand" "r")
		    (match_operand:SI 1 "register_operand" "r")]
		   UNSPEC_SMACTB))
   (set (reg:CC CC_FLAG)
        (unspec:CC [(reg:DI MAC_REG)
		    (match_dup 0) (match_dup 1)] UNSPEC_SMACTB))]
  "TARGET_MAC && TARGET_DSP"
  "b.smactb\t%0,%1")

(define_insn "ba2_umactt"
  [(set (reg:DI MAC_REG)
        (unspec:DI [(reg:DI MAC_REG)
		    (match_operand:SI 0 "register_operand" "%r")
		    (match_operand:SI 1 "register_operand" "r")]
		   UNSPEC_UMACTT))
   (set (reg:CC CC_FLAG)
        (unspec:CC [(reg:DI MAC_REG)
		    (match_dup 0) (match_dup 1)] UNSPEC_UMACTT))]
  "TARGET_MAC && TARGET_DSP"
  "b.umactt\t%0,%1")

(define_insn "ba2_umacbb"
  [(set (reg:DI MAC_REG)
        (unspec:DI [(reg:DI MAC_REG)
		    (match_operand:SI 0 "register_operand" "%r")
		    (match_operand:SI 1 "register_operand" "r")]
		   UNSPEC_UMACBB))
   (set (reg:CC CC_FLAG)
        (unspec:CC [(reg:DI MAC_REG)
		    (match_dup 0) (match_dup 1)] UNSPEC_UMACBB))]
  "TARGET_MAC && TARGET_DSP"
  "b.umacbb\t%0,%1")

(define_insn "ba2_umactb"
  [(set (reg:DI MAC_REG)
        (unspec:DI [(reg:DI MAC_REG)
		    (match_operand:SI 0 "register_operand" "r")
		    (match_operand:SI 1 "register_operand" "r")]
		   UNSPEC_UMACTB))
   (set (reg:CC CC_FLAG)
        (unspec:CC [(reg:DI MAC_REG)
		    (match_dup 0) (match_dup 1)] UNSPEC_UMACTB))]
  "TARGET_MAC && TARGET_DSP"
  "b.umactb\t%0,%1")

(define_insn "ba2_msu"
  [(set (reg:DI MAC_REG)
        (unspec:DI [(reg:DI MAC_REG)
		    (match_operand:SI 0 "register_operand" "%r")
		    (match_operand:SI 1 "register_operand" "r")]
		   UNSPEC_MSU))
   (set (reg:CC CC_FLAG)
        (unspec:CC [(reg:DI MAC_REG)
		    (match_dup 0) (match_dup 1)] UNSPEC_MSU))]
  "TARGET_MAC && TARGET_DSP"
  "b.msu   \t%0,%1")

(define_insn "ba2_msus"
  [(set (reg:DI MAC_REG)
        (unspec:DI [(reg:DI MAC_REG)
		    (match_operand:SI 0 "register_operand" "%r")
		    (match_operand:SI 1 "register_operand" "r")]
		   UNSPEC_MSUS))
   (set (reg:CC CC_FLAG)
        (unspec:CC [(reg:DI MAC_REG)
		    (match_dup 0) (match_dup 1)] UNSPEC_MSUS))]
  "TARGET_MAC && TARGET_DSP"
  "b.msus  \t%0,%1")

(define_insn_and_split "ba2_mfmac"
  [(set (match_operand:DI 0 "register_operand" "=r")
        (reg:DI MAC_REG))]
   "TARGET_MAC"
  "#"
  "&& 1"
  [(set (match_dup 0) (subreg:SI (reg:DI MAC_REG) 0))
   (set (match_dup 1) (subreg:SI (reg:DI MAC_REG) 4))]
{
  operands[1] = simplify_gen_subreg (SImode, operands[0], DImode, 4);
  operands[0] = simplify_gen_subreg (SImode, operands[0], DImode, 0);
}
  [(set_attr "type" "mac")
   (set_attr "length" "2")])
 
(define_insn "*ba2_mfmac_lo"
  [(set (match_operand:SI 0 "register_operand" "=r")
        (subreg:SI (reg:DI MAC_REG) 0))]
  "TARGET_MAC"
  "b.mfspr \t%0,r0,0x2801"
  [(set_attr "type" "mac")
   (set_attr "length" "1")])

(define_insn "*ba2_mfmac_hi"
  [(set (match_operand:SI 0 "register_operand" "=r")
        (subreg:SI (reg:DI MAC_REG) 4))]
  "TARGET_MAC"
  "b.mfspr \t%0,r0,0x2802"
  [(set_attr "type" "mac")
   (set_attr "length" "1")])

(define_insn_and_split "ba2_mtmac"
   [(set (reg:DI MAC_REG)
        (match_operand:DI 0 "reg_or_0_operand" "r"))]
   "TARGET_MAC"
  "#"
  "&& 1"
  [(set (subreg:SI (reg:DI MAC_REG) 0) (match_dup 0))
   (set (subreg:SI (reg:DI MAC_REG) 4) (match_dup 1))]
{
  operands[1] = simplify_gen_subreg (SImode, operands[0], DImode, 4);
  operands[0] = simplify_gen_subreg (SImode, operands[0], DImode, 0);
}
  [(set_attr "type" "mac")
   (set_attr "length" "2")])
  
(define_insn "*ba2_mtmac_lo"
  [(set (subreg:SI (reg:DI MAC_REG) 0)
        (match_operand:SI 0 "reg_or_0_operand" "r"))]
  "TARGET_MAC"
  "b.mtspr \tr0,%0,0x2801"
  [(set_attr "type" "mac")
   (set_attr "length" "1")])
 
(define_insn "*ba2_mtmac_hi"
  [(set (subreg:SI (reg:DI MAC_REG) 4)
        (match_operand:SI 0 "reg_or_0_operand" "r"))]
  "TARGET_MAC"
  "b.mtspr \tr0,%0,0x2802"
  [(set_attr "type" "mac")
   (set_attr "length" "1")])

;;
;; floating point
;;

(define_insn "addsf3"
  [(set (match_operand:SF 0 "register_operand" "=r")
        (plus:SF (match_operand:SF 1 "register_operand" "r")
                 (match_operand:SF 2 "register_operand" "r")))]
  "TARGET_HARD_FLOAT"
  "f.add.s \t%0,%1,%2"
  [(set_attr "type"     "fp")
   (set_attr "length"   "1")])
   
;;(define_insn "adddf3"
;;  [(set (match_operand:DF 0 "register_operand" "=r")
;;        (plus:DF (match_operand:DF 1 "register_operand" "r")
;;                 (match_operand:DF 2 "register_operand" "r")))]
;;  "TARGET_HARD_FLOAT"
;;  "f.add.d \t%0,%1,%2"
;;  [(set_attr "type"     "fp")
;;   (set_attr "length"   "1")])

(define_insn "subsf3"
  [(set (match_operand:SF 0 "register_operand" "=r")
        (minus:SF (match_operand:SF 1 "register_operand" "r")
                 (match_operand:SF 2 "register_operand" "r")))]
  "TARGET_HARD_FLOAT"
  "f.sub.s \t%0,%1,%2"
  [(set_attr "type"     "fp")
   (set_attr "length"   "1")])

;;(define_insn "subdf3"
;;  [(set (match_operand:DF 0 "register_operand" "=r")
;;        (minus:DF (match_operand:DF 1 "register_operand" "r")
;;                 (match_operand:DF 2 "register_operand" "r")))]
;;  "TARGET_HARD_FLOAT"
;;  "f.sub.d \t%0,%1,%2"
;;  [(set_attr "type"     "fp")
;;   (set_attr "length"   "1")])

(define_insn "mulsf3"
  [(set (match_operand:SF 0 "register_operand" "=r")
        (mult:SF (match_operand:SF 1 "register_operand" "r")
                 (match_operand:SF 2 "register_operand" "r")))]
  "TARGET_HARD_FLOAT"
  "f.mul.s \t%0,%1,%2"
  [(set_attr "type"     "fp")
   (set_attr "length"   "1")])

;;(define_insn "muldf3"
;;  [(set (match_operand:DF 0 "register_operand" "=r")
;;        (mult:DF (match_operand:DF 1 "register_operand" "r")
;;                 (match_operand:DF 2 "register_operand" "r")))]
;;  "TARGET_HARD_FLOAT"
;;  "f.mul.d \t%0,%1,%2"
;;  [(set_attr "type"     "fp")
;;   (set_attr "length"   "1")])

(define_insn "divsf3"
  [(set (match_operand:SF 0 "register_operand" "=r")
        (div:SF (match_operand:SF 1 "register_operand" "r")
                 (match_operand:SF 2 "register_operand" "r")))]
  "TARGET_HARD_FLOAT"
  "f.div.s \t%0,%1,%2"
  [(set_attr "type"     "fp")
   (set_attr "length"   "1")])

;;(define_insn "divdf3"
;;  [(set (match_operand:DF 0 "register_operand" "=r")
;;        (div:DF (match_operand:DF 1 "register_operand" "r")
;;                 (match_operand:DF 2 "register_operand" "r")))]
;;  "TARGET_HARD_FLOAT"
;;  "f.div.d \t%0,%1,%2"
;;  [(set_attr "type"     "fp")
;;   (set_attr "length"   "1")])

(define_insn "lrintsfsi2"
  [(set (match_operand:SI 0 "register_operand" "=r")
	(unspec:SI [(match_operand:SF 1 "register_operand" "r")]
		   UNSPEC_FIX_NOTRUNC))]
  "TARGET_HARD_FLOAT"
  "f.ftoi.s \t%0,%1"
  [(set_attr "type"     "fp")
   (set_attr "length"   "1")])

(define_insn "floatsisf2"
  [(set (match_operand:SF 0 "register_operand" "=r")
	(float:SF (match_operand:SI 1 "register_operand" "r")))]
  "TARGET_HARD_FLOAT"
  "f.itof.s \t%0,%1"
  [(set_attr "type"     "fp")
   (set_attr "length"   "1")])

;;
;; TLS instructions
;;

;; Lower-level instructions for loading an address from the GOT.
;; We could use MEMs, but an unspec gives more optimization
;; opportunities.

(define_insn "load_gotsi"
  [(set (match_operand:SI 0 "register_operand" "=r")
	(unspec:SI [(match_operand:SI 1 "pictls_operand" "")
		    (match_operand:SI 2 "gottls_operand" "")]
		   UNSPEC_LOAD_GOT))]
  ""
  "b.lwz\t%0,%R2(%1)"
  [(set_attr "type" "logic")
   (set_attr "length" "1")])

;;
;; FDPIC instructions
;;

(define_insn "set_fdreg"
  [(set (match_operand:SI 0 "register_operand" "=r")
	(unspec:SI [(match_operand:SI 1 "register_operand" "r")
		    (match_operand:SI 2 "fdpic_operand" "")]
		   UNSPEC_SET_FDPTR))]
  ""
  "b.lwz\t%0,%R2(%1) # set fdreg"
  [(set_attr "type" "logic")
   (set_attr "length" "1")])

(define_insn "set_fdreg_local"
  [(set (match_operand:SI 0 "register_operand" "=r")
	(unspec:SI [(match_operand:SI 1 "register_operand" "r")
		    (match_operand:SI 2 "fdpic_local_operand" "")]
		   UNSPEC_SET_FDPTR_L))]
  ""
  "b.addi\t%0,%1,%R2 # set fdreg local"
  [(set_attr "type" "add")
   (set_attr "length" "1")])

;;
;; PIC instructions
;;

(define_insn "set_gp"
  [(set (match_operand:SI 0 "register_operand" "=r")
        (unspec:SI [(const_int 0)] UNSPEC_SET_GOT))
   (clobber (reg:SI LINK_REG))]
  ""
{ rtx xops[1];
  xops[0] = gen_rtx_SYMBOL_REF (Pmode, "__set_gp");
  output_asm_insn ("b.jal   \t%0", xops);
  return "";
}
  [(set_attr "type" "ba2branch")
   (set_attr "length" "2")])

;;
;; PICI instructions
;;
;; First the "generic" versions which tell gcc /what/ they do (the combine
;; pass could get clever with these..).  Since the operands are 32-bits,
;; it's darned irrelevent that these actually reference the values pc-relative.
(define_insn "*lma"
  [(set (match_operand:SI 0 "register_operand" "=r")
        (mem:SI (mem:SI (match_operand:SI 1 "immediate_operand" "R"))))]
  "TARGET_PICI"
  "b.lma   \t%0,%1"
  [(set_attr "length" "2")
   (set_attr "type" "lsjma")])

(define_insn "*sma"
  [(set (mem:SI (mem:SI (match_operand:SI 1 "immediate_operand" "R")))
        (match_operand:SI 0 "register_operand" "r"))]
  "TARGET_PICI"
  "b.sma   \t%0,%1"
  [(set_attr "length" "2")
   (set_attr "type" "lsjma")])

(define_insn "*jma"
  [(set (pc)
	(mem:SI (match_operand 0 "immediate_operand" "R")))]
  "TARGET_PICI"
  "b.jma   \tr0,%0"
  [(set_attr "length" "2")
   (set_attr "type" "ba2branch")])

(define_insn "*jmal"
  [(call (mem:SI (mem:SI (match_operand 0 "call_insn_operand" "")))
	 (match_operand:SI 1 "" ""))
   (clobber (match_operand:SI 2 "got_reg" ""))
   (clobber (reg:SI LINK_REG))]
  "TARGET_PICI"
  "b.jmal  \t%2,%0"
  [(set_attr "type" "ba2branch")
   (set_attr "length" "2")])

(define_insn "*addpc"
  [(set (match_operand:SI 0 "register_operand" "=r")
        (plus:SI (pc) (match_operand:SI 1 "immediate_operand" "R")))]
  "TARGET_PICI"
  "b.addi  \t%0,r31,%1"
  [(set_attr "length" "2")
   (set_attr "type" "add")])

;; These versions are here to make sure that no direct references occur to
;; symbols or labels when generating PIC code
(define_insn "*lma_pic"
  [(set (match_operand:SI 0 "register_operand" "=r")
        (mem:SI (mem:SI (plus:SI (match_operand:SI 2 "picreg_operand" "")
                                 (match_operand:SI 1 "got_operand" "S")))))]
  "TARGET_PICI"
  "b.lma   \t%0,%R1"
  [(set_attr "length" "2")
   (set_attr "type" "lsjma")])

(define_insn "*sma_pic"
  [(set (mem:SI (mem:SI (plus:SI 
                         (match_operand:SI 2 "picreg_operand" "")
                         (match_operand:SI 1 "got_operand" "S"))))
        (match_operand:SI 0 "register_operand" "r"))]
  "TARGET_PICI"
  "b.sma   \t%0,%R1"
  [(set_attr "length" "2")
   (set_attr "type" "lsjma")])

(define_insn "*jmal_pic"
  [(call (mem:SI (mem:SI (plus:SI 
                          (match_operand:SI 2 "picreg_operand" "")
                          (match_operand 0 "call_insn_operand" ""))))
	 (match_operand:SI 1 "" ""))
   (clobber (match_operand:SI 3 "got_reg" ""))
   (clobber (reg:SI LINK_REG))]
  "TARGET_PICI"
  "b.jmal  \t%3,%R0"
  [(set_attr "type" "lsjma")
   (set_attr "length" "2")])

(define_insn "*jmal_value_pic"
  [(set (match_operand 0 "register_operand" "=r")
  	(call (mem:SI (mem:SI (plus:SI
                               (match_operand:SI 3 "picreg_operand" "")
                               (match_operand 1 "call_insn_operand" ""))))
	      (match_operand:SI 2 "" "")))
   (clobber (match_operand:SI 4 "got_reg" ""))
   (clobber (reg:SI LINK_REG))]
  "TARGET_PICI"
  "b.jmal  \t%4,%R1"
  [(set_attr "type" "lsjma")
   (set_attr "length" "1")])

(define_insn "*jma_pic"
  [(call (mem:SI (mem:SI (plus:SI
                          (match_operand:SI 0 "picreg_operand" "")
                          (match_operand:SI 1 "call_insn_operand" ""))))
	 (match_operand:SI 2 "" ""))
   (clobber (match_operand:SI 3 "got_reg" ""))]
  "TARGET_PICI"
  "b.jma   \t%3,%R1"
  [(set_attr "length" "2")
   (set_attr "type" "lsjma")])

(define_insn "*jma_value_pic"
  [(set (match_operand 0 "register_operand" "=r")
        (call (mem:SI (mem:SI (plus:SI
                               (match_operand:SI 1 "picreg_operand" "")
                               (match_operand:SI 2 "call_insn_operand" ""))))
              (match_operand:SI 3 "" "")))
   (clobber (match_operand:SI 4 "got_reg" ""))]
  "TARGET_PICI"
  "b.jma   \t%4,%R2"
  [(set_attr "length" "2")
   (set_attr "type" "lsjma")])

;; DSP instructions.

(include "ba-dsp.md")

;; Synchronization instructions.

(include "ba-sync.md")

;; JN5169 product data sheet, section 9.5.1, defines b.trap as a software
;; processor exception.  The vendor assembler accepts its immediate form.
;; https://www.nxp.com/docs/en/data-sheet/JN5169.pdf
;; Emit a real trap instead of pulling newlib's simulator abort/syscall chain.
(define_insn "trap"
  [(trap_if (const_int 1) (const_int 0))]
  ""
  "b.trap\t0")
