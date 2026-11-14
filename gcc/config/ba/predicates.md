/* Adapted from the BA vendor backend in gcc-4.7.4-ba-r36379.tar.xz.
   Source: https://github.com/GravisZro/BA2-toolchain/blob/077e3c7483dd3af8f4f5a27af5700afdc5211348/gcc-4.7.4-ba-r36379.tar.xz
   Original copyright and license follow. */
;; Predicate definitions for Beyond Architecture.
;; Copyright (C) 2005, 2008, 2009, 2010, 2011  Free Software Foundation, Inc.
;;
;; This file is part of GCC.
;;
;; GCC is free software; you can redistribute it and/or modify
;; it under the terms of the GNU General Public License as published by
;; the Free Software Foundation; either version 2, or (at your option)
;; any later version.
;;
;; GCC is distributed in the hope that it will be useful,
;; but WITHOUT ANY WARRANTY; without even the implied warranty of
;; MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
;; GNU General Public License for more details.
;;
;; You should have received a copy of the GNU General Public License
;; along with GCC; see the file COPYING.  If not, write to
;; the Free Software Foundation, 51 Franklin Street, Fifth Floor,
;; Boston, MA 02110-1301, USA.

;; Return true if OP is either a register or 0.

(define_predicate "reg_or_0_operand"
  (match_code "reg,subreg,const_int,const_double")
{
  if (GET_CODE (op) == CONST_INT)
    return INTVAL (op) == 0;
  else if (GET_CODE (op) == CONST_DOUBLE)
    return (op == CONST0_RTX (mode));
  else
    return register_operand (op, mode);
})

(define_predicate "reg_no_elim_or_0_operand"
  (match_code "reg,subreg,const_int,const_double")
{
  if (GET_CODE (op) == CONST_INT)
    return INTVAL (op) == 0;
  else if (GET_CODE (op) == CONST_DOUBLE)
    return (op == CONST0_RTX (mode));
  else
    return register_no_elim_operand (op, mode);
})

(define_predicate "const_offset_operand"
  (match_code "const_int"))

(define_predicate "bf_int_operand"
  (and (match_code "const_int")
       (match_test "ba_const_ok_for_letter (INTVAL (op), 'P')")))

;; Returns 1 if OP is a valid move source operand

(define_predicate "move_operand"
  (match_operand 0 "general_operand")
{
  switch (GET_CODE (op))
    {
    case CONST_INT:
      /* When generating 32-bit code, allow DImode move_operands to
	 match arbitrary constants.  We split them after reload.  */
      if (mode == DImode)
	return true;

      /* BA2 can load all 32-bit values directly. */
      return true;

    case SYMBOL_REF:
    case LABEL_REF:
    case CONST:
      /* In the PIC case, no symbols can be loaded directly */
      if (flag_pic)
        return false;
      return ba_atomic_symbolic_constant_p (op);

    default:
      return true;
    }
})

/* Returns 1 if OP is either a pseudo-register
   or a register denoting a CR field.  */

(define_predicate "cc_reg_operand"
  (match_code "subreg,reg")
{
  register_operand (op, mode);

  if (GET_CODE (op) == REG && REGNO (op) == CC_FLAG)
    return 1;

  return 0;
})

/* Returns 1 if OP is either a pseudo-register
   or a register denoting a CR field.  */

(define_predicate "mac_reg_operand"
  (match_code "subreg,reg")
{
  register_operand (op, mode);

  if (GET_CODE (op) == REG && REGNO (op) == MAC_REG)
    return 1;

  return 0;
})

(define_predicate "cmp_operator"
  (match_code "eq,ne,gt,ge,lt,le,gtu,geu,ltu,leu"))

(define_predicate "float_cmp_operator"
  (match_code "eq,ne,gt,ge,lt,le"))

(define_predicate "equality_operator"
  (match_code "eq,ne"))

;; True for any non-virtual or eliminable register.  Used in places where
;; instantiation of such a register may cause the pattern to not be recognized.
(define_predicate "register_no_elim_operand"
  (match_operand 0 "register_operand")
{
  if (GET_CODE (op) == SUBREG)
    op = SUBREG_REG (op);
  return !(op == arg_pointer_rtx
	   || op == frame_pointer_rtx
	   || IN_RANGE (REGNO (op),
			FIRST_PSEUDO_REGISTER, LAST_VIRTUAL_REGISTER));
})

(define_predicate "call_insn_operand"
  (match_code "const,symbol_ref,label_ref")
{
  /* When generating PIC code, _symbol+x is not allowed */
  if (flag_pic)
    {
      if (GET_CODE (op) == CONST)
        op = XEXP (op, 0);

      if (GET_CODE (op) == PLUS
          && got_operand (XEXP (op, 0), VOIDmode))
        return 0;
    }

  return 1;
})

(define_predicate "small_data_pattern"
  (and (match_code "set,parallel")
       (match_test "ba_small_data_pattern_p (op)")))

/* Prevent bw.addi to bypass bg.addi for small data addresses */
(define_predicate "addsi_operand"
  (and (and (match_operand 0 "nonmemory_operand")
            (match_operand 0 "move_operand"))
       (match_test "!ba_small_data_pattern_p (op)")))

(define_predicate "picreg_operand"
  (and (match_code "reg")
       (match_test "REGNO (op) == PIC_OFFSET_TABLE_REGNUM")))

(define_predicate "fdreg_operand"
  (and (match_code "reg")
       (match_test "REGNO (op) == FDPTR_REGNUM")))

(define_predicate "pictls_operand"
  (and (match_code "reg")
       (ior (match_test "REGNO (op) == ABI_PIC_OFFSET_TABLE_REGNUM")
	    (match_test "REGNO (op) == 0"))))

(define_predicate "got_reg"
  (and (match_code "reg")
       (match_test "REGNO (op) == TEMP_REGNO")))

(define_special_predicate "entri_pattern"
  (match_code "parallel")
{
  HOST_WIDE_INT count = XVECLEN (op, 0);
  HOST_WIDE_INT i;
  rtx elt;
  int base_regno = LINK_REGNUM;

  if (count < 2 || count > 16)
    return false;

  if (GET_CODE (XVECEXP (op, 0, 0)) != SET)
    return false;
  if (GET_CODE (SET_DEST (XVECEXP (op, 0, 0))) != REG)
    return false;
  if (REGNO (SET_DEST (XVECEXP (op, 0, 0))) != 1)
    return false;

  /* Perform quick check for r9.  */
  elt = XVECEXP (op, 0, 1);
  if (GET_CODE (elt) != SET
      || GET_CODE (SET_SRC (elt)) != REG
      || GET_MODE (SET_SRC (elt)) != SImode
      || REGNO (SET_SRC (elt)) != (unsigned int) base_regno

      || GET_CODE (SET_DEST (elt)) != MEM
      || GET_MODE (SET_DEST (elt)) != SImode

      || GET_CODE (XEXP (SET_DEST (elt), 0)) != PLUS
      || GET_CODE (XEXP (XEXP (SET_DEST (elt), 0), 0)) != REG
      || REGNO (XEXP (XEXP (SET_DEST (elt), 0), 0)) != 1
      || GET_CODE (XEXP (XEXP (SET_DEST (elt), 0), 1)) != CONST_INT
      || INTVAL (XEXP (XEXP (SET_DEST (elt), 0), 1)) != -UNITS_PER_WORD)
    return false;

  for (i = 2; i < count; i++)
    {
      elt = XVECEXP (op, 0, i);

      if (GET_CODE (elt) != SET
	  || GET_CODE (SET_SRC (elt)) != REG
	  || GET_MODE (SET_SRC (elt)) != SImode
	  || REGNO (SET_SRC (elt)) != (unsigned int)(base_regno + i - 1)

          || GET_CODE (SET_DEST (elt)) != MEM
          || GET_MODE (SET_DEST (elt)) != SImode

          || GET_CODE (XEXP (SET_DEST (elt), 0)) != PLUS
          || GET_CODE (XEXP (XEXP (SET_DEST (elt), 0), 0)) != REG
          || REGNO (XEXP (XEXP (SET_DEST (elt), 0), 0)) != 1
          || GET_CODE (XEXP (XEXP (SET_DEST (elt), 0), 1)) != CONST_INT
          || INTVAL (XEXP (XEXP (SET_DEST (elt), 0), 1)) != i * -UNITS_PER_WORD)
        return false;
    }
  return true;
})

(define_special_predicate "rtnei_pattern"
  (match_code "parallel")
{
  HOST_WIDE_INT count = XVECLEN (op, 0);
  HOST_WIDE_INT i;
  rtx elt;
  int base_regno = LINK_REGNUM;

  if (count < 2 || count > 16)
    return false;

  if (GET_CODE (XVECEXP (op, 0, 0)) != SET)
    return false;
  if (GET_CODE (SET_DEST (XVECEXP (op, 0, 0))) != REG)
    return false;
  if (REGNO (SET_DEST (XVECEXP (op, 0, 0))) != 1)
    return false;

  /* Perform quick check for r9.  */
  elt = XVECEXP (op, 0, 1);
  if (GET_CODE (elt) != SET
      || GET_CODE (SET_DEST (elt)) != REG
      || GET_MODE (SET_DEST (elt)) != SImode
      || REGNO (SET_DEST (elt)) != (unsigned int) base_regno

      || GET_CODE (SET_SRC (elt)) != MEM
      || GET_MODE (SET_SRC (elt)) != SImode

      || GET_CODE (XEXP (SET_SRC (elt), 0)) != PLUS
      || GET_CODE (XEXP (XEXP (SET_SRC (elt), 0), 0)) != REG    
      || REGNO (XEXP (XEXP (SET_SRC (elt), 0), 0)) != 1
      || GET_CODE (XEXP (XEXP (SET_SRC (elt), 0), 1)) != CONST_INT
      || INTVAL (XEXP (XEXP (SET_SRC (elt), 0), 1)) != -UNITS_PER_WORD)
    return false;

  for (i = 2; i < count; i++)
    {
      elt = XVECEXP (op, 0, i);

      if (GET_CODE (elt) != SET
	  || GET_CODE (SET_DEST (elt)) != REG
	  || GET_MODE (SET_DEST (elt)) != SImode
	  || REGNO (SET_DEST (elt)) != (unsigned int)(base_regno + i - 1)

          || GET_CODE (SET_SRC (elt)) != MEM
          || GET_MODE (SET_SRC (elt)) != SImode

          || GET_CODE (XEXP (SET_SRC (elt), 0)) != PLUS
          || GET_CODE (XEXP (XEXP (SET_SRC (elt), 0), 0)) != REG
          || REGNO (XEXP (XEXP (SET_SRC (elt), 0), 0)) != 1
          || GET_CODE (XEXP (XEXP (SET_SRC (elt), 0), 1)) != CONST_INT
          || INTVAL (XEXP (XEXP (SET_SRC (elt), 0), 1)) != i * -UNITS_PER_WORD)
        return false;
    }
  return true;
})

(define_special_predicate "reti_pattern"
  (match_code "parallel")
{
  HOST_WIDE_INT count = XVECLEN (op, 0);
  HOST_WIDE_INT i;
  rtx elt;
  int base_regno = LINK_REGNUM;

  if (count < 4 || count > 18)
    return false;

  elt = XVECEXP (op, 0, 1);
  if (GET_CODE (elt) != USE
      || GET_CODE (XEXP (elt, 0)) != REG
      || REGNO (XEXP (elt, 0)) != LINK_REGNUM)
    return false;

  if (REGNO (SET_DEST (XVECEXP (op, 0, 2))) != 1)
    return false;

  /* Perform quick check for r9.  */
  elt = XVECEXP (op, 0, 3);
  if (GET_CODE (elt) != SET
      || GET_CODE (SET_DEST (elt)) != REG
      || GET_MODE (SET_DEST (elt)) != SImode
      || REGNO (SET_DEST (elt)) != (unsigned int) base_regno

      || GET_CODE (SET_SRC (elt)) != MEM
      || GET_MODE (SET_SRC (elt)) != SImode

      || GET_CODE (XEXP (SET_SRC (elt), 0)) != PLUS
      || GET_CODE (XEXP (XEXP (SET_SRC (elt), 0), 0)) != REG    
      || REGNO (XEXP (XEXP (SET_SRC (elt), 0), 0)) != 1
      || GET_CODE (XEXP (XEXP (SET_SRC (elt), 0), 1)) != CONST_INT
      || INTVAL (XEXP (XEXP (SET_SRC (elt), 0), 1)) != -UNITS_PER_WORD)
    return false;

  for (i = 4; i < count; i++)
    {
      elt = XVECEXP (op, 0, i);

      if (GET_CODE (elt) != SET
	  || GET_CODE (SET_DEST (elt)) != REG
	  || GET_MODE (SET_DEST (elt)) != SImode
	  || REGNO (SET_DEST (elt)) != (unsigned int)(base_regno + i - 3)

          || GET_CODE (SET_SRC (elt)) != MEM
          || GET_MODE (SET_SRC (elt)) != SImode

          || GET_CODE (XEXP (SET_SRC (elt), 0)) != PLUS
          || GET_CODE (XEXP (XEXP (SET_SRC (elt), 0), 0)) != REG
          || REGNO (XEXP (XEXP (SET_SRC (elt), 0), 0)) != 1
          || GET_CODE (XEXP (XEXP (SET_SRC (elt), 0), 1)) != CONST_INT
          || INTVAL (XEXP (XEXP (SET_SRC (elt), 0), 1)) != (i-2) * -UNITS_PER_WORD)
        return false;
    }
  return true;
})

;; Return 1 if OP is a load multiple operation, known to be a PARALLEL.
(define_predicate "load_multiple_operation"
  (match_code "parallel")
{
  int count = XVECLEN (op, 0);
  unsigned int dest_regno;
  rtx src_addr;
  int i;

  /* Perform a quick check so we don't blow up below.  */
  if (count <= 1
      || GET_CODE (XVECEXP (op, 0, 0)) != SET
      || GET_CODE (SET_DEST (XVECEXP (op, 0, 0))) != REG
      || GET_CODE (SET_SRC (XVECEXP (op, 0, 0))) != MEM)
    return 0;

  dest_regno = REGNO (SET_DEST (XVECEXP (op, 0, 0)));
  src_addr = XEXP (SET_SRC (XVECEXP (op, 0, 0)), 0);

  for (i = 1; i < count; i++)
    {
      rtx elt = XVECEXP (op, 0, i);

      if (GET_CODE (elt) != SET
	  || GET_CODE (SET_DEST (elt)) != REG
	  || GET_MODE (SET_DEST (elt)) != SImode
	  || REGNO (SET_DEST (elt)) != dest_regno + i
	  || GET_CODE (SET_SRC (elt)) != MEM
	  || GET_MODE (SET_SRC (elt)) != SImode
	  || GET_CODE (XEXP (SET_SRC (elt), 0)) != PLUS
	  || ! rtx_equal_p (XEXP (XEXP (SET_SRC (elt), 0), 0), src_addr)
	  || GET_CODE (XEXP (XEXP (SET_SRC (elt), 0), 1)) != CONST_INT
	  || INTVAL (XEXP (XEXP (SET_SRC (elt), 0), 1)) != i * 4)
	return 0;
    }

  return 1;
})

;; Return 1 if OP is a store multiple operation, known to be a PARALLEL.
(define_predicate "store_multiple_operation"
  (match_code "parallel")
{
  int count = XVECLEN (op, 0);
  unsigned int src_regno;
  rtx dest_addr;
  int i;

  /* Perform a quick check so we don't blow up below.  */
  if (count <= 1
      || GET_CODE (XVECEXP (op, 0, 0)) != SET
      || GET_CODE (SET_DEST (XVECEXP (op, 0, 0))) != MEM
      || GET_CODE (SET_SRC (XVECEXP (op, 0, 0))) != REG)
    return 0;

  src_regno = REGNO (SET_SRC (XVECEXP (op, 0, 0)));
  dest_addr = XEXP (SET_DEST (XVECEXP (op, 0, 0)), 0);

  for (i = 1; i < count; i++)
    {
      rtx elt = XVECEXP (op, 0, i);

      if (GET_CODE (elt) != SET
	  || GET_CODE (SET_SRC (elt)) != REG
	  || GET_MODE (SET_SRC (elt)) != SImode
	  || REGNO (SET_SRC (elt)) != src_regno + i
	  || GET_CODE (SET_DEST (elt)) != MEM
	  || GET_MODE (SET_DEST (elt)) != SImode
	  || GET_CODE (XEXP (SET_DEST (elt), 0)) != PLUS
	  || ! rtx_equal_p (XEXP (XEXP (SET_DEST (elt), 0), 0), dest_addr)
	  || GET_CODE (XEXP (XEXP (SET_DEST (elt), 0), 1)) != CONST_INT
	  || INTVAL (XEXP (XEXP (SET_DEST (elt), 0), 1)) != i * 4)
	return 0;
    }

  return 1;
})

(define_predicate "got_operand"
  (match_code "symbol_ref,label_ref"))

(define_predicate "gottls_operand"
  (match_code "const")
{
  op = XEXP (op, 0);

  if (GET_CODE (op) == UNSPEC
      && XINT (op, 1) >= UNSPEC_ADDRESS_FIRST
      && XINT (op, 1) < UNSPEC_ADDRESS_FIRST + NUM_SYMBOL_TYPES)
	return 1;

  return 0;
})

(define_predicate "fdpic_operand"
  (match_code "const")
{
  op = XEXP (op, 0);

  if (GET_CODE (op) == UNSPEC
      && XINT (op, 1) == UNSPEC_ADDRESS_FIRST + SYMBOL_FDPIC)
	return 1;

  return 0;
})

(define_predicate "fdpic_local_operand"
  (match_code "const")
{
  op = XEXP (op, 0);

  if (GET_CODE (op) == UNSPEC
      && XINT (op, 1) == UNSPEC_ADDRESS_FIRST + SYMBOL_FDPIC_LOCAL)
	return 1;

  return 0;
})

;; Return true if operand can be reloaded without creating new pseudo.
(define_predicate "arith_operand"
  (and (match_operand 0 "nonmemory_operand")
       (match_operand 0 "move_operand"))
{
  return (!ba_contains_tls_symbol_ref_p (op)
  	  && !(TARGET_FDPIC && ba_contains_func_ref_p (op))
	  && !(flag_pic && got_operand (op, VOIDmode)));
})
