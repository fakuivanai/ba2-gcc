/* Adapted from the BA vendor backend in gcc-4.7.4-ba-r36379.tar.xz.
   Source: https://github.com/GravisZro/BA2-toolchain/blob/077e3c7483dd3af8f4f5a27af5700afdc5211348/gcc-4.7.4-ba-r36379.tar.xz
   Original copyright and license follow. */
/* Subroutines for insn-output.c for GNU compiler, Beyond Architecture.
   Copyright (C) 1987, 1992, 1997, 1999, 2000, 2001, 2002, 2003, 2004,
   2005, 2006, 2008, 2009, 2010, 2011, 2012  Free Software Foundation, Inc
   Contributed by
     Damjan Lampret <lampret@opencores.org> in 1999.
   Major optimizations by
     Matjaz Breskvar <matjaz.breskvar@beyondsemi.com> in 2005
     Uros Bizjak <urosb@beyondsemi.com> in 2005-2012.

This file is part of GNU CC.

GNU CC is free software; you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation; either version 1, or (at your option)
any later version.

GNU CC is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with GNU CC; see the file COPYING.  If not, write to
the Free Software Foundation, 59 Temple Place - Suite 330,
Boston, MA 02111-1307, USA.  */

#define IN_TARGET_CODE 1

#include "config.h"
#include "system.h"
#include "coretypes.h"
#include "backend.h"
#include "target.h"
#include "rtl.h"
#include "tree.h"
#include "stringpool.h"
#include "attribs.h"
#include "df.h"
#include "memmodel.h"
#include "tm_p.h"
#include "optabs.h"
#include "regs.h"
#include "emit-rtl.h"
#include "recog.h"
#include "output.h"
#include "calls.h"
#include "alias.h"
#include "explow.h"
#include "expr.h"
#include "except.h"
#include "function.h"
#include "flags.h"
#include "real.h"
#include "insn-config.h"
#include "insn-attr.h"
#include "tm-constrs.h"
#include "builtins.h"
#include "langhooks.h"
#include "stor-layout.h"
#include "fold-const.h"
#include "diagnostic-core.h"
#include "dwarf2.h"
#include "debug.h"
#include "reload.h"
#include "ggc.h"
#include "cgraph.h"
#include "rtl-iter.h"
#include "varasm.h"
#include "targhooks.h"
#include "target-def.h"

/* Preserve the vendor walk's stop and skip semantics with GCC's iterator. */
static int
ba_for_each_rtx (rtx *location, int (*callback) (rtx *, void *), void *data)
{
  subrtx_ptr_iterator::array_type array;
  FOR_EACH_SUBRTX_PTR (iterator, array, location, ALL)
    {
      if (!*(*iterator))
        continue;
      int result = callback (*iterator, data);
      if (result > 0)
        return result;
      if (result < 0)
        iterator.skip_subrtxes ();
    }
  return 0;
}

/* True if X is an UNSPEC wrapper around a SYMBOL_REF or LABEL_REF.  */
#define UNSPEC_ADDRESS_P(X)					\
  (GET_CODE (X) == UNSPEC					\
   && XINT (X, 1) >= UNSPEC_ADDRESS_FIRST			\
   && XINT (X, 1) < UNSPEC_ADDRESS_FIRST + NUM_SYMBOL_TYPES)

/* Extract the symbol or label from UNSPEC wrapper X.  */
#define UNSPEC_ADDRESS(X) \
  XVECEXP (X, 0, 0)

/* Extract the symbol type from UNSPEC wrapper X.  */
#define UNSPEC_ADDRESS_TYPE(X) \
  ((enum ba_symbol_type) (XINT (X, 1) - UNSPEC_ADDRESS_FIRST))

/* Save information from a "cmpxx" operation until the branch or scc is
   emitted.  */
rtx ba_compare_op0 = NULL_RTX;
rtx ba_compare_op1 = NULL_RTX;
rtx ba_compare_emitted = NULL_RTX;

/* Values 0-5: see jump.c */
int ba_branch_cost;

int ba_abi_level;
int ba_redzone_size;

/* Stack frame layout:
 *               
 * (...): May be present or not, depending on compiler flags and/or
 *        the properties of the called and/or caller function.
 * (alignment, stack): Makes sure that the SP is aligned to STACK_BOUNDARY
 *                     at certain points in the frame.
 * (Saved pretend arg x): This is either a variable argument passed in a
 *                        register that needs to be saved by the called
 *                        function, or it's a portion of a hughe argument
 *                        that's passed partially in one or more registers.
 *
 *               +----------------------+                \
 * Previous FP-->| Ret addr             |                |
 *               | (Previous FP)        |                |
 * | | Stack     | Saved registers      |                |
 * | v growth    | Local variables      |                |
 * | Lower       | (alignment, stack)   |                | Previous stack
 * v address     | Called function argN |                | frame
 *               |      [...]           |                |
 * SP on entry-->| Called function arg0 |              _ |
 * \->aligned    | (Saved pretend arg P)|              ^ | \
 *               |    [...]             |__ hard_    _ | | | Constructed by the
 * ARG_POINTER-->| (Saved pretend arg 0)|^^ frame_   ^ | | | called function
 *               | (alignment, stack)   ||v pointer_ | | | /
 *               +----------------------+|- offset   | | /       _ \
 *     HARD_FP-->| Ret addr             ||           | |         ^ |
 *               | (Previous FP)        ||    frame_ | |         | |
 *               | Saved registers      ||  pointer_ | | total_  | |
 *               | (alignment, stack)   ||    offset v | size    | |
 * FRAME_POINTER>| Local variable R     ||           - |         | |
 * \->aligned    |      [...]           ||             |         | | Current
 *               | Local variable 0     ||             |         | | stack
 *       /-------:-(alignment, stack)   ||             |         | | frame
 *       |Aligns | Called function argQ ||stack_       |    gpr_ | |
 *       |this   |      [...]           ||pointer_     |  offset | |
 *       |       | Called function arg0 ||offset       |         | |
 *       |       +----------------------+v             v         v /
 *       \->SP-->|                      |-             -         -
 *
 * XXX: Test var args with leaf functions
 */

struct ba_frame
{
  int nregs;
  HOST_WIDE_INT reg_mask;

  bool use_red_zone;

  /* The offsets relative to ARG_POINTER.  */
  HOST_WIDE_INT frame_pointer_offset;
  HOST_WIDE_INT hard_frame_pointer_offset;
  HOST_WIDE_INT stack_pointer_offset;

  HOST_WIDE_INT gpr_offset;

  HOST_WIDE_INT pretend_size;
  HOST_WIDE_INT total_size;
};

/* Code model option.  */
enum cmodel ba_cmodel;

/* Used to parse -mstructure_size_boundary command line option.  */
int ba_structure_size_boundary = DEFAULT_STRUCTURE_SIZE_BOUNDARY;

/* ba_split_p[X] is true if symbols of type X can be split by
   ba_split_symbol().  */
static bool ba_split_p[NUM_SYMBOL_TYPES];

/* ba_lo_relocs[X] is the relocation to use when a symbol of type X
   appears in a LO_SUM.  It can be null if such LO_SUMs aren't valid or
   if they are matched by a special .md file pattern.  */
static const char *ba_lo_relocs[NUM_SYMBOL_TYPES];

/* Likewise for HIGHs.  */
static const char *ba_hi_relocs[NUM_SYMBOL_TYPES];

static bool set_gp_needed = false;

/* Classifies an address.

   ADDRESS_REG
       A natural register + offset address.  The register satisfies
       ba_valid_base_register_p and the offset is a const_arith_operand.

   ADDRESS_LO_SUM
       A LO_SUM rtx.  The first operand is a valid base register and
       the second operand is a symbolic address.

   ADDRESS_CONST_INT
       A signed 16-bit constant address.

   ADDRESS_SYMBOLIC:
       A constant symbolic address.  */

enum ba_address_type {
  ADDRESS_REG,
  ADDRESS_LO_SUM,
  ADDRESS_CONST_INT,
  ADDRESS_SYMBOLIC
};

/* Information about an address described by ba_address_type.

   ADDRESS_CONST_INT
       No fields are used.

   ADDRESS_REG
       REG is the base register and OFFSET is the constant offset.

   ADDRESS_LO_SUM
       REG is the register that contains the high part of the address,
       OFFSET is the symbolic address being referenced and SYMBOL_TYPE
       is the type of OFFSET's symbol.

   ADDRESS_SYMBOLIC
       SYMBOL_TYPE is the type of symbol being referenced.  */

struct ba_address_info
{
  enum ba_address_type type;
  rtx reg;
  rtx offset;
  enum ba_symbol_type symbol_type;
};

/* One stage in a constant building sequence.  These sequences have
   the form:

	A = VALUE[0]
	A = A CODE[1] VALUE[1]
	A = A CODE[2] VALUE[2]
	...

   where A is an accumulator, each CODE[i] is a binary rtl operation
   and each VALUE[i] is a constant integer.  */
struct ba_integer_op {
  enum rtx_code code;
  unsigned HOST_WIDE_INT value;
};

#define BA_MAX_INTEGER_OPS 7

/* Threshold for data being put into the small data/bss area,
   instead of the normal data area.  */
static unsigned int ba_section_threshold;

/* Local function prototypes */
static struct machine_function *ba_init_machine_status (void);

enum arch_type
{
  ba2,
  unk_arch
};

/* Information about one of the -mcpu arguments.  */
struct ba_target_selection
{
  /* The argument being described.  */
  const char *name;

  /* For -mcpu, this is the device selected by the option. */
  enum target_device device;

  const char *multilib;
  enum arch_type arch;
  enum attr_cpu mtune;
  unsigned int flags;
};

/* A list of all devices in ba-devices.def.  Used for -mcpu selection.  */
static const struct ba_target_selection all_devices[] =
{
#define BA_DEVICE(NAME,ENUM_VALUE,MULTILIB,ARCH,MTUNE,FLAGS) \
  { NAME, ENUM_VALUE, MULTILIB, ARCH, MTUNE, FLAGS },
#include "ba-devices.def"
#undef BA_DEVICE
  { NULL, unk_device, NULL, unk_arch, CPU_NONE, 0 }
};

const struct ba_target_selection *ba_cpu_entry;

static enum ba_symbol_type ba_classify_symbol (rtx);
static void ba_split_const (rtx, rtx *, HOST_WIDE_INT *);
static bool ba_offset_within_object_p (rtx, HOST_WIDE_INT);
static bool ba_valid_base_register_p (rtx, int);
static bool ba_symbolic_address_p (enum ba_symbol_type, enum machine_mode);
static bool ba_classify_address (struct ba_address_info *, rtx,
				   enum machine_mode, int);

static rtx ba_force_temporary (rtx, rtx);
static rtx ba_split_symbol (rtx, rtx);
static rtx ba_add_offset (rtx, rtx, HOST_WIDE_INT);
static unsigned int ba_build_shift (struct ba_integer_op *, HOST_WIDE_INT);
static unsigned int ba_build_lower (struct ba_integer_op *,
				    unsigned HOST_WIDE_INT);
static unsigned int ba_build_integer (struct ba_integer_op *,
				      unsigned HOST_WIDE_INT);
static void ba_move_integer (rtx, unsigned HOST_WIDE_INT);
static bool ba_legitimize_const_move (rtx, rtx);
static int ba_address_insns (rtx, enum machine_mode);
static bool ba_rewrite_small_data_p (rtx);
static int ba_small_data_pattern_1 (rtx *, void *);
static int ba_rewrite_small_data_1 (rtx *, void *);
static rtx ba_generate_multireg_insn (struct ba_frame *, int *,
				      bool, bool);
static bool ba_save_reg_p (int);
static void ba_compute_frame_layout (struct ba_frame *);
static rtx_insn *emit_frame_insn (rtx insn);

static rtx ba_generate_const_val_insns (HOST_WIDE_INT, int);
static rtx indexed_memory (rtx, HOST_WIDE_INT);
static rtx ba_expand_int_compare (enum rtx_code, enum machine_mode,
				  rtx, rtx *);
static bool ba_tls_symbol_p (rtx);
static int ba_tls_symbol_ref_1 (rtx *, void *);
static bool ba_func_ref_p (rtx);
static int ba_func_ref_1 (rtx *, void *);

static void print_operand_reloc (FILE *, rtx, const char **);

static void ba_init_builtins (void);
static rtx ba_prepare_builtin_arg (enum insn_code, unsigned int,
				   tree, unsigned int);
static rtx ba_prepare_builtin_target (enum insn_code, unsigned int, rtx);
static rtx ba_expand_builtin_direct (enum insn_code, rtx, tree, bool);

static tree ba_handle_cconv_attribute (tree *, tree, tree, int, bool *);

static rtx ba_generate_bin_op_insn (enum rtx_code, enum machine_mode, rtx,
				    rtx, rtx);

/* Table of valid machine attributes.  */
TARGET_GNU_ATTRIBUTES (ba_attribute_table, {
  { "stackstruct", 0, 0, false, true, true, false,
    ba_handle_cconv_attribute, NULL }
});

/* Which processor to schedule code for.  */
enum attr_cpu ba_schedule;

/* Align an offset/address to the stack boundary */
#define STACK_ALIGN(x)	BA_ALIGN (x, STACK_BOUNDARY / BITS_PER_UNIT)

static tree
ba_handle_cconv_attribute (tree *node, tree name,
			   tree args ATTRIBUTE_UNUSED,
			   int flags ATTRIBUTE_UNUSED,
			   bool *no_add_attrs)
{
  if (TREE_CODE (*node) != FUNCTION_TYPE
      && TREE_CODE (*node) != METHOD_TYPE
      && TREE_CODE (*node) != FIELD_DECL
      && TREE_CODE (*node) != TYPE_DECL)
    {
      warning (OPT_Wattributes, "%qs attribute only applies to functions",
	       IDENTIFIER_POINTER (name));
      *no_add_attrs = true;
      return NULL_TREE;
    }

  return NULL_TREE;
}

/* Implement TARGET_OPTION_OVERRIDE.  */

static void
ba_option_override (void)
{
  int i;

  ba_section_threshold = (global_options_set.x_g_switch_value
			  ? g_switch_value
			  : BA_DEFAULT_GVALUE);

  /* ba_cpu_option default to ba22 so we'll always have valid value here. */
  ba_cpu_entry = &all_devices[ba_cpu_option];

  /* Flags to use: defaults for CPU selected modified by specified target flags
   * including explicitly specified negative flags. */
  target_flags = (ba_cpu_entry->flags | target_flags ) &
                 ~(~target_flags & target_flags_explicit);

  /* Unless mtune has been explicitly specified use the one appropriate
   * for the cpu selected. */
  if (ba_tune_option == unk_device)
    {
      ba_schedule = ba_cpu_entry->mtune;
    } else {
      /* mtune cpu has been specified... use appropriate value */
      ba_schedule = all_devices[ba_tune_option].mtune;
    }

  if (ba_cmodel_string)
    {
      if (!strcmp (ba_cmodel_string, "medium"))
	ba_cmodel = CM_MEDIUM;
      else if (!strcmp (ba_cmodel_string, "large"))
	ba_cmodel = CM_LARGE;
      else
	error ("bad value (%s) for -mcmodel= switch", ba_cmodel_string);
    }
  else
    ba_cmodel = CM_LARGE;

  /* Validate -mbranch-cost= value, or provide default.  */
  if (ba_branch_cost_string)
    {
      i = atoi (ba_branch_cost_string);
      if (i < 0 || i > 5)
	error ("-mbranch-cost=%d is not between 0 and 5", i);
      else
	ba_branch_cost = i;
    }
  else
    ba_branch_cost = 3;

  /* Validate -mabi= value, or provide default.  */
  if (ba_abi_string)
    {
      i = atoi (ba_abi_string);
      if (i < 1 || i > 4)
	error ("-mabi=%d is not between 1 and 4", i);
      else
	ba_abi_level = i;
    }
  else
    ba_abi_level = 3;

  /* Non-emulated TLS is valid only for ABI4 or higher.  */
  if (ba_abi_level < 4)
    targetm.have_tls = false;

  if (TARGET_PICI && TARGET_FDPIC)
    error ("-mpici and -mfdpic are not compatible");

  if (flag_pic && ba_abi_level < 2)
    error ("PIC support requires ABI level 2 or more");

  if (flag_pic
      && ba_section_threshold
      && PIC_OFFSET_TABLE_REGNUM == GLOBAL_POINTER_REGNUM)
    {
      warning (0, "-G is ignored with -fPIC");
      ba_section_threshold = 0;
    }

  /* Validate -mredzone-size= value, or provide default.  */
  if (ba_redzone_string)
    {
      i = atoi (ba_redzone_string);
      if (i < RED_ZONE_RESERVE || i > RED_ZONE_SIZE_DEFAULT)
	error ("-redzone-size=%d is not between %d and %d",
	       i, RED_ZONE_RESERVE, RED_ZONE_SIZE_DEFAULT);
      else if (i % 4)
	error ("-redzone-size=%d is not in 4-byte increments", i);
      else
	ba_redzone_size = i;
    }
  else
    ba_redzone_size = RED_ZONE_SIZE_DEFAULT;

  /* Override the default structure alignment.  */
  if (structure_size_string != NULL)
    {
      int size = strtol (structure_size_string, NULL, 0);

      if (size == 8 || size == 32)
	ba_structure_size_boundary = size;
      else
	warning (0, "structure size boundary can only be set to 8 or 32");
    }

  ba_split_p[SYMBOL_SMALL_DATA] = false;
  ba_hi_relocs[SYMBOL_SMALL_DATA] = NULL;
  ba_lo_relocs[SYMBOL_SMALL_DATA] = "_gprel(";

  ba_split_p[SYMBOL_GOTOFF] = false;
  ba_hi_relocs[SYMBOL_GOTOFF] = NULL;
  if (TARGET_PICI)
    ba_lo_relocs[SYMBOL_GOTOFF] = "gotpc(";
  else
    ba_lo_relocs[SYMBOL_GOTOFF] = "gotoff(";

  ba_split_p[SYMBOL_TLSGD] = false;
  ba_hi_relocs[SYMBOL_TLSGD] = NULL;
  ba_lo_relocs[SYMBOL_TLSGD] = "tls_gd(";

  ba_split_p[SYMBOL_TLSLDM] = false;
  ba_hi_relocs[SYMBOL_TLSLDM] = NULL;
  ba_lo_relocs[SYMBOL_TLSLDM] = "tls_ld(";

  ba_split_p[SYMBOL_DTPREL] = false;
  ba_hi_relocs[SYMBOL_DTPREL] = NULL;
  ba_lo_relocs[SYMBOL_DTPREL] = "tls_ldo(";

  ba_split_p[SYMBOL_GOTTPREL] = false;
  ba_hi_relocs[SYMBOL_GOTTPREL] = NULL;
  ba_lo_relocs[SYMBOL_GOTTPREL] = "tls_ie_got(";

  ba_split_p[SYMBOL_GOTTPABS] = false;
  ba_hi_relocs[SYMBOL_GOTTPABS] = NULL;
  ba_lo_relocs[SYMBOL_GOTTPABS] = "tls_ie_abs(";

  ba_split_p[SYMBOL_TPREL] = false;
  ba_hi_relocs[SYMBOL_TPREL] = NULL;
  ba_lo_relocs[SYMBOL_TPREL] = "tls_le(";

  ba_split_p[SYMBOL_FDPIC] = false;
  ba_hi_relocs[SYMBOL_FDPIC] = NULL;
  ba_lo_relocs[SYMBOL_FDPIC] = "got_fdesc(";

  ba_split_p[SYMBOL_FDPIC_LOCAL] = false;
  ba_hi_relocs[SYMBOL_FDPIC_LOCAL] = NULL;
  ba_lo_relocs[SYMBOL_FDPIC_LOCAL] = "got_fdesc_val(";
}

/* Implement CONDITIONAL_REGISTER_USAGE.  */
static void
ba_conditional_register_usage (void)
{
  int i;
  unsigned int j;

  if (ba_abi_level == 4)
    {
      fixed_regs[THREAD_POINTER_REGNUM] = 1;
      call_used_regs[THREAD_POINTER_REGNUM] = 1;
    }

  if (ba_abi_level < 3)
    {
      /* Use r3/r4 as a return register. */
      call_used_regs[GP_ARG_RETURN_ABI1] = 1;
      call_used_regs[GP_ARG_RETURN_ABI1+1] = 1;
    }

  if (ba_abi_level < 2)
    {
      /* Use interleaved call used and call saved registers.  */
      for (i = GP_ARG_RETURN_ABI1+2; i <= LAST_BA_REGNUM; i++)
	call_used_regs[i] = i & 0x1;
    }
  else if (!TARGET_PICI)
    {
      /* XXX PIC reg should be non call-used reg.  */
      j = ABI_PIC_OFFSET_TABLE_REGNUM;
      fixed_regs[j] = call_used_regs[j] = 1;
    }

  j = PIC_OFFSET_TABLE_REGNUM;
  if (j != INVALID_REGNUM)
    fixed_regs[j] = call_used_regs[j] = 1;

  if (ba_section_threshold)
    {
      fixed_regs[GLOBAL_POINTER_REGNUM] = 1;
      call_used_regs [GLOBAL_POINTER_REGNUM] = 1;
    }

  /* Disable optional registers here.  */
  if (TARGET_SIXTEEN_REGS)
    {
      gcc_assert (LAST_BA_REGNUM == 15);
      for (i = LAST_BA_REGNUM + 1; i < MAC_REG; i++)
	fixed_regs[i] = call_used_regs[i] = 1;
    }

  /* Disable not-implemented registers here.  */
  j = MAC_REG;
  fixed_regs[j] = call_used_regs[j] = 1;
}

/* Functions to save and restore machine-specific function data.  */
static struct machine_function *
ba_init_machine_status (void)
{
  return ggc_cleared_alloc<machine_function> ();
}

/* Do anything needed before RTL is emitted for each function.  */
void ba_init_expanders (void)
{
  /* Arrange to initialize and mark the machine per-function status.  */
  init_machine_status = ba_init_machine_status;
}

/* Select a format to encode pointers in exception handling data.  CODE
   is 0 for data, 1 for code labels, 2 for function pointers.  GLOBAL is
   true if the symbol may be affected by dynamic relocations.  */

int
ba_asm_preferred_eh_data_format (int code ATTRIBUTE_UNUSED, int global)
{
  if (flag_pic)
    {
      int type = DW_EH_PE_sdata4;
      return (global ? DW_EH_PE_indirect : 0) | DW_EH_PE_pcrel | type;
    }
  return DW_EH_PE_absptr;
}

/* Classify symbol X, which must be a SYMBOL_REF.  */

static enum ba_symbol_type
ba_classify_symbol (rtx x)
{
  if (ba_tls_symbol_p (x))
    return SYMBOL_TLS;

  if (TARGET_FDPIC && ba_func_ref_p (x))
    return SYMBOL_REF_LOCAL_P (x) ? SYMBOL_FDPIC_LOCAL : SYMBOL_FDPIC;

  if (flag_pic)
    return SYMBOL_GOTOFF;

  if (GET_CODE (x) == LABEL_REF)
    return SYMBOL_GENERAL;

  gcc_assert (GET_CODE (x) == SYMBOL_REF);

  if (CONSTANT_POOL_ADDRESS_P (x))
    {
      if (GET_MODE_SIZE (get_pool_mode (x)) <= ba_section_threshold)
	return SYMBOL_SMALL_DATA;

      return SYMBOL_GENERAL;
    }

  if (SYMBOL_REF_SMALL_P (x))
    return SYMBOL_SMALL_DATA;

  return SYMBOL_GENERAL;
}

/* Split X into a base and a constant offset, storing them in *BASE
   and *OFFSET respectively.  */

static void
ba_split_const (rtx x, rtx *base, HOST_WIDE_INT *offset)
{
  *offset = 0;

  if (GET_CODE (x) == CONST)
    x = XEXP (x, 0);

  if (GET_CODE (x) == PLUS && GET_CODE (XEXP (x, 1)) == CONST_INT)
    {
      *offset += INTVAL (XEXP (x, 1));
      x = XEXP (x, 0);
    }
  *base = x;
}

/* Return true if SYMBOL is a SYMBOL_REF and OFFSET + SYMBOL points
   to the same object as SYMBOL.  */

static bool
ba_offset_within_object_p (rtx symbol, HOST_WIDE_INT offset)
{
  if (GET_CODE (symbol) != SYMBOL_REF)
    return false;

  if (CONSTANT_POOL_ADDRESS_P (symbol)
      && offset >= 0
      && offset < (int) GET_MODE_SIZE (get_pool_mode (symbol)))
    return true;

  if (SYMBOL_REF_DECL (symbol) != 0
      && offset >= 0
      && offset < int_size_in_bytes (TREE_TYPE (SYMBOL_REF_DECL (symbol))))
    return true;

  return false;
}

/* Return true if X is a symbolic constant that can be calculated in
   the same way as a bare symbol.  If it is, store the type of the
   symbol in *SYMBOL_TYPE.  */

bool
ba_symbolic_constant_p (rtx x, enum ba_symbol_type *symbol_type)
{
  HOST_WIDE_INT offset;

  ba_split_const (x, &x, &offset);
  if (UNSPEC_ADDRESS_P (x))
    {
      *symbol_type = UNSPEC_ADDRESS_TYPE (x);
      x = UNSPEC_ADDRESS (x);
    }
  else if (got_operand (x, VOIDmode))
    {
      *symbol_type = ba_classify_symbol (x);
      if (*symbol_type == SYMBOL_TLS
	  || *symbol_type == SYMBOL_FDPIC
	  || *symbol_type == SYMBOL_FDPIC_LOCAL)
	return false;
    }
  else
    return false;

  if (offset == 0)
    return true;

  /* Check whether a nonzero offset is valid for the underlying
     relocations.  */
  switch (*symbol_type)
    {
    case SYMBOL_GENERAL:
      return true;

    case SYMBOL_SMALL_DATA:
      /* Make sure that the offset refers to something within the
	 underlying object.  This should guarantee that the final
	 GP-relative offset is within the 16-bit limit.  */
      return ba_offset_within_object_p (x, offset);

    case SYMBOL_GOTOFF:
    case SYMBOL_TLSGD:
    case SYMBOL_TLSLDM:
    case SYMBOL_TPREL:
    case SYMBOL_GOTTPREL:
    case SYMBOL_GOTTPABS:
    case SYMBOL_DTPREL:
    case SYMBOL_TLS:
    case SYMBOL_FDPIC:
    case SYMBOL_FDPIC_LOCAL:
      return false;
    }
  gcc_unreachable ();
}

/* Return true if X is a symbolic constant whose value is not split
   into separate relocations.  */

bool
ba_atomic_symbolic_constant_p (rtx x)
{
  enum ba_symbol_type type;
  return ba_symbolic_constant_p (x, &type) && !ba_split_p[type];
}

/* This function is used to implement REG_OK_FOR_BASE_P.  */

int
ba_regno_ok_for_base_p (int regno, int strict)
{
  if (regno >= FIRST_PSEUDO_REGISTER)
    {
      if (!strict)
	return true;
      regno = reg_renumber[regno];
    }

  /* These fake registers will be eliminated to either the stack or
     hard frame pointer, both of which are usually valid base registers.
     Reload deals with the cases where the eliminated form isn't valid.  */
  if (regno == ARG_POINTER_REGNUM || regno == FRAME_POINTER_REGNUM)
    return true;

  return (regno >= 0 && regno <= LAST_BA_REGNUM);
}

/* Return true if X is a valid base register for the given mode.
   Allow only hard registers if STRICT.  */

static bool
ba_valid_base_register_p (rtx x, int strict)
{
  if (!strict && GET_CODE (x) == SUBREG)
    x = SUBREG_REG (x);

  return (REG_P (x) && ba_regno_ok_for_base_p (REGNO (x), strict));
}

/* Return true if symbols of type SYMBOL_TYPE can directly address a value
   with mode MODE.  This is used for both symbolic and LO_SUM addresses.  */

static bool
ba_symbolic_address_p (enum ba_symbol_type symbol_type,
		       enum machine_mode mode ATTRIBUTE_UNUSED)
{
  switch (symbol_type)
    {
    case SYMBOL_GENERAL:
      return true;

    case SYMBOL_SMALL_DATA:
      return true;

    case SYMBOL_GOTOFF:
      /* The address will have to be loaded from the GOT first.  */
      return false;

    case SYMBOL_TLS:
    case SYMBOL_TLSGD:
    case SYMBOL_TLSLDM:
    case SYMBOL_TPREL:
    case SYMBOL_GOTTPREL:
    case SYMBOL_GOTTPABS:
    case SYMBOL_DTPREL:
    case SYMBOL_FDPIC:
    case SYMBOL_FDPIC_LOCAL:
      return false;

    default:
      gcc_unreachable ();
    }
}

/* Return true if X is a valid address for machine mode MODE.  If it is,
   fill in INFO appropriately.  STRICT is true if we should only accept
   hard base registers.  */

static bool
ba_classify_address (struct ba_address_info *info, rtx x,
		     enum machine_mode mode, int strict)
{
  switch (GET_CODE (x))
    {
    case REG:
    case SUBREG:
      info->type = ADDRESS_REG;
      info->reg = x;
      info->offset = const0_rtx;
      return ba_valid_base_register_p (info->reg, strict);

    case PLUS:
      info->type = ADDRESS_REG;
      info->reg = XEXP (x, 0);
      info->offset = XEXP (x, 1);

      /* Prevent address offsets that can't be shifted.  We don't use b.[ls]d
       * or similar instructions, so in the event of a DImode or longer
       * operand, we load it using two b.lw instructions, which can offset any
       * % BITS_PER_WORD bytes. */
      if (GET_CODE (XEXP (x, 1)) == CONST_INT
	  && GET_MODE_SIZE (mode)
	  && (INTVAL (XEXP (x, 1)) % GET_MODE_SIZE (mode) % UNITS_PER_WORD))
	return false;

      return (ba_valid_base_register_p (info->reg, strict)
	      && (const_offset_operand (info->offset, VOIDmode)
		  || gottls_operand (info->offset, VOIDmode)));

    case LO_SUM:
      if (flag_pic)
	return false;

      info->type = ADDRESS_LO_SUM;
      info->reg = XEXP (x, 0);
      info->offset = XEXP (x, 1);
      return (ba_valid_base_register_p (info->reg, strict)
	      && ba_symbolic_constant_p (info->offset, &info->symbol_type)
	      && ba_symbolic_address_p (info->symbol_type, mode)
	      && ba_lo_relocs[info->symbol_type] != 0);

    case CONST_INT:
     /* Small-integer addresses don't occur very often, but they
	 are legitimate if r0 is a valid base register.  */
      info->type = ADDRESS_CONST_INT;

      /* Prevent address offsets that can't be shifted.  */
      if (GET_MODE_SIZE (mode)
	  && (INTVAL (x) % GET_MODE_SIZE (mode) % UNITS_PER_WORD))
	return false;

      return true;

    case CONST:
    case LABEL_REF:
    case SYMBOL_REF:
      /* No direct label reference may occur when building PIC code */
      if (flag_pic)
        return false;

      info->type = ADDRESS_SYMBOLIC;
      return (ba_symbolic_constant_p (x, &info->symbol_type)
	      && ba_symbolic_address_p (info->symbol_type, mode)
	      && !ba_split_p[info->symbol_type]);

    default:
      return false;
    }
}

/* This function is used to implement GO_IF_LEGITIMATE_ADDRESS.  It
   returns a nonzero value if X is a legitimate address for a memory
   operand of the indicated MODE.  STRICT is nonzero if this function
   is called during reload.  */

bool
ba_legitimate_address_p (machine_mode mode, rtx x, bool strict)
{
  struct ba_address_info addr;

  return ba_classify_address (&addr, x, mode, strict);
}

/* Copy VALUE to a register and return that register.  If new psuedos
   are allowed, copy it into a new register, otherwise use DEST.  */

static rtx
ba_force_temporary (rtx dest, rtx value)
{
  if (can_create_pseudo_p ())
    return force_reg (Pmode, value);
  else
    {
      emit_move_insn (copy_rtx (dest), value);
      return dest;
    }
}

/* Return a LO_SUM expression for ADDR.
   TEMP is used to load the high part into a register.  */

static rtx
ba_split_symbol (rtx temp, rtx addr)
{
  rtx high;

  high = ba_force_temporary (temp, gen_rtx_HIGH (Pmode, copy_rtx (addr)));

  return gen_rtx_LO_SUM (Pmode, high, addr);
}

/* Return a legitimate address for REG + OFFSET.
   TEMP is only needed when OFFSET is not a SMALL_INT.  */

static rtx
ba_add_offset (rtx temp, rtx reg, HOST_WIDE_INT offset)
{
  if (!SMALL_OPERAND (offset))
    {
      rtx high;

      high = GEN_INT (CONST_HIGH_PART (offset));
      offset = CONST_LOW_PART (offset);

      high = ba_force_temporary (temp, high);
      reg = ba_force_temporary (temp, gen_rtx_PLUS (Pmode, high, reg));
    }
  return plus_constant (Pmode, reg, offset);
}

/* Wrap symbol or label BASE in an UNSPEC address of type SYMBOL_TYPE,
   then add CONST_INT OFFSET to the result.  */

static rtx
ba_unspec_address_offset (rtx base, HOST_WIDE_INT offset,
			  enum ba_symbol_type symbol_type)
{
  base = gen_rtx_UNSPEC (Pmode, gen_rtvec (1, base),
			 UNSPEC_ADDRESS_FIRST + symbol_type);
  if (offset)
    base = gen_rtx_PLUS (Pmode, base, GEN_INT (offset));
  return gen_rtx_CONST (Pmode, base);
}

/* Return an UNSPEC address with underlying address ADDRESS and symbol
   type SYMBOL_TYPE.  */

static rtx
ba_unspec_address (rtx address, enum ba_symbol_type symbol_type)
{
  rtx base;
  HOST_WIDE_INT offset;

  ba_split_const (address, &base, &offset);
  return ba_unspec_address_offset (base, offset, symbol_type);
}

/* If OP is an UNSPEC address, return the address to which it refers,
   otherwise return OP itself.  */

static rtx
ba_strip_unspec_address (rtx op)
{
  rtx base, offset;

  split_const (op, &base, &offset);
  if (UNSPEC_ADDRESS_P (base))
    op = plus_constant (Pmode, UNSPEC_ADDRESS (base), INTVAL (offset));
  return op;
}

/* The __tls_get_attr symbol.  */
static rtx ba_tls_symbol;

/* Return an instruction sequence that calls __tls_get_addr.  SYM is
   the TLS symbol we are referencing and TYPE is the symbol type to use
   (either global dynamic or local dynamic).  RET is an RTX for the
   return value location.  */

static rtx_insn *
ba_call_tls_get_addr (rtx sym, enum ba_symbol_type type, rtx ret)
{
  rtx_insn *insn;
  rtx loc, r3, pic;

  r3 = gen_rtx_REG (Pmode, GP_ARG_MIN_REG);
  pic = gen_rtx_REG (Pmode, ABI_PIC_OFFSET_TABLE_REGNUM);

  if (!ba_tls_symbol)
    ba_tls_symbol = init_one_libfunc ("__tls_get_addr");

  loc = ba_unspec_address (sym, type);

  start_sequence ();

  emit_insn (gen_rtx_SET (r3,
			  gen_rtx_PLUS (Pmode, pic, loc)));

  insn = emit_call_insn (gen_call_value_ba (ret, ba_tls_symbol,
					    const0_rtx));
  RTL_CONST_CALL_P (insn) = 1;
  use_reg (&CALL_INSN_FUNCTION_USAGE (insn), r3);

  insn = get_insns ();

  end_sequence ();

  return insn;
}

/* Return a pseudo register that contains the current thread pointer.  */

static rtx
ba_get_tp (void)
{
  rtx tp;

  tp = gen_rtx_REG (Pmode, 2);
  return tp;
}

/* Generate the code to access LOC, a thread-local SYMBOL_REF, and return
   its address.  The return value will be both a valid address and a valid
   SET_SRC (either a REG or a LO_SUM).  */

static rtx
ba_legitimize_tls_address (rtx loc)
{
  rtx_insn *insn;
  rtx v0, tp, tmp1, tmp2, eqv;
  enum tls_model model;
  rtx pic, dest = gen_reg_rtx (Pmode);

  model = SYMBOL_REF_TLS_MODEL (loc);

  switch (model)
    {
    case TLS_MODEL_GLOBAL_DYNAMIC:
      v0 = gen_rtx_REG (Pmode, GP_ARG_RETURN_ABI3);
      insn = ba_call_tls_get_addr (loc, SYMBOL_TLSGD, v0);
      emit_libcall_block (insn, dest, v0, loc);
      break;

    case TLS_MODEL_LOCAL_DYNAMIC:
      v0 = gen_rtx_REG (Pmode, GP_ARG_RETURN_ABI3);
      insn = ba_call_tls_get_addr (loc, SYMBOL_TLSLDM, v0);
      tmp1 = gen_reg_rtx (Pmode);

      /* Attach a unique REG_EQUIV, to allow the RTL optimizers to
	 share the LDM result with other LD model accesses.  */
      eqv = gen_rtx_UNSPEC (Pmode, gen_rtvec (1, const0_rtx),
			    UNSPEC_TLS_LDM);
      emit_libcall_block (insn, tmp1, v0, eqv);
      emit_insn
	(ba_generate_bin_op_insn (PLUS, Pmode, dest, tmp1,
				  ba_unspec_address (loc, SYMBOL_DTPREL)));
      break;

    case TLS_MODEL_INITIAL_EXEC:
      tp = ba_get_tp ();
      tmp1 = gen_reg_rtx (Pmode);

      if (flag_pic)
	{
	  tmp2 = ba_unspec_address (loc, SYMBOL_GOTTPREL);
	  pic = gen_rtx_REG (Pmode, ABI_PIC_OFFSET_TABLE_REGNUM);
	}
      else
	{
	  tmp2 = ba_unspec_address (loc, SYMBOL_GOTTPABS);
	  pic = gen_rtx_REG (Pmode, 0);
	}

      emit_insn (gen_load_gotsi (tmp1, pic, tmp2));
      emit_insn (ba_generate_bin_op_insn (PLUS, Pmode, dest, tmp1, tp));
      break;

    case TLS_MODEL_LOCAL_EXEC:
      tp = ba_get_tp ();
      emit_insn
	(ba_generate_bin_op_insn (PLUS, Pmode, dest, tp,
				  ba_unspec_address (loc, SYMBOL_TPREL)));
      break;

    default:
      gcc_unreachable ();
    }
  return dest;
}

/* Generate the code to access LOC, a PIC SYMBOL_REF, and return
   its address.  The return value will be both a valid address and a valid
   SET_SRC (either a REG or a LO_SUM).  */

static rtx
ba_legitimize_pic_address (rtx loc)
{
  rtx picreg;

  loc = ba_unspec_address (loc, SYMBOL_GOTOFF);

  picreg = (TARGET_FDPIC
	    ? get_hard_reg_initial_val (SImode, FDPTR_REGNUM)
	    : pic_offset_table_rtx);

  loc = gen_rtx_PLUS (Pmode, picreg, loc);

  if (can_create_pseudo_p ())
    {
      rtx dest = gen_reg_rtx (Pmode);

      loc = gen_const_mem (Pmode, loc);

      emit_move_insn (dest, loc);
      return dest;
    }
  else
    return loc;
}

/* Generate the code to access LOC, a function reference, and return
   its function descriptor reference.  The return value will be both
   a valid address and a valid SET_SRC (either a REG or a LO_SUM).  */

static rtx
ba_legitimize_func_ref (rtx loc)
{
  enum ba_symbol_type symbol_type;
  rtx tmp, fdreg;
  rtx dest = gen_reg_rtx (Pmode);

  symbol_type = SYMBOL_REF_LOCAL_P (loc) ? SYMBOL_FDPIC_LOCAL : SYMBOL_FDPIC;

  tmp = ba_unspec_address (loc, symbol_type);
  fdreg = get_hard_reg_initial_val (SImode, FDPTR_REGNUM);

  if (SYMBOL_REF_LOCAL_P (loc))
    emit_insn (gen_set_fdreg_local (dest, fdreg, tmp));
  else
    emit_insn (gen_set_fdreg (dest, fdreg, tmp));
  return dest;
}

/* Try machine-dependent ways of modifying an illegitimate address
   to be legitimate.  If we find one, return the new, valid address.
   This macro is used in only one place: `memory_address' in explow.c.

   OLDX is the address as it was before break_out_memory_refs was called.
   In some cases it is useful to look at this to decide what needs to be done.

   It is always safe for this macro to do nothing.  It exists to recognize
   opportunities to optimize the output.  */

static rtx
ba_legitimize_address (rtx x, rtx oldx ATTRIBUTE_UNUSED,
		       enum machine_mode mode ATTRIBUTE_UNUSED)
{
  enum ba_symbol_type symbol_type;

  if (TARGET_FDPIC && ba_func_ref_p (x))
    return ba_legitimize_func_ref (x);

  if (ba_tls_symbol_p (x))
    return ba_legitimize_tls_address (x);

  if (flag_pic && got_operand (x, VOIDmode))
    return ba_legitimize_pic_address (x);

  /* See if the address can split into a high part and a LO_SUM.  */
  if (ba_symbolic_constant_p (x, &symbol_type)
      && ba_split_p[symbol_type])
    {
      /* We can get passed stuff like (plus (symbol_ref ) (const_int )) wich
       * is detected by ba_symbolic_constant_p as being a constant, but it's
       * not a valid immediate_operand, so stick a (const ) before it to make
       * it a valid immediate_operand. */
      if (! CONSTANT_P (x))
	x = gen_rtx_CONST (Pmode, x);

      return ba_split_symbol (0, x);
    }

  if (GET_CODE (x) == PLUS && GET_CODE (XEXP (x, 1)) == CONST_INT)
    {
      /* Handle REG + CONSTANT using ba_add_offset.  */
      rtx reg = XEXP (x, 0);

      if (!ba_valid_base_register_p (reg, 0))
	reg = copy_to_mode_reg (Pmode, reg);
      x = ba_add_offset (0, reg, INTVAL (XEXP (x, 1)));

      /* Legitimize address offsets that can't be shifted by
	 forcing the value into register.  */
      if (GET_CODE (x) == PLUS
	  && GET_CODE (XEXP (x, 1)) == CONST_INT
	  && GET_MODE_SIZE (mode)
	  && (INTVAL (XEXP (x, 1))
	      % GET_MODE_SIZE (mode) % UNITS_PER_WORD))
	x = force_reg (Pmode, x);

      return x;
    }

  return x;
}

/* Subroutine of ba_build_integer (with the same interface).
   Assume that the final action in the sequence should be a left shift.  */

static unsigned int
ba_build_shift (struct ba_integer_op *codes, HOST_WIDE_INT value)
{
  unsigned int i, shift;

  /* Shift VALUE right until its lowest bit is set.  Shift arithmetically
     since signed numbers are easier to load than unsigned ones.  */
  shift = 0;
  while ((value & 1) == 0)
    value /= 2, shift++;

  i = ba_build_integer (codes, value);
  codes[i].code = ASHIFT;
  codes[i].value = shift;
  return i + 1;
}

/* As for ba_build_shift, but assume that the final action will be
   an IOR or PLUS operation.  */

static unsigned int
ba_build_lower (struct ba_integer_op *codes, unsigned HOST_WIDE_INT value)
{
  unsigned HOST_WIDE_INT high;
  unsigned int i;

  high = value & ~(unsigned HOST_WIDE_INT) 0xffff;
  if (!MOVHI_OPERAND (high) && (value & 0x18000) == 0x18000)
    {
      i = ba_build_integer (codes, CONST_HIGH_PART (value));
      codes[i].code = PLUS;
      codes[i].value = CONST_LOW_PART (value);
    }
  else
    {
      i = ba_build_integer (codes, high);
      codes[i].code = IOR;
      codes[i].value = value & 0xffff;
    }
  return i + 1;
}

/* Fill CODES with a sequence of rtl operations to load VALUE.
   Return the number of operations needed.  */

static unsigned int
ba_build_integer (struct ba_integer_op *codes,
		  unsigned HOST_WIDE_INT value)
{
  if (SMALL_OPERAND (value)
      || SMALL_OPERAND_UNSIGNED (value)
      || MOVHI_OPERAND (value))
    {
      /* The value can be loaded with a single instruction.  */
      codes[0].code = UNKNOWN;
      codes[0].value = value;
      return 1;
    }
  else if ((value & 1) != 0 || MOVHI_OPERAND (CONST_HIGH_PART (value)))
    {
      /* Either the constant is a simple MOVHI/ORI combination or its
	 lowest bit is set.  We don't want to shift in this case.  */
      return ba_build_lower (codes, value);
    }
  else if ((value & 0xffff) == 0)
    {
      /* The constant will need at least three actions.  The lowest
	 16 bits are clear, so the final action will be a shift.  */
      return ba_build_shift (codes, value);
    }
  else
    {
      /* The final action could be a shift, add or inclusive OR.
	 Rather than use a complex condition to select the best
	 approach, try both ba_build_shift and ba_build_lower
	 and pick the one that gives the shortest sequence.
	 Note that this case is only used once per constant.  */
      struct ba_integer_op alt_codes[BA_MAX_INTEGER_OPS];
      unsigned int cost, alt_cost;

      cost = ba_build_shift (codes, value);
      alt_cost = ba_build_lower (alt_codes, value);
      if (alt_cost < cost)
	{
	  memcpy (codes, alt_codes, alt_cost * sizeof (codes[0]));
	  cost = alt_cost;
	}
      return cost;
    }
}

/* Move VALUE into register DEST.  */

static void
ba_move_integer (rtx dest, unsigned HOST_WIDE_INT value)
{
  struct ba_integer_op codes[BA_MAX_INTEGER_OPS];
  enum machine_mode mode;
  unsigned int i, cost;
  rtx x;

  mode = GET_MODE (dest);
  cost = ba_build_integer (codes, value);

  /* Apply each binary operation to X.  Invariant: X is a legitimate
     source operand for a SET pattern.  */
  x = GEN_INT (codes[0].value);
  for (i = 1; i < cost; i++)
    {
      if (can_create_pseudo_p ())
	x = force_reg (mode, x);
      else
	emit_move_insn (dest, x), x = dest;

      x = gen_rtx_fmt_ee (codes[i].code, mode, x, GEN_INT (codes[i].value));
    }

  emit_insn (gen_rtx_SET (dest, x));
}

/* Subroutine of ba_legitimize_move.  Move constant SRC into register
   DEST given that SRC satisfies immediate_operand but doesn't satisfy
   move_operand.  */

static bool
ba_legitimize_const_move (rtx dest, rtx src)
{
  rtx base;
  HOST_WIDE_INT offset;
  enum ba_symbol_type symbol_type;

  /* Split moves of big integers into smaller pieces.  */
  if (GET_CODE (src) == CONST_INT)
    {
      ba_move_integer (dest, INTVAL (src));
      return true;
    }

  if (GET_CODE (src) == CONST_DOUBLE && !CONST_DOUBLE_HIGH (src))
    {
      ba_move_integer (dest, CONST_DOUBLE_LOW(src));
      return true;
    }

  /* Valid CONST_DOUBLE constants can be moved
     directly into the register.  */
  if (GET_CODE (src) == CONST_DOUBLE)
    {
      emit_move_insn (dest, src);
      return true;
    }

  /* See if the symbol can be split.  */
  if (ba_symbolic_constant_p (src, &symbol_type)
      && ba_split_p[symbol_type])
    {
      emit_move_insn (dest, ba_split_symbol (dest, src));
      return true;
    }

  /* If we have (const (plus symbol offset)), load the symbol first
     and then add in the offset.  */
  ba_split_const (src, &base, &offset);
  if (offset != 0)
    {
      if (!can_create_pseudo_p () && !SMALL_OPERAND (offset))
	return false;

      base = ba_force_temporary (dest, base);
      emit_move_insn (dest, ba_add_offset (0, base, offset));
    }
  else
    emit_move_insn (dest, base);

  return true;
}

/* If (set DEST SRC) is not a valid instruction, emit an equivalent
   sequence that is valid.  */

bool
ba_legitimize_move (enum machine_mode mode, rtx dest, rtx src)
{
  if (!register_operand (dest, mode) && !reg_or_0_operand (src, mode))
    {
      emit_move_insn (dest, force_reg (mode, src));
      return true;
    }

  if (TARGET_FDPIC && ba_func_ref_p (src))
    {
      emit_move_insn (dest, ba_legitimize_func_ref (src));
      return true;
    }

  /* Generate the appropriate access sequences for TLS symbols.  */
  if (ba_tls_symbol_p (src))
    {
      emit_move_insn (dest, ba_legitimize_tls_address (src));
      return true;
    }

  if (flag_pic && got_operand (src, VOIDmode))
    {
      emit_move_insn (dest, ba_legitimize_pic_address (src));
      return true;
    }

  /* We need to deal with constants that would be legitimate
     immediate_operands but not legitimate move_operands.  */
  if (CONSTANT_P (src) && !move_operand (src, mode))
    return ba_legitimize_const_move (dest, src);

  return false;
}

static rtx
ba_generate_bin_op_insn(enum rtx_code code, enum machine_mode mode, rtx dst,
                        rtx src1, rtx src2)
{
  rtx insn;

  insn = gen_rtx_SET (dst, gen_rtx_fmt_ee (code, mode, src1, src2));

  return insn;
}

/* Choose the section to use for the constant rtx expression X that has
   mode MODE.  */

static section *
ba_select_rtx_section (enum machine_mode mode,
		       rtx x ATTRIBUTE_UNUSED,
		       unsigned HOST_WIDE_INT align)
{
  if (TARGET_EMBEDDED)
    return mergeable_constant_section (mode, align, 0);

  /* For hosted applications, always put constants in small data if
     possible, as this gives the best performance.  */
  /* ??? Consider using mergeable small data sections.  */
  else if (ba_section_threshold
	   && GET_MODE_SIZE (mode) <= ba_section_threshold)
    return get_named_section (NULL, ".sdata", 0);
  else
    return mergeable_constant_section (mode, align, 0);
}

/* Implement TARGET_IN_SMALL_DATA_P.  Return true if it would be safe to
   access DECL using _gprel(...)(r31).  */

static bool
ba_in_small_data_p (const_tree decl)
{
  HOST_WIDE_INT size;

  if (TREE_CODE (decl) == STRING_CST || TREE_CODE (decl) == FUNCTION_DECL)
    return false;

  if (TREE_CODE (decl) == VAR_DECL && DECL_SECTION_NAME (decl) != 0)
    {
      const char *name;

      /* Reject anything that isn't in a known small-data section.  */
      name = DECL_SECTION_NAME (decl);
      if (strcmp (name, ".sdata") != 0 && strcmp (name, ".sbss") != 0)
	return false;

      /* If a symbol is defined externally, the assembler will use the
	 usual -G rules.  */
      return true;
    }
  else if (TARGET_EMBEDDED)
    {
      /* Don't put constants into the small data section: we want them
	 to be in ROM rather than RAM.  */
      if (TREE_CODE (decl) != VAR_DECL)
	return false;

      if (TREE_READONLY (decl)
	  && !TREE_SIDE_EFFECTS (decl)
	  && (!DECL_INITIAL (decl) || TREE_CONSTANT (DECL_INITIAL (decl))))
	return false;
    }

  size = int_size_in_bytes (TREE_TYPE (decl));
  return (size > 0 && size <= ba_section_threshold);
}

/* Return true if X is a small data address
   that can be rewritten as a LO_SUM.  */

static bool
ba_rewrite_small_data_p (rtx x)
{
  enum ba_symbol_type symbol_type;

  return (ba_symbolic_constant_p (x, &symbol_type)
	  && symbol_type == SYMBOL_SMALL_DATA);
}


/* A ba_for_each_rtx callback for ba_small_data_pattern_p.  */

static int
ba_small_data_pattern_1 (rtx *loc, void *data ATTRIBUTE_UNUSED)
{
  if (GET_CODE (*loc) == LO_SUM)
    return -1;
  /* All calls are either pc-relative or absolute register addressed, so there
   * is nothing that can be referenced via the global pointer there. */
  if (GET_CODE (*loc) == CALL)
    return -1;
  /* The inner (mem ) expression would be the one to get recoded, but that
   * one can not have a base register, so just avoid recoding these expressions
   */
  if (GET_CODE (*loc) == MEM && GET_CODE (XEXP (*loc, 0)) == MEM)
    return -1;

  return ba_rewrite_small_data_p (*loc);
}

/* Return true if OP refers to small data symbols directly,
   not through a LO_SUM.  */

bool
ba_small_data_pattern_p (rtx op)
{
  return ba_for_each_rtx (&op, ba_small_data_pattern_1, 0);
}

/* A ba_for_each_rtx callback, used by ba_rewrite_small_data.  */

static int
ba_rewrite_small_data_1 (rtx *loc, void *data ATTRIBUTE_UNUSED)
{
  if (ba_rewrite_small_data_p (*loc))
    *loc = gen_rtx_LO_SUM (Pmode,
			   gen_rtx_REG (SImode, GLOBAL_POINTER_REGNUM),
			   *loc);

  if (GET_CODE (*loc) == LO_SUM)
    return -1;

  return 0;
}

/* If possible, rewrite OP so that it refers to small data using
   explicit relocations.  */

rtx
ba_rewrite_small_data (rtx op)
{
  op = copy_insn (op);
  ba_for_each_rtx (&op, ba_rewrite_small_data_1, 0);
  return op;
}

/* Given FROM and TO register numbers, say whether this elimination is
   allowed.  If stack alignment is needed, we can only replace argument
   pointer with hard frame pointer, or replace frame pointer with stack
   pointer.  Otherwise, frame pointer elimination is automatically
   handled and all other eliminations are valid.  */

static bool
ba_can_eliminate (const int from ATTRIBUTE_UNUSED, const int to)
{
  switch (to)
    {
    case STACK_POINTER_REGNUM:
      return !frame_pointer_needed;

    case HARD_FP_REGNUM_ABI1:
      return ba_abi_level == 1;

    case HARD_FP_REGNUM_FRAME_ABI4:
      return (ba_abi_level != 1
	      && ba_abi_level == 4
	      && !(flag_omit_frame_pointer && !TARGET_SIXTEEN_REGS));

    case HARD_FP_REGNUM_FRAME:
      return (ba_abi_level != 1
	      && ba_abi_level != 4
	      && !(flag_omit_frame_pointer && !TARGET_SIXTEEN_REGS));

    case HARD_FP_REGNUM_NO_FRAME:
      return (ba_abi_level != 1
	      && (flag_omit_frame_pointer && !TARGET_SIXTEEN_REGS));
    default:
      return true;
    }
}

/* Return the offset between two registers, one to be eliminated,
   and the other its replacement, at the start of a routine.  */

HOST_WIDE_INT
ba_initial_elimination_offset (int from, int to)
{
  struct ba_frame frame;
  ba_compute_frame_layout (&frame);

  if (from == ARG_POINTER_REGNUM
      && (to == HARD_FP_REGNUM_ABI1
	  || to == HARD_FP_REGNUM_FRAME
	  || to == HARD_FP_REGNUM_FRAME_ABI4
	  || to == HARD_FP_REGNUM_NO_FRAME))
    return frame.hard_frame_pointer_offset;
  else if (from == FRAME_POINTER_REGNUM
	   && (to == HARD_FP_REGNUM_ABI1
	       || to == HARD_FP_REGNUM_FRAME
	       || to == HARD_FP_REGNUM_FRAME_ABI4
	       || to == HARD_FP_REGNUM_NO_FRAME))
    return frame.hard_frame_pointer_offset - frame.frame_pointer_offset;
  else
    {
      gcc_assert (to == STACK_POINTER_REGNUM);

      if (from == ARG_POINTER_REGNUM)
	return frame.stack_pointer_offset;

      gcc_assert (from == FRAME_POINTER_REGNUM);
      return frame.stack_pointer_offset - frame.frame_pointer_offset;
    }
}

/* Return true if N is a possible register number of function value.  */
static bool
ba_function_value_regno_p (const unsigned int regno)
{
  unsigned int ret_regno
    = (ba_abi_level >= 3) ? GP_ARG_RETURN_ABI3 : GP_ARG_RETURN_ABI1;

  return regno == ret_regno;
}

/* Define how to find the value returned by a library function
   assuming the value has mode MODE.  */
rtx
ba_libcall_value (enum machine_mode mode)
{
  int ret_regno
    = (ba_abi_level >= 3) ? GP_ARG_RETURN_ABI3 : GP_ARG_RETURN_ABI1;

  return gen_rtx_REG (mode, ret_regno);
}

static rtx
ba_function_value (const_tree valtype, const_tree func,
		   bool outgoing ATTRIBUTE_UNUSED)
{
  enum machine_mode mode;
  int unsignedp;
  int ret_regno
    = (ba_abi_level >= 3) ? GP_ARG_RETURN_ABI3 : GP_ARG_RETURN_ABI1;

  mode = TYPE_MODE (valtype);
  unsignedp = TYPE_UNSIGNED (valtype);

  /* Since we define TARGET_PROMOTE_FUNCTION_RETURN that returns
     true, we must promote the mode just as PROMOTE_MODE does.  */
  mode = promote_function_mode (valtype, mode, &unsignedp, func, 1); 

  return gen_rtx_REG (mode, ret_regno);
}
 
/* Compute full frame size and layout.  SIZE is the size of the
   functions local variables.  Store information in FRAME_INFO and
   return total size of stack frame.  */

static void
ba_compute_frame_layout (struct ba_frame *frame)
{
  HOST_WIDE_INT args_size;
  HOST_WIDE_INT vars_size;

  HOST_WIDE_INT current_offset;

  bool use_leaf = true;

  int last_saved_regno = -1;
  int regno;

  frame->pretend_size = STACK_ALIGN (crtl->args.pretend_args_size);

  current_offset = frame->pretend_size;

  /* Outgoing arguments area can be skipped if we eliminated
     all the function calls as dead code. This is however
     impossible when function calls alloca.  */
  if (!crtl->is_leaf || cfun->calls_alloca)
    args_size = crtl->outgoing_args_size;
  else
    args_size = 0;

  current_offset += args_size;

  /* Save local variables after possible outgoing arguments.  */
  vars_size = BA_ALIGN (get_frame_size(), UNITS_PER_WORD);
  current_offset += vars_size;

  frame->nregs = 0;
  frame->reg_mask = 0;

  /* Save call-saved registers after local variables */
  for (regno = 0; regno <= LAST_BA_REGNUM; regno++)
    if (ba_save_reg_p (regno))
      {
	frame->nregs++;
	frame->reg_mask |= (1 << regno);
	current_offset += UNITS_PER_WORD;

	last_saved_regno = regno;
      }

  if (flag_pic && !(TARGET_FDPIC || TARGET_PICI)
      && df_regs_ever_live_p (PIC_OFFSET_TABLE_REGNUM))
    {
      frame->nregs++;
      frame->reg_mask |= (1 << PIC_OFFSET_TABLE_REGNUM);
      current_offset += UNITS_PER_WORD;

      if (!(frame->reg_mask & (1 << LINK_REGNUM)))
        {
          frame->nregs++;
          frame->reg_mask |= (1 << LINK_REGNUM);
          current_offset += UNITS_PER_WORD;
        }

      if(last_saved_regno < LINK_REGNUM)
        last_saved_regno = LINK_REGNUM;

      use_leaf = false;
    }

  /* If one or more registers are to be saved, handle leaf functions
     as non-leaf for TARGET_ENTRI with -Os. Fake the save of a link
     register to force usage of entri/reti instructions.  */
  if (TARGET_ENTRI && crtl->is_leaf
      && optimize_size && frame->nregs)
    {
      use_leaf = false;

      if (! (frame->reg_mask & (1 << LINK_REGNUM)))
	{
	  frame->nregs++;
	  frame->reg_mask |= (1 << LINK_REGNUM);
	  current_offset += UNITS_PER_WORD;
	}
    }

  /* If optimizing for size, fill holes in the saved register
     sequence to emit more entri/reti instructions.  */
  if (TARGET_ENTRI && optimize_size)
    for (regno = LINK_REGNUM; regno < last_saved_regno; regno++)
      if (! (frame->reg_mask & (1 << regno)))
	{
	  frame->nregs++;
	  frame->reg_mask |= (1 << regno);
	  current_offset += UNITS_PER_WORD;
	}

  /* If this function calls eh_return, we must also
     save and restore the EH data registers.  */
  if (crtl->calls_eh_return)
    {
      unsigned i;
      for (i = 0; ; i++)
	{
	  unsigned test = EH_RETURN_DATA_REGNO (i);
	  if (test == INVALID_REGNUM)
	    break;
	  frame->nregs++;
	  frame->reg_mask |= 1 << test;
	  current_offset += UNITS_PER_WORD;
	}

      /* We need to save the incoming return address if __builtin_eh_return
	 is being used to set a different return address.  */
      if (! (frame->reg_mask & (1 << LINK_REGNUM)))
	{
	  frame->nregs++;
	  frame->reg_mask |= (1 << LINK_REGNUM);
	  current_offset += UNITS_PER_WORD;
	}
    }

  if (frame->nregs % 2)
    current_offset += UNITS_PER_WORD;

  frame->total_size = STACK_ALIGN (current_offset);

  /* Handle leaf functions. Whole frame
     should fit in the red zone area.  */
  if (crtl->is_leaf && use_leaf
      && crtl->sp_is_unchanging
      && frame->total_size < ba_redzone_size - RED_ZONE_RESERVE
      && !crtl->args.pretend_args_size)
    {
      frame->use_red_zone = true;
      frame->stack_pointer_offset = 0;

      frame->gpr_offset = 0;
    }
  else
    {
      frame->use_red_zone = false;
      frame->stack_pointer_offset = frame->total_size -
                                    crtl->args.pretend_args_size;

      frame->gpr_offset = frame->total_size - frame->pretend_size;
    }

  frame->hard_frame_pointer_offset
    = frame->pretend_size - crtl->args.pretend_args_size;

  frame->frame_pointer_offset = frame->hard_frame_pointer_offset +
                                STACK_ALIGN (frame->nregs * UNITS_PER_WORD);
}


/* Return true if current function must save REGNO.  */

static bool
ba_save_reg_p (int regno)
{
  /* No need to save faked registers.  */
  if (regno == CC_FLAG
      || regno == ARG_POINTER_REGNUM
      || regno == FRAME_POINTER_REGNUM)
    return false;

  /* Check call-saved registers.  */
  if (!call_used_regs[regno] && df_regs_ever_live_p (regno))
    return true;

  /* Check frame pointer.  */
  if (regno == HARD_FRAME_POINTER_REGNUM && frame_pointer_needed)
    return true;

  /* Save link register due to _mcount call.  */
  if (regno == LINK_REGNUM && crtl->profile)
    return true;

#if 0
  if (flag_pic && !TARGET_PICI && regno == PIC_OFFSET_TABLE_REGNUM
      && df_regs_ever_live_p (regno))
    return true;
#endif

  return false;
}


/* Return memory index RTX.  */

static rtx
indexed_memory (rtx base, HOST_WIDE_INT disp)
{
  return gen_rtx_MEM (Pmode, gen_rtx_PLUS (Pmode, base, GEN_INT (disp)));
}

/* XXX: If there are register holes, it's still possible to use b.entri/b.reti
 * for all regs until the hole.. */
static bool
ba_can_generate_multireg_insn(struct ba_frame *frame)
{
  int last_saved_regno;
  int regno;

  /* b.entri/b.reti inherently adjusts stack pointer. Do not use it
     to restore registers in leaf functions.  */
  if (frame->use_red_zone)
    return false;

  /* b.entri/b.reti saves/restores link reg (r9).  */
  if (! (frame->reg_mask & (1 << LINK_REGNUM)))
    return false;

  /* Check frame->reg_mask register mask for holes.  */
  last_saved_regno = 0;
  for (regno = LINK_REGNUM; regno < FIRST_CALL_USED_REGNO; regno++)
    if (frame->reg_mask & (1 << regno))
      last_saved_regno = regno;
  for (regno = LINK_REGNUM; regno < last_saved_regno; regno++)
    if (! (frame->reg_mask & (1 << regno)))
      return false;

  return true;
}

/* Return RTL for multi-register save (b.entri) instruction when
   "prologue" is true and corresponding RTL for return with
   multi-reg restore (b.reti) instruction when prologue is false.

   adjust_sp returns additional bytes that have to be added/subtracted
   to the stack pointer.  */

static rtx
ba_generate_multireg_insn (struct ba_frame *frame, int *adjust_sp,
			   bool prologue, bool add_use)
{
  HOST_WIDE_INT adjust_size;
  int add_size;

  rtx par, elem;
  int vec_add = 0;

  int regno;
  int offset = 0;
  int nregs = 0;

  /* Only r9-rXX can be saved by entri & co., but r2 can also be saved in the
   * prologue.. */
  for(regno = LINK_REGNUM; regno <= LAST_BA_REGNUM; regno++)
    {
      if (!(frame->reg_mask & (1 << regno)))
        continue;
      nregs++;
    }

  /* Calculate additional frame size.  */
  add_size = (frame->total_size / UNITS_PER_WORD) - nregs -
             (frame->pretend_size / UNITS_PER_WORD);

  if (add_size > 0xff)
    {
      add_size = 0xff;
      *adjust_sp = (nregs + add_size) * UNITS_PER_WORD;
    }
  else
    *adjust_sp = 0;

  adjust_size = (add_size + nregs) * UNITS_PER_WORD;

  if (add_use)
    vec_add += 2;

  par = gen_rtx_PARALLEL (VOIDmode, rtvec_alloc (nregs + vec_add + 1));

  if (add_use)
    {
      XVECEXP (par, 0, 0) = ret_rtx;
      XVECEXP (par, 0, 1)
	= gen_rtx_USE (VOIDmode, gen_rtx_REG (SImode, LINK_REGNUM));
    }

  if (prologue)
    {
      elem = gen_rtx_SET (stack_pointer_rtx,
			  (gen_rtx_MINUS (Pmode, stack_pointer_rtx,
					  GEN_INT (adjust_size))));
      RTX_FRAME_RELATED_P (elem) = 1;

      XVECEXP (par, 0, vec_add) = elem;
    }
  else 
    XVECEXP (par, 0, vec_add)
      = gen_rtx_SET (stack_pointer_rtx,
		     (gen_rtx_PLUS (Pmode, stack_pointer_rtx,
				    GEN_INT (adjust_size))));

  for (regno = LINK_REGNUM; regno <= LAST_BA_REGNUM; regno++)
    {
      if (frame->reg_mask & (1 << regno))
	{
	  offset += UNITS_PER_WORD;
	  if (prologue)
	    {
	      elem = gen_rtx_SET (indexed_memory (stack_pointer_rtx, -offset),
				  gen_rtx_REG (SImode, regno));
	      RTX_FRAME_RELATED_P (elem) = 1;

	      XVECEXP (par, 0, ++vec_add) = elem;
	    }
	  else
	    XVECEXP (par, 0, ++vec_add) =
	      gen_rtx_SET (gen_rtx_REG (SImode, regno),
			   indexed_memory (stack_pointer_rtx, -offset));
	}
    }
  return par;
}

/* Return 1 if it is appropriate to emit 'b.reti' instructions in the
   body of a function. */

int
ba_can_use_return_insn_p (void)
{
  HOST_WIDE_INT add_size;
  struct ba_frame frame;

  int regno;
  int last_saved_regno;

  /* BA2 always emits contiditonal jump to the function end.
     Disable conditional returns to prevent tail calls.  */
  return 0;

  /* Prior to reloading, we can't tell how many registers
     must be saved, so return 0 then.  */
  if (!reload_completed)
    return 0;

  /* If stack adjustment is needed to store
     arguments on stack before prologue, return 0.  */
  if (crtl->args.pretend_args_size)
    return 0;

  ba_compute_frame_layout (&frame);

  /* b.reti inherently adjusts stack pointer. Do not use it
     to restore registers in leaf functions.  */
  if (frame.use_red_zone)
    return 0;

  /* Calculate additional frame size.  */
  add_size = (frame.total_size / UNITS_PER_WORD) - frame.nregs;
  if (add_size > 0xff)
    return 0;

  /* Check frame->reg_mask register mask for holes.  */
  last_saved_regno = 0;
  for (regno = LINK_REGNUM; regno < FIRST_CALL_USED_REGNO; regno++)
    if (frame.reg_mask & (1 << regno))
      last_saved_regno = regno;
  for (regno = LINK_REGNUM; regno < last_saved_regno; regno++)
    if (! (frame.reg_mask & (1 << regno)))
      return 0;

  return 1;
}

/* Value should be nonzero if functions must have frame pointers.
   Zero means the frame pointer need not be set up (and parms may
   be accessed via the stack pointer) in functions that seem suitable.  */

static bool
ba_frame_pointer_required (void)
{
  /* If the function contains dynamic stack allocations, we need to
     use the frame pointer to access the static parts of the frame.  */
  if (cfun->calls_alloca)
    return true;

  return false;
}

/* Emit b.reti/b.creti insn.  */

extern const char
*output_return (rtx * operands, int conditional)
{
  HOST_WIDE_INT add_size;
  rtx xoperands[2];

  struct ba_frame frame;

  ba_compute_frame_layout (&frame);

  gcc_assert (!frame.use_red_zone);

  /* Calculate additional frame size.  */
  add_size = (frame.total_size / UNITS_PER_WORD) - frame.nregs;

  gcc_assert (add_size >= 0 && add_size <= 0xff);

  xoperands[0] = GEN_INT (frame.nregs);
  xoperands[1] = GEN_INT (add_size);

  if (conditional)
    {
      enum rtx_code code = GET_CODE (operands[0]);

      if (code == EQ)
	output_asm_insn("b.cnreti \t%0,%1", xoperands);
      else
	output_asm_insn("b.creti  \t%0,%1", xoperands);
    }
  else
    output_asm_insn("b.reti   \t%0,%1", xoperands);

  return "";
}

/* Implement TARGET_ASM_FILE_START.  */

static void
ba_file_start (void)
{
  default_file_start ();

  fprintf (asm_out_file, "\t.abi %i\n", ba_abi_level);
}

/* Implementation of TARGET_ASM_INTEGER.  When using FD-PIC, we need to
   tell the assembler to generate pointers to function descriptors in
   some cases.  */

static bool
ba_assemble_integer (rtx value, unsigned int size, int aligned_p)
{
  if (TARGET_FDPIC && size == UNITS_PER_WORD
      && GET_CODE (value) == SYMBOL_REF
      && SYMBOL_REF_FUNCTION_P (value))
    {
      fputs ("\t.fdescptr\t", asm_out_file);
      output_addr_const (asm_out_file, value);
      fputc ('\n', asm_out_file);
      return true;
    }

  return default_assemble_integer (value, size, aligned_p);
}

static void
ba_output_function_prologue (FILE *f)
{
  struct ba_frame frame;

  ba_compute_frame_layout (&frame);

  asm_fprintf (f, "\t# args = %wd, pretend = %d\n",
	       crtl->args.size.to_constant (), crtl->args.pretend_args_size);

  asm_fprintf (f, "\t# frame = %wd, fp_needed = %d\n",
	       frame.total_size, frame_pointer_needed);

  asm_fprintf (f, "\t# fp_o: %wd, hfp_o: %wd, sp_o: %wd, gpr_o: %wd\n",
	       frame.frame_pointer_offset, frame.hard_frame_pointer_offset,
	       frame.stack_pointer_offset, frame.gpr_offset);

  asm_fprintf (f, "\t# nregs: %d, var_pretend_size: %d\n",
	       frame.nregs, cfun->machine->var_pretend_size);
}

/* Emit a frame related insn.  Same as emit_insn, but sets
   RTX_FRAME_RELATED_P to one.  */

static rtx_insn *
emit_frame_insn (rtx pattern)
{
  rtx_insn *insn = emit_insn (pattern);
  RTX_FRAME_RELATED_P (insn) = 1;
  return insn;
}

/* BA instructions load constants directly.  The vendor implementation
   returned here before its obsolete multi-instruction fallback. */
static rtx
ba_generate_const_val_insns (HOST_WIDE_INT value, int ATTRIBUTE_UNUSED)
{
  return GEN_INT (value);
}


static void
emit_low_reg_save (struct ba_frame *frame, int offset, rtx offset_rtx)
{
  int regno;

  if (!offset_rtx)
    {
      offset_rtx = ba_generate_const_val_insns (frame->total_size, 0);
      if (REG_P (offset_rtx))
        emit_frame_insn
          (gen_rtx_SET (offset_rtx,
		        gen_rtx_PLUS (Pmode, stack_pointer_rtx,
				      offset_rtx)));
    }

  for (regno = 0; regno < LINK_REGNUM; regno++)
    {
      if (!(frame->reg_mask & (1 << regno)))
        continue;

      offset += UNITS_PER_WORD;

      if (REG_P (offset_rtx))
        emit_frame_insn
	      (gen_rtx_SET (indexed_memory (offset_rtx,
                                            -offset - frame->pretend_size),
			    gen_rtx_REG (Pmode, regno)));
      else
        emit_frame_insn
	      (gen_rtx_SET (indexed_memory (stack_pointer_rtx,
					    frame->gpr_offset - offset),
			    gen_rtx_REG (Pmode, regno)));
    }
}

static void
prologue_setup_gp(struct ba_frame *frame)
{
  if (flag_pic && !(TARGET_PICI || TARGET_FDPIC)
      && df_regs_ever_live_p (PIC_OFFSET_TABLE_REGNUM))
    {
      rtx offset_rtx;

      set_gp_needed = true;
      emit_insn (gen_set_gp (pic_offset_table_rtx));
      offset_rtx = ba_generate_const_val_insns (frame->gpr_offset - 4, 1);
      if (REG_P (offset_rtx))
        {
          emit_insn (gen_rtx_SET (offset_rtx,
				  gen_rtx_PLUS (Pmode, offset_rtx,
						stack_pointer_rtx)));
	  emit_insn (gen_rtx_SET (gen_rtx_REG (Pmode, LINK_REGNUM),
				  gen_rtx_MEM (Pmode, offset_rtx)));
        }
      else
        emit_insn
	  (gen_rtx_SET (gen_rtx_REG (Pmode, LINK_REGNUM),
			indexed_memory (stack_pointer_rtx,
					frame->gpr_offset - 4)));
    }
}

/* Called after register allocation to add any instructions needed for
   the prologue.  Using a prologue insn is favored compared to putting
   all of the instructions in output_function_prologue(), since it
   allows the scheduler to intermix instructions with the saves of the
   caller saved registers.  In some cases, it might be necessary to
   emit a barrier instruction as the last insn to prevent such
   scheduling.  */

void
ba_expand_prologue (void)
{
  struct ba_frame frame;

  HOST_WIDE_INT adjust;

  rtx offset_rtx;

  ba_compute_frame_layout (&frame);

  adjust = frame.total_size;

  if (flag_stack_usage_info)
    cfun->su->static_stack_size = adjust;

  /* Generate stack pointer adjust sequence for non-leaf functions.  */
  if (adjust && !frame.use_red_zone)
   {
      if (TARGET_ENTRI)
	{
	  int adjust_sp;

	  /* Try to emit b.entri instruction.  */
          if (ba_can_generate_multireg_insn (&frame))
            {
              int offset = 0;
              int regno;

              /* Adjust the stack for our pushed arguments */
              if (crtl->args.pretend_args_size)
                  emit_frame_insn
                    (ba_generate_bin_op_insn (MINUS, Pmode, stack_pointer_rtx,
                                              stack_pointer_rtx,
                                              GEN_INT (frame.pretend_size)));

              /* Push variable arguments to stack.  */
              if (cfun->machine->var_pretend_size)
	        {
	          int nregs = cfun->machine->var_pretend_size / UNITS_PER_WORD;

	          int offset = frame.hard_frame_pointer_offset;
	          int regno;

	          for (regno = GP_ARG_MAX_REG - nregs + 1;
	               regno <= GP_ARG_MAX_REG;
	               regno++)
	            {
	              emit_frame_insn
		        (gen_rtx_SET (indexed_memory (stack_pointer_rtx,
					              offset),
			              gen_rtx_REG (Pmode, regno)));

	              offset += UNITS_PER_WORD;
	            }

		  /* Make sure nothing gets scheduled
		     into varags save area.  */
		  emit_insn (gen_blockage ());
	        }

	      offset_rtx = ba_generate_multireg_insn (&frame, &adjust_sp,
						      true, 0);
	      emit_frame_insn(offset_rtx);

	      /* Emit compensation code when frame adjustment
		 value was too big for b.entri insn.  */
	      if (adjust_sp)
		{
		  rtx adjust_rtx;

		  adjust_rtx =ba_generate_const_val_insns
		    (adjust - frame.pretend_size - adjust_sp, 0);

		  emit_frame_insn
                    (ba_generate_bin_op_insn (MINUS, Pmode, stack_pointer_rtx,
                                              stack_pointer_rtx, adjust_rtx));
		}

              /* Emit code to save registers r1-LINK_REGNUM */
              for (regno = LINK_REGNUM; regno <= LAST_BA_REGNUM; regno++)
	        {
	          if (!(frame.reg_mask & (1 << regno)))
	            continue;

	          offset += UNITS_PER_WORD;
                }
              emit_low_reg_save(&frame, offset, NULL);

	      if (frame_pointer_needed)
		{
		  offset_rtx = ba_generate_const_val_insns
                    (adjust - frame.pretend_size, 0);

                  
		  emit_frame_insn
		    (ba_generate_bin_op_insn (PLUS, Pmode,
                                              hard_frame_pointer_rtx,
                                              stack_pointer_rtx, offset_rtx));
		}

              prologue_setup_gp(&frame);
	      return;
	    }
	}

      offset_rtx = ba_generate_const_val_insns (adjust, 0);

      /* Update the stack pointer to reflect frame size.  */
      emit_frame_insn
        (ba_generate_bin_op_insn (MINUS, Pmode, stack_pointer_rtx,
                                  stack_pointer_rtx, offset_rtx));
    }
  /* Skip stack pointer adjust sequence for leaf functions.  */
  else if (frame.use_red_zone)
    offset_rtx = const0_rtx;
  else
    /* No frame needed.  */
    return;

  /* offset_rtx points to the top of frame.  */
  if (REG_P (offset_rtx))
    emit_frame_insn
      (ba_generate_bin_op_insn (PLUS, Pmode, offset_rtx, offset_rtx,
				stack_pointer_rtx));

  /* Push variable arguments to stack.  */
  if (cfun->machine->var_pretend_size)
    {
      int nregs = cfun->machine->var_pretend_size / UNITS_PER_WORD;

      int offset;
      int regno;

      if (REG_P (offset_rtx))
	offset = -(crtl->args.pretend_args_size);
      else
	offset = frame.total_size - cfun->machine->var_pretend_size;

      for (regno = GP_ARG_MAX_REG - nregs + 1;
           regno <= GP_ARG_MAX_REG;
           regno++)
        {
          if (REG_P (offset_rtx))
            {
              emit_frame_insn
	        (gen_rtx_SET (indexed_memory (offset_rtx, offset),
		              gen_rtx_REG (Pmode, regno)));
            }
          else
            {
              emit_frame_insn
	        (gen_rtx_SET (indexed_memory (stack_pointer_rtx, offset),
		              gen_rtx_REG (Pmode, regno)));
            }
          offset += UNITS_PER_WORD;
        }

      /* Make sure nothing gets scheduled into varags save area.  */
      emit_insn (gen_blockage());
    }

  /* Save call-saved registers.  */
  if (frame.nregs)
    {
      int offset = 0;
      int regno;

      for (regno = LINK_REGNUM; regno <= LAST_BA_REGNUM; regno++)
	{
	  if (!(frame.reg_mask & (1 << regno)))
	    continue;

	  offset += UNITS_PER_WORD;

	  if (REG_P (offset_rtx))
	    emit_frame_insn
	      (gen_rtx_SET (indexed_memory (offset_rtx,
                                            -offset - frame.pretend_size),
			    gen_rtx_REG (Pmode, regno)));
	  else
	    emit_frame_insn
	      (gen_rtx_SET (indexed_memory (stack_pointer_rtx,
					    frame.gpr_offset - offset),
			    gen_rtx_REG (Pmode, regno)));
	}
      emit_low_reg_save (&frame, offset, offset_rtx);
    }

  if (frame_pointer_needed)
    {
      if (frame.use_red_zone)
        emit_frame_insn
	  (gen_rtx_SET (hard_frame_pointer_rtx, stack_pointer_rtx));
      else if (REG_P (offset_rtx))
	emit_frame_insn
          (ba_generate_bin_op_insn (MINUS, Pmode, hard_frame_pointer_rtx,
                                    offset_rtx, GEN_INT (frame.pretend_size)));
      else
	emit_frame_insn
          (ba_generate_bin_op_insn (PLUS, Pmode, hard_frame_pointer_rtx,
                                    stack_pointer_rtx, 
				    GEN_INT (frame.total_size -
                                             frame.pretend_size)));
    }

  prologue_setup_gp(&frame);
}


static int
low_reg_restore (struct ba_frame *frame, int offset, rtx offset_rtx)
{
  int regno;

  if(!offset_rtx)
    {
      offset_rtx = ba_generate_const_val_insns (frame->total_size, 1);
      if (REG_P (offset_rtx))
        emit_insn
          (gen_rtx_SET (offset_rtx,
		        gen_rtx_PLUS (Pmode, stack_pointer_rtx,
				      offset_rtx)));
    }

  for (regno = LINK_REGNUM - 1; regno >= 0; regno--)
    {
      if (!(frame->reg_mask & (1 << regno)))
        continue;

      if (REG_P (offset_rtx))
        emit_insn
          (gen_rtx_SET (gen_rtx_REG (Pmode, regno),
		        indexed_memory (offset_rtx, -offset - frame->pretend_size)));
      else
        emit_insn
          (gen_rtx_SET (gen_rtx_REG (Pmode, regno),
		        indexed_memory (stack_pointer_rtx,
				        frame->gpr_offset - offset)));

      offset -= UNITS_PER_WORD;
    }

  return offset;
}

/* Called after register allocation to add any instructions needed for
   the epilogue.  Using an epilogue insn is favored compared to
   putting all of the instructions in output_function_epilogue(),
   since it allows the scheduler to intermix instructions with the
   restores of the caller saved registers.  In some cases, it might be
   necessary to emit a barrier instruction as the first insn to
   prevent such scheduling.  */

void
ba_expand_epilogue (int sibcall)
{
  struct ba_frame frame;

  HOST_WIDE_INT adjust;

  rtx offset_rtx;

  ba_compute_frame_layout (&frame);

  adjust = frame.total_size;

  /* Generate stack pointer adjust sequence for non-leaf functions.  */
  if (adjust && !frame.use_red_zone)
    {
      if (TARGET_ENTRI)
	{
	  int adjust_sp;
	  bool use_rtnei = (sibcall || crtl->args.pretend_args_size
			    || crtl->calls_eh_return);

	  /* Try to emit b.reti/b.rtnei instruction.  */
          if (ba_can_generate_multireg_insn (&frame))
            {
	      offset_rtx = ba_generate_multireg_insn (&frame, &adjust_sp,
						      false, !use_rtnei);

              /* Emit code to restore registers r1-LINK_REGNUM */
              low_reg_restore(&frame, frame.nregs * UNITS_PER_WORD, NULL);

	      /* Emit compensation code when frame adjustment
		 value was too big for b.reti insn.  */
	      if (adjust_sp)
		{
		  rtx adjust_rtx;

		  adjust_rtx = ba_generate_const_val_insns
		    (adjust - adjust_sp - frame.pretend_size, 1);

		  emit_insn
                    (ba_generate_bin_op_insn (PLUS, Pmode, stack_pointer_rtx,
                                              stack_pointer_rtx, adjust_rtx));
		}

	      if (use_rtnei)
		emit_insn (offset_rtx);
	      else
		emit_jump_insn (offset_rtx);

              if (crtl->args.pretend_args_size)
                emit_insn
                  (ba_generate_bin_op_insn (PLUS, Pmode, stack_pointer_rtx,
                                            stack_pointer_rtx, 
                                            GEN_INT (frame.pretend_size)));

	      if (use_rtnei)
		goto __exit_epilogue;
	      else
		return;
	    }
	}

      offset_rtx = ba_generate_const_val_insns (adjust, 1);
    }
  /* Skip stack pointer adjust sequence for leaf functions.  */
  else if (frame.use_red_zone)
    offset_rtx = const0_rtx;
  else
    {
      /* No frame needed.  */
      offset_rtx = const0_rtx;
	      goto __exit_epilogue;
	    }

	  /* offset_rtx points to the top of frame.  */
	  if (REG_P (offset_rtx))
	    emit_insn
              (ba_generate_bin_op_insn (PLUS, Pmode, offset_rtx,
                                        stack_pointer_rtx, offset_rtx));

	  /* Restore call-saved registers.  */
	  if (frame.nregs)
	    {
	      int offset = frame.nregs * UNITS_PER_WORD;
	      int regno;

	      /* Restore registers from last to first.  */
              offset = low_reg_restore(&frame, offset, offset_rtx);
	      for (regno = LAST_BA_REGNUM; regno >= LINK_REGNUM; regno--)
		{
		  if (!(frame.reg_mask & (1 << regno)))
		    continue;

		  if (REG_P (offset_rtx))
		    emit_insn
		      (gen_rtx_SET (gen_rtx_REG (Pmode, regno),
				    indexed_memory (offset_rtx, -offset - frame.pretend_size)));
		  else
		    emit_insn
		      (gen_rtx_SET (gen_rtx_REG (Pmode, regno),
				    indexed_memory (stack_pointer_rtx,
						    frame.gpr_offset - offset)));

		  offset -= UNITS_PER_WORD;
		}
	    }

  if (REG_P (offset_rtx))
    emit_insn (gen_rtx_SET (stack_pointer_rtx, offset_rtx));
  else
    {
      adjust = INTVAL(offset_rtx);

      if (adjust)
	{
	  offset_rtx = ba_generate_const_val_insns (adjust, 1);

	  emit_insn
            (ba_generate_bin_op_insn (PLUS, Pmode, stack_pointer_rtx,
                                      stack_pointer_rtx, offset_rtx));
	}
    }

__exit_epilogue:

  /* Add in the __builtin_eh_return stack adjustment.  */
   if (crtl->calls_eh_return)
     emit_insn
       (ba_generate_bin_op_insn (PLUS, Pmode, stack_pointer_rtx,
				 stack_pointer_rtx, EH_RETURN_STACKADJ_RTX));

  if (!sibcall)
    emit_jump_insn (gen_return_internal (gen_rtx_REG (Pmode, LINK_REGNUM)));
}

/* Print symbolic operand OP, which is part of a HIGH or LO_SUM.
   RELOCS is the array of relocations to use.  */

static void
print_operand_reloc (FILE *file, rtx op, const char **relocs)
{
  enum ba_symbol_type symbol_type;
  const char *p;

  if (!ba_symbolic_constant_p (op, &symbol_type)
      || relocs[symbol_type] == 0)
    output_operand_lossage ("invalid operand for relocation");

  fputs (relocs[symbol_type], file);
  output_addr_const (file, ba_strip_unspec_address (op));
  for (p = relocs[symbol_type]; *p != 0; p++)
    if (*p == '(')
      fputc (')', file);
}

static void
ba_print_operand (FILE * file, rtx x, int letter)
{
  if (letter == 'Q')
    {
      if (GET_CODE (x) == REG)
        fprintf (file, "%s", reg_names[REGNO (x) + (WORDS_BIG_ENDIAN ? 1 : 0)]);
      else
	gcc_unreachable ();
    }
  else if (letter == 'S')
    {
      if (GET_CODE (x) == REG)
        fprintf (file, "%s", reg_names[REGNO (x) + (WORDS_BIG_ENDIAN ? 0 : 1)]);
      else
	gcc_unreachable ();
    }
  else if (letter == 'H')
    {
      if (GET_CODE (x) == REG)
	fprintf (file, "%s", reg_names[REGNO (x) + 1]);
      else
	gcc_unreachable ();
    }
  else if (letter == 'C')
    {
      switch (GET_CODE (x))
	{
	case EQ:  fputs ("eq", file); break;
	case NE:  fputs ("ne", file); break;
	case GT:  fputs ("gts", file); break;
	case GE:  fputs ("ges", file); break;
	case LT:  fputs ("lts", file); break;
	case LE:  fputs ("les", file); break;
	case GTU: fputs ("gtu", file); break;
	case GEU: fputs ("geu", file); break;
	case LTU: fputs ("ltu", file); break;
	case LEU: fputs ("leu", file); break;
	default:
	  gcc_unreachable ();
	}
    }
  else if (letter == 'N')
    {
      switch (GET_CODE (x))
	{
	case EQ:  fputs ("ne", file); break;
	case NE:  fputs ("eq", file); break;
	case GT:  fputs ("les", file); break;
	case GE:  fputs ("lts", file); break;
	case LT:  fputs ("ges", file); break;
	case LE:  fputs ("gts", file); break;
	case GTU: fputs ("leu", file); break;
	case GEU: fputs ("ltu", file); break;
	case LTU: fputs ("geu", file); break;
	case LEU: fputs ("gtu", file); break;
	default:
	  gcc_unreachable ();
	}
    }
  else if (letter == 'D')
    {
      switch (GET_CODE (x))
	{
	case EQ:  fputs ("eq", file); break;
	case NE:  fputs ("ne", file); break;
	case GT:  fputs ("gt", file); break;
	case GE:  fputs ("ge", file); break;
	case LT:  fputs ("lt", file); break;
	case LE:  fputs ("le", file); break;
	default:
	  gcc_unreachable ();
	}
    }
  else if (letter == 'M')
    {
      switch (GET_CODE (x))
	{
	case EQ:  fputs ("ne", file); break;
	case NE:  fputs ("eq", file); break;
	case GT:  fputs ("le", file); break;
	case GE:  fputs ("lt", file); break;
	case LT:  fputs ("ge", file); break;
	case LE:  fputs ("gt", file); break;
	default:
	  gcc_unreachable ();
	}
    }
  else if (letter == '+')
    {
      if (ba_cmodel == CM_MEDIUM)
	fputs ("g", file);
    }
  else if (letter == 'w')
    switch (GET_CODE (XEXP (x, 0)))
      {
      case REG:
	break;

      case LO_SUM:
	fputs ("g", file);
	break;

      case PLUS:
	gcc_assert (GET_CODE (XEXP (XEXP (x, 0), 0)) == REG);

        if (GET_CODE (XEXP (XEXP (x, 0), 1)) != CONST_INT)
          break;

	if (ba_const_ok_for_letter (INTVAL(XEXP (XEXP (x, 0), 1)), 'J'))
	  break;

	if (ba_const_ok_for_letter (INTVAL(XEXP (XEXP (x, 0), 1)), 'I'))
	  {
	    fputs("g", file);
	    break;
	  }
	/* Other offsets need the long form.  */
	gcc_fallthrough ();

      default:
	fputs("w", file);
    }
  else if (letter == 'h')
    {
      if (GET_CODE (x) == HIGH)
	x = XEXP (x, 0);

      print_operand_reloc (file, x, ba_hi_relocs);
    }
  else if (letter == 'R')
    print_operand_reloc (file, x, ba_lo_relocs);
  else if (letter == 'P')
    {
      if(flag_pic && !SYMBOL_REF_LOCAL_P (x))
        {
          fputs ("plt(", file);
          output_addr_const (file, x);
          fputs (")", file);
        }
      else
        output_addr_const (file, x);
    }
  else if (letter == 'z' && x == CONST0_RTX (GET_MODE (x)))
    fputs (reg_names[0], file);
  else if (GET_CODE (x) == REG)
    fprintf (file, "%s", reg_names[REGNO (x)]);
  else if (GET_CODE (x) == MEM)
    output_address (GET_MODE (x), XEXP (x, 0));
  else
    output_addr_const (file, x);
}

static bool
ba_print_operand_punct_valid_p (unsigned char code)
{
  return (code == '%' || code == '+');
}

/* Print a memory operand whose address is ADDR.  */

static void
ba_print_operand_address (FILE *file, machine_mode, rtx x)
{
  struct ba_address_info addr;

  if (ba_classify_address (&addr, x, VOIDmode, true))
    switch (addr.type)
      {
      case ADDRESS_REG:
	ba_print_operand (file, addr.offset, 0);
	fprintf (file, "(%s)", reg_names[REGNO (addr.reg)]);
	break;

      case ADDRESS_LO_SUM:
	ba_print_operand (file, addr.offset, 'R');
	fprintf (file, "(%s)", reg_names[REGNO (addr.reg)]);
	break;

      case ADDRESS_CONST_INT:
	output_addr_const (file, x);
	fprintf (file, "(%s)", reg_names[0]);
	break;

      case ADDRESS_SYMBOLIC:
	fputc ('(', file);
	output_addr_const (file, x);
	fprintf (file, ")(%s)", reg_names[0]);
	break;

      default:
	output_operand_lossage ("invalid address type");
      }
}

static bool
ba_asm_output_addr_const_extra (FILE *file, rtx x)
{
  enum ba_symbol_type symbol_type;
  const char *p;

  if (!(ba_symbolic_constant_p (x, &symbol_type)
	&& ba_lo_relocs[symbol_type]))
    return false;

  fputs (ba_lo_relocs[symbol_type], file);
  output_addr_const (file, ba_strip_unspec_address (x));
  for (p = ba_lo_relocs[symbol_type]; *p != 0; p++)
    if (*p == '(')
      fputc (')', file);

  return true;
}

/* Return one word of double-word value OP, taking into account the fixed
   endianness of certain registers.  HIGH_P is true to select the high part,
   false to select the low part.  */

rtx
ba_subword (enum machine_mode outermode, rtx op, int high_p)
{
  unsigned int byte;
  enum machine_mode mode;

  mode = GET_MODE (op);
  if (mode == VOIDmode)
    mode = GET_MODE_WIDER_MODE (SImode).require ();

  byte = high_p ? UNITS_PER_WORD : 0;

  if (MEM_P (op))
    return ba_rewrite_small_data (adjust_address (op, outermode, byte));
 
  return simplify_gen_subreg (outermode, op, mode, byte);
}

/* Split a 64-bit move from SRC to DEST.  */

void
ba_split_64bit_move (rtx dest, rtx src)
{
  /* The operation can be split into two normal moves.  Decide in
     which order to do them.  */
  rtx low_dest;

  low_dest = ba_subword (word_mode, dest, 0);
  if (REG_P (low_dest)
      && reg_overlap_mentioned_p (low_dest, src))
    {
      emit_move_insn (ba_subword (word_mode, dest, 1),
		      ba_subword (word_mode, src, 1));
      emit_move_insn (low_dest, ba_subword (word_mode, src, 0));
    }
  else
    {
      emit_move_insn (low_dest, ba_subword (word_mode, src, 0));
      emit_move_insn (ba_subword (word_mode, dest, 1),
		      ba_subword (word_mode, src, 1));
    }
}

/* Generate assembler code for negdi2 pattern.  */

const char *
ba_output_neg_double (rtx * operands)
{
  if (GET_CODE (operands[1]) == CONST_INT)
    {
      output_asm_insn ("\tb.addi  \t%Q0,r0,%n1", operands);

      if (INTVAL (operands[1]) < 0)
	output_asm_insn ("\tb.addc  \t%S0,%S1,r0", operands);
      else
	output_asm_insn ("\tb.addci \t%S0,%S1,-1", operands);
    }
  else
    {
      output_asm_insn ("\tb.sub   \t%Q0,r0,%Q1", operands);
      output_asm_insn ("\tb.subb  \t%S0,r0,%S1", operands);
    }

  return ""; 
}

/* Generate assembler code for adddi3 pattern.  */

const char *
ba_output_add_double (rtx * operands)
{
  if (GET_CODE (operands[2]) == CONST_INT)
    {
      output_asm_insn ("\tb.addi  \t%Q0,%Q1,%2", operands);

      if (INTVAL (operands[2]) < 0)
	output_asm_insn ("\tb.addci \t%S0,%S1,-1", operands);
      else
	output_asm_insn ("\tb.addc  \t%S0,%S1,r0", operands);
    }
  else
    {
      output_asm_insn ("\tb.add   \t%Q0,%Q1,%Q2", operands);
      output_asm_insn ("\tb.addc  \t%S0,%S1,%S2", operands);
    }

  return ""; 
}

/* Generate assembler code for subdi3 pattern.  */

const char *
ba_output_sub_double (rtx * operands)
{
  if (GET_CODE (operands[2]) == CONST_INT)
    {
      output_asm_insn ("\tb.addi  \t%Q0,%Q1,%n2", operands);

      if (INTVAL (operands[2]) < 0)
	output_asm_insn ("\tb.addc  \t%S0,%S1,r0", operands);
      else
	output_asm_insn ("\tb.addci \t%S0,%S1,-1", operands);
    }
  else
    {
      output_asm_insn ("\tb.sub   \t%Q0,%Q1,%Q2", operands);
      output_asm_insn ("\tb.subb  \t%S0,%S1,%S2", operands);
    }
  return ""; 
}

/* Generate insn patterns to do a compare of OPERANDS.  */

static rtx
ba_expand_int_compare (enum rtx_code code, enum machine_mode mode,
		       rtx op0, rtx *op1)
{
  rtx tmp, cr;

  if (ba_compare_emitted)
    {
      tmp = gen_rtx_fmt_ee (code, mode, ba_compare_emitted, const0_rtx);
      ba_compare_emitted = NULL;

      return tmp;
    }

  /* BA2 has compare-and-branch instructions, try to emit those if possible */
  switch (code)
    {
    case EQ: case NE:
    case GE: case GEU:
    case GT: case GTU:
    case LE: case LEU:
    case LT: case LTU:
      if ((GET_CODE (*op1) == REG)
	  || (GET_CODE (*op1) == SUBREG
	      && GET_CODE (SUBREG_REG (*op1)) == REG)
	  || (GET_CODE (*op1) == CONST_INT
	      && (ba_const_ok_for_letter (INTVAL (*op1), 'P'))))
	{
	  /* Return the test that should be put into
	     conditional branch insn.  */
	  return gen_rtx_fmt_ee (code, mode, op0, *op1);
	}

    default:
      ;
    }

  /* Emit set flag instruction.  */
  cr = gen_rtx_REG (CCmode, CC_FLAG);

  tmp = gen_rtx_fmt_ee (code, CCmode, op0, *op1);
  tmp = emit_insn (gen_rtx_SET (cr, tmp));

  /* Return the test that should be put into the flags user.  */
  return gen_rtx_fmt_ee (NE, VOIDmode, cr, const0_rtx);
}

/* Emit the common code for setcc insn.  */

void
ba_expand_setcc (enum rtx_code code, rtx dest)
{
  rtx tmp;

  tmp = ba_expand_int_compare (code, SImode,
			       ba_compare_op0, &ba_compare_op1);
  emit_insn (gen_rtx_SET (dest, tmp));
}

const char *
output_setf (rtx * operands)
{
  enum rtx_code code = GET_CODE (operands[1]);

  if (code == EQ)
    return "b.snf   \t%0";
  else
    return "b.sf    \t%0";
}


/* Emit the common code for doing conditional branches.  */

void
ba_expand_branch (enum rtx_code code, rtx label)
{
  rtx tmp;

  tmp = ba_expand_int_compare (code, VOIDmode,
			       ba_compare_op0, &ba_compare_op1);
  tmp = gen_rtx_IF_THEN_ELSE (VOIDmode,
			      tmp,
			      gen_rtx_LABEL_REF (VOIDmode, label),
			      pc_rtx);
  emit_jump_insn (gen_rtx_SET (pc_rtx, tmp));
}

const char *
output_bf (rtx * operands)
{
  enum rtx_code code = GET_CODE (operands[1]);

  if (code == EQ)
    return "b.bnf   \t%l0";
  else
    return "b.bf    \t%l0";
}


/* Expand a conditional add: add op2 to op1 if the operand of the
   last comparison is nonzero/true.  */

int
ba_expand_addcc (rtx * operands)
{
  enum rtx_code cmpcode = GET_CODE (operands[1]);
  rtx ccr = gen_rtx_REG (CCmode, CC_FLAG);

  rtx tmp;

  ba_compare_op0 = XEXP (operands[1], 0);
  ba_compare_op1 = XEXP (operands[1], 1);

  if (!(register_operand (ba_compare_op0, SImode)
	&& arith_operand (ba_compare_op1, SImode)))
    return 0;

  tmp = gen_rtx_fmt_ee (cmpcode, CCmode, ba_compare_op0, ba_compare_op1);
  emit_insn (gen_rtx_SET (ccr, tmp));

  /* Generate the test that should be put into the flags user.  */
  tmp = gen_rtx_fmt_ee (NE, VOIDmode, ccr, const0_rtx);

  emit_insn (gen_cadd (operands[0], tmp,
		       operands[2], operands[3], ccr));
  return 1;
}

const char *
output_cadd (rtx * operands)
{
  enum rtx_code code = GET_CODE (operands[1]);

  if (code == EQ)
    switch (GET_CODE (operands[3]))
      {
      case REG:
	return "b.cnadd   \t%0,%2,%3";
      case CONST_INT:
	if (ba_const_ok_for_letter (INTVAL (operands[3]), 'P'))
	  return "b.cnaddi  \t%0,%2,%3";
	else
	  return "bw.cnaddi \t%0,%2,%3";
      default:
	gcc_unreachable ();
      }
  else
    switch (GET_CODE (operands[3]))
      {
      case REG:
	return "b.cadd    \t%0,%2,%3";
      case CONST_INT:
	if (ba_const_ok_for_letter (INTVAL (operands[3]), 'P'))
	  return "b.caddi   \t%0,%2,%3";
	else
	  return "bw.caddi \t%0,%2,%3";
      default:
	gcc_unreachable ();
      }
}

/* Expand a conditional move: move TRUE_COND to DEST if OP of the
   operands of the last comparison is nonzero/true, FALSE_COND if it
   is zero/false.  Return 0 if the hardware has no such operation.  */

int
ba_expand_cmove (rtx * operands)
{
  enum machine_mode mode = GET_MODE (operands[0]);
  enum rtx_code cmpcode = GET_CODE (operands[1]);
  rtx ccr = gen_rtx_REG (CCmode, CC_FLAG);

  rtx (*gen_cmov)(rtx, rtx, rtx, rtx, rtx);
  rtx tmp;

  ba_compare_op0 = XEXP (operands[1], 0);
  ba_compare_op1 = XEXP (operands[1], 1);

  if (!(register_operand (ba_compare_op0, SImode)
	&& arith_operand (ba_compare_op1, SImode)))
    return 0;

  /* This is very simple, but making the interface the same as in the
     FP case makes the rest of the code easier.  */
  tmp = gen_rtx_fmt_ee (cmpcode, CCmode, ba_compare_op0, ba_compare_op1);
  emit_insn (gen_rtx_SET (ccr, tmp));

  /* Generate the test that should be put into the flags user.  */
  tmp = gen_rtx_fmt_ee (NE, VOIDmode, ccr, const0_rtx);

  switch (mode)
    {
    case SImode: gen_cmov = gen_cmov_si; break;
    case HImode: gen_cmov = gen_cmov_hi; break;
    case QImode: gen_cmov = gen_cmov_qi; break;

    default:
      gcc_unreachable ();
    }

  emit_insn (gen_cmov (operands[0], tmp,
		       operands[2], operands[3], ccr));
  return 1;
}

const char *
output_cmov (rtx * operands)
{
  enum rtx_code code = GET_CODE (operands[1]);

  if (code == EQ)
    return "b.cmov  \t%0,%z3,%z2";	/* reversed */
  else
    return "b.cmov  \t%0,%z2,%z3";
}

int
load_multiple_sequence (rtx *operands, int nops, int *regs, int *base,
			HOST_WIDE_INT *load_offset)
{
  int unsorted_regs[8];
  HOST_WIDE_INT unsorted_offsets[8];
  int order[8];
  int base_reg = -1;
  int i;

  gcc_assert (nops >= 2 && nops <= 8);

  /* Loop over the operands and check that the memory references are
     suitable (i.e. immediate offsets from the same base register).  At
     the same time, extract the target register, and the memory
     offsets.  */
  for (i = 0; i < nops; i++)
    {
      rtx reg;
      rtx offset;

      /* Convert a subreg of a mem into the mem itself.  */
      if (GET_CODE (operands[nops + i]) == SUBREG)
	operands[nops + i] = alter_subreg (operands + (nops + i), true);

      gcc_assert (GET_CODE (operands[nops + i]) == MEM);

      /* Don't reorder volatile memory references; it doesn't seem worth
	 looking for the case where the order is ok anyway.  */
      if (MEM_VOLATILE_P (operands[nops + i]))
	return 0;

      offset = const0_rtx;

      if ((GET_CODE (reg = XEXP (operands[nops + i], 0)) == REG
	   || (GET_CODE (reg) == SUBREG
	       && GET_CODE (reg = SUBREG_REG (reg)) == REG))
	  || (GET_CODE (XEXP (operands[nops + i], 0)) == PLUS
	      && ((GET_CODE (reg = XEXP (XEXP (operands[nops + i], 0), 0))
		   == REG)
		  || (GET_CODE (reg) == SUBREG
		      && GET_CODE (reg = SUBREG_REG (reg)) == REG))
	      && (GET_CODE (offset = XEXP (XEXP (operands[nops + i], 0), 1))
		  == CONST_INT)))
	{
	  if (i == 0)
	    {
	      base_reg = REGNO (reg);
	      unsorted_regs[0] = (GET_CODE (operands[i]) == REG
				  ? REGNO (operands[i])
				  : REGNO (SUBREG_REG (operands[i])));
	      order[0] = 0;
	    }
	  else
	    {
	      if (base_reg != (int) REGNO (reg))
		/* Not addressed from the same base register.  */
		return 0;

	      unsorted_regs[i] = (GET_CODE (operands[i]) == REG
				  ? REGNO (operands[i])
				  : REGNO (SUBREG_REG (operands[i])));
	      if (unsorted_regs[i] < unsorted_regs[order[0]])
		order[0] = i;
	    }

	  /* If it overwrites the base register but isn't
	     the last insn in the list, then we can't do this.  */
	  if (i != nops - 1 && unsorted_regs[i] == base_reg)
	    return 0;

	  unsorted_offsets[i] = INTVAL (offset);
	}
      else
	/* Not a suitable memory address.  */
	return 0;
    }

  /* All the useful information has now been extracted from the
     operands into unsorted_regs and unsorted_offsets; additionally,
     order[0] has been set to the lowest numbered register in the
     list.  Sort the registers into order, and check that the memory
     offsets are ascending and adjacent.  */
  for (i = 1; i < nops; i++)
    {
      int j;

      order[i] = order[i - 1];
      for (j = 0; j < nops; j++)
	if (unsorted_regs[j] > unsorted_regs[order[i - 1]]
	    && (order[i] == order[i - 1]
		|| unsorted_regs[j] < unsorted_regs[order[i]]))
	  order[i] = j;

      /* Have we found a suitable register? if not, one must be used more
	 than once.  */
      if (order[i] == order[i - 1])
	return 0;

      /* Is the register number adjacent and ascending? */
      if (unsorted_regs[order[i]] != unsorted_regs[order[i - 1]] + 1)
	return 0;

      /* Is the memory address adjacent and ascending? */
      if (unsorted_offsets[order[i]] != unsorted_offsets[order[i - 1]] + 4)
	return 0;
    }

  if (base)
    {
      *base = base_reg;

      for (i = 0; i < nops; i++)
	regs[i] = unsorted_regs[order[i]];

      *load_offset = unsorted_offsets[order[0]];
    }

  if (!(unsorted_offsets[order[0]] & 0x03)
      && ba_const_ok_for_letter(unsorted_offsets[order[0]], 'J')) 
    return 1;

  return 0;
}

const char *
emit_ldm_seq (rtx *operands, int nops)
{
  int regs[8];
  int base_reg;
  HOST_WIDE_INT offset;
  char buf[100];
  int index;

  switch (load_multiple_sequence (operands, nops, regs, &base_reg, &offset))
    {
    case 1:
      strcpy (buf, "b.mlwz  \t");
      break;

    default:
      gcc_unreachable ();
    }

  switch (nops)
    {
     case 2: index = 0; break;
     case 3: index = 1; break;
     case 4: index = 2; break;
     case 8: index = 3; break;
     default:
       gcc_unreachable();
     }

  gcc_assert (!(offset & 0x03));

  sprintf (buf + strlen (buf), "%s," HOST_WIDE_INT_PRINT_DEC "(%s),%i",
	   reg_names[regs[0]], offset, reg_names[base_reg], index);

  output_asm_insn (buf, operands);
  return "";
}


int
store_multiple_sequence (rtx *operands, int nops, int *regs, int *base,
			 HOST_WIDE_INT * load_offset)
{
  int unsorted_regs[8];
  HOST_WIDE_INT unsorted_offsets[8];
  int order[8];
  int base_reg = -1;
  int i;

  gcc_assert (nops >= 2 && nops <= 8);

  /* Loop over the operands and check that the memory references are
     suitable (i.e. immediate offsets from the same base register).  At
     the same time, extract the target register, and the memory
     offsets.  */
  for (i = 0; i < nops; i++)
    {
      rtx reg;
      rtx offset;

      /* Convert a subreg of a mem into the mem itself.  */
      if (GET_CODE (operands[nops + i]) == SUBREG)
	operands[nops + i] = alter_subreg (operands + (nops + i), true);

      gcc_assert (GET_CODE (operands[nops + i]) == MEM);

      /* Don't reorder volatile memory references; it doesn't seem worth
	 looking for the case where the order is ok anyway.  */
      if (MEM_VOLATILE_P (operands[nops + i]))
	return 0;

      offset = const0_rtx;

      if ((GET_CODE (reg = XEXP (operands[nops + i], 0)) == REG
	   || (GET_CODE (reg) == SUBREG
	       && GET_CODE (reg = SUBREG_REG (reg)) == REG))
	  || (GET_CODE (XEXP (operands[nops + i], 0)) == PLUS
	      && ((GET_CODE (reg = XEXP (XEXP (operands[nops + i], 0), 0))
		   == REG)
		  || (GET_CODE (reg) == SUBREG
		      && GET_CODE (reg = SUBREG_REG (reg)) == REG))
	      && (GET_CODE (offset = XEXP (XEXP (operands[nops + i], 0), 1))
		  == CONST_INT)))
	{
	  if (i == 0)
	    {
	      base_reg = REGNO (reg);
	      unsorted_regs[0] = (GET_CODE (operands[i]) == REG
				  ? REGNO (operands[i])
				  : REGNO (SUBREG_REG (operands[i])));
	      order[0] = 0;
	    }
	  else
	    {
	      if (base_reg != (int) REGNO (reg))
		/* Not addressed from the same base register.  */
		return 0;

	      unsorted_regs[i] = (GET_CODE (operands[i]) == REG
				  ? REGNO (operands[i])
				  : REGNO (SUBREG_REG (operands[i])));
	      if (unsorted_regs[i] < unsorted_regs[order[0]])
		order[0] = i;
	    }

	  unsorted_offsets[i] = INTVAL (offset);
	}
      else
	/* Not a suitable memory address.  */
	return 0;
    }

  /* All the useful information has now been extracted from the
     operands into unsorted_regs and unsorted_offsets; additionally,
     order[0] has been set to the lowest numbered register in the
     list.  Sort the registers into order, and check that the memory
     offsets are ascending and adjacent.  */

  for (i = 1; i < nops; i++)
    {
      int j;

      order[i] = order[i - 1];
      for (j = 0; j < nops; j++)
	if (unsorted_regs[j] > unsorted_regs[order[i - 1]]
	    && (order[i] == order[i - 1]
		|| unsorted_regs[j] < unsorted_regs[order[i]]))
	  order[i] = j;

      /* Have we found a suitable register? if not, one must be used more
	 than once.  */
      if (order[i] == order[i - 1])
	return 0;

      /* Is the register number adjacent and ascending? */
      if (unsorted_regs[order[i]] != unsorted_regs[order[i - 1]] + 1)
	return 0;

      /* Is the memory address adjacent and ascending? */
      if (unsorted_offsets[order[i]] != unsorted_offsets[order[i - 1]] + 4)
	return 0;
    }

  if (base)
    {
      *base = base_reg;

      for (i = 0; i < nops; i++)
	regs[i] = unsorted_regs[order[i]];

      *load_offset = unsorted_offsets[order[0]];
    }

  if (!(unsorted_offsets[order[0]] & 0x03)
      && ba_const_ok_for_letter(unsorted_offsets[order[0]], 'J')) 
    return 1;

  return 0;
}

const char *
emit_stm_seq (rtx *operands, int nops)
{
  int regs[8];
  int base_reg;
  HOST_WIDE_INT offset;
  char buf[100];
  int index;

  switch (store_multiple_sequence (operands, nops, regs, &base_reg, &offset))
    {
    case 1:
      strcpy (buf, "b.msw   \t");
      break;

    default:
      gcc_unreachable ();
    }

  gcc_assert (!(offset & 0x03));

  switch (nops)
    {
     case 2: index = 0; break;
     case 3: index = 1; break;
     case 4: index = 2; break;
     case 8: index = 3; break;
     default:
       gcc_unreachable();
     }

  sprintf (buf + strlen (buf), HOST_WIDE_INT_PRINT_DEC "(%s),%s,%i",
	   offset, reg_names[base_reg], reg_names[regs[0]], index);

  output_asm_insn (buf, operands);
  return "";
}


bool
ba_expand_unaligned_load (rtx dest, rtx src,
			  unsigned int width, int bitpos)
{
  rtx base;
  HOST_WIDE_INT offset;

  HOST_WIDE_INT byte_offset;

  /* Check that the operand really is a MEM.  */
  if (!MEM_P (src))
    return false;

  /* Check that size is valid.  */
  if (width > 32)
    return false;

  /* We can only access byte-aligned values.  */
  if (bitpos % BITS_PER_UNIT != 0)
    return false;

  /* Adjust SRC to refer to the whole field.  This also has the effect
     of legitimizing SRC's address for BLKmode, possibly simplifying it.  */
  src = adjust_address (src, BLKmode, 0);
  set_mem_size (src, width / BITS_PER_UNIT);

  /* Split memory address to its base and offset.  */
  ba_split_const (XEXP (src, 0), &base, &offset);
  gcc_assert (REG_P(base));

  /* Adjust offsets.  */
  byte_offset = offset % UNITS_PER_WORD;
  offset -= byte_offset;

  /* Emit insn sequence.  */
  emit_move_insn (base, ba_add_offset (0, base, offset));
  emit_insn (gen_extv_internal (dest, base, GEN_INT (byte_offset),
				GEN_INT (width / BITS_PER_UNIT)));
  return true;
}


bool
ba_expand_unaligned_store (rtx dest, rtx src,
			   unsigned int width, int bitpos)
{
  rtx base;
  HOST_WIDE_INT offset;

  HOST_WIDE_INT byte_offset;

  /* Check that the operand really is a MEM.  */
  if (!MEM_P (dest))
    return false;

  /* Check that size is valid.  */
  if (width > 32)
    return false;

  /* We can only access byte-aligned values.  */
  if (bitpos % BITS_PER_UNIT != 0)
    return false;

  /* Adjust DEST to refer to the whole field.  This also has the effect
     of legitimizing DEST's address for BLKmode, possibly simplifying it.  */
  dest = adjust_address (dest, BLKmode, 0);
  set_mem_size (dest, width / BITS_PER_UNIT);

  /* Split memory address to its base and offset.  */
  ba_split_const (XEXP (dest, 0), &base, &offset);
  gcc_assert (REG_P(base));

  /* Adjust offsets.  */
  byte_offset = offset % UNITS_PER_WORD;
  offset -= byte_offset;

  /* Emit insn sequence.  */
  emit_move_insn (base, ba_add_offset (0, base, offset));
  emit_insn (gen_insv_internal (src, base, GEN_INT (byte_offset),
				GEN_INT (width / BITS_PER_UNIT)));
  return true;
}


/* All direct functions are ok for sibcall optimization.  */

static bool
ba_function_ok_for_sibcall (tree decl,
			    tree exp ATTRIBUTE_UNUSED)
{
  if (!TARGET_SIBCALL)
    return false;

  /* The PIC register needs to be live on entry to the PLT stub, so it's
   * not possible to use sibcalls in that case. */
  if (!TARGET_PICI && flag_pic && (!decl || !targetm.binds_local_p (decl)))
    return false;

  /* Never tailcall indirect functions.  */
  if (decl == NULL)
    return false;

  return true;
}

/* Small structures are returned in a return register pair,
   others are passed through invisible first argument.  */

static bool
ba_return_in_memory (const_tree type, const_tree fndecl ATTRIBUTE_UNUSED)
{
  return ((int_size_in_bytes (type) > 2 * UNITS_PER_WORD)
	  || (int_size_in_bytes (type) == -1));
}


/* Small structures are passed in registers, other
   variable sized types are passed by reference.  */

static bool
ba_pass_by_reference (cumulative_args_t cum_v,
		      enum machine_mode mode ATTRIBUTE_UNUSED,
		      const_tree type, bool named ATTRIBUTE_UNUSED)
{
  CUMULATIVE_ARGS *cum = (CUMULATIVE_ARGS *) get_cumulative_args (cum_v);

  if (!type)
    return 0;

  if (cum && cum->stackstruct)
    return 0;

  return int_size_in_bytes (type) > 2 * UNITS_PER_WORD;
}

/* Split multi-word function argument that crosses the boundary to
   register passing and stack passing part.  */

static int
ba_arg_partial_bytes (cumulative_args_t cum_v, enum machine_mode mode,
		      tree type, bool named ATTRIBUTE_UNUSED)
{
  CUMULATIVE_ARGS *cum = (CUMULATIVE_ARGS *) get_cumulative_args (cum_v);
  int nregs = cum->nregs;

  if (nregs < GP_ARG_NUM_REG
      && (nregs + BA_NUM_REGS (mode, type)) > GP_ARG_NUM_REG)
    return (GP_ARG_NUM_REG - nregs) * UNITS_PER_WORD;

  return 0;
}

/* Define where to put the arguments to a function.
   Value is zero to push the argument on the stack,
   or a hard register in which to store the argument.

   On ba, the first 24 bytes are normally passed in registers r3-r8;
   all other arguments are passed on the stack.  */

static rtx
ba_function_arg (cumulative_args_t cum_v, enum machine_mode mode,
		 const_tree type ATTRIBUTE_UNUSED,
		 bool named ATTRIBUTE_UNUSED)
{
  CUMULATIVE_ARGS *cum = (CUMULATIVE_ARGS *) get_cumulative_args (cum_v);
  int nregs = cum->nregs;

  if (nregs < GP_ARG_NUM_REG)
    return gen_rtx_REG (mode, GP_ARG_MIN_REG + nregs);

  return NULL_RTX;
}

/* Update the data in CUM to advance over an argument
   of mode MODE and data type TYPE. (TYPE is null for libcalls
   where that information may not be available.)  */

static void
ba_function_arg_advance (cumulative_args_t cum_v,
			 enum machine_mode mode,
			 const_tree type ATTRIBUTE_UNUSED,
			 bool named)
{
  CUMULATIVE_ARGS *cum = (CUMULATIVE_ARGS *) get_cumulative_args (cum_v);

  cum->nregs += BA_NUM_REGS (mode, type);

  if (named)
    cum->named_nregs += BA_NUM_REGS (mode, type);
}

/* Perform any needed actions needed for a function that is receiving a
   variable number of arguments.  */

static void
ba_setup_incoming_varargs (cumulative_args_t cum_v, enum machine_mode mode,
			   tree type, int *pretend_size,
			   int no_rtl ATTRIBUTE_UNUSED)
{
  CUMULATIVE_ARGS *cum = (CUMULATIVE_ARGS *) get_cumulative_args (cum_v);
  CUMULATIVE_ARGS local_cum;

  /* The caller has advanced CUM up to, but not beyond, the last named
     argument.  Advance a local copy of CUM past the last "real" named
     argument, to find out how many registers are left over.  */

  local_cum = *cum;
  ba_function_arg_advance (pack_cumulative_args (&local_cum), mode, type,
			   true);

  if (local_cum.named_nregs < GP_ARG_NUM_REG)
    {
      cfun->machine->var_pretend_size =
        (GP_ARG_NUM_REG - local_cum.named_nregs) * UNITS_PER_WORD;
      *pretend_size = cfun->machine->var_pretend_size;
    }
}

/* Initialize a variable CUM of type CUMULATIVE_ARGS
   for a call to a function whose data type is FNTYPE.
   For a library call, FNTYPE is 0.  */

void
init_cumulative_args (CUMULATIVE_ARGS *cum, tree fntype,
		      rtx libname ATTRIBUTE_UNUSED,
		      tree fndecl ATTRIBUTE_UNUSED)
{
  cum->nregs = 0;
  cum->named_nregs = 0;

  cum->stackstruct = fntype && lookup_attribute ("stackstruct",
                                                 TYPE_ATTRIBUTES (fntype));
}

/* Return true if X is a thread-local symbol.  */

static bool
ba_tls_symbol_p (rtx x)
{
  return GET_CODE (x) == SYMBOL_REF && SYMBOL_REF_TLS_MODEL (x) != 0;
}

/* A ba_for_each_rtx callback.  Stop the search if *X references a
   thread-local symbol.  */

static int
ba_tls_symbol_ref_1 (rtx *x, void *data ATTRIBUTE_UNUSED)
{
  return ba_tls_symbol_p (*x);
}

/* Return true if rtx contains TLS symbol.  */

bool ba_contains_tls_symbol_ref_p (rtx op)
{
  return ba_for_each_rtx (&op, ba_tls_symbol_ref_1, NULL);
}

/* Return true if X is a function reference.  */

static bool
ba_func_ref_p (rtx x)
{
  return GET_CODE (x) == SYMBOL_REF && SYMBOL_REF_FUNCTION_P (x);
}

/* A ba_for_each_rtx callback.  Stop the search if *X references a
   function reference.  */

static int
ba_func_ref_1 (rtx *x, void *data ATTRIBUTE_UNUSED)
{
  return ba_func_ref_p (*x);
}

/* Return true if rtx contains function reference.  */

bool ba_contains_func_ref_p (rtx op)
{
  return ba_for_each_rtx (&op, ba_func_ref_1, NULL);
}

/* Determine if a given RTX is a valid constant.
   We already know this satisfies CONSTANT_P.  */

static bool
ba_legitimate_constant_p (enum machine_mode mode ATTRIBUTE_UNUSED, rtx x)
{
  return GET_MODE_SIZE (GET_MODE (x)) <= 2 * UNITS_PER_WORD;
}

/* Implement TARGET_CANNOT_FORCE_CONST_MEM.  */

static bool
ba_cannot_force_const_mem (enum machine_mode mode ATTRIBUTE_UNUSED, rtx x)
{
  /* TLS symbols must be computed by ba_legitimize_move.  */
  if (ba_contains_tls_symbol_ref_p (x))
    return true;

  /* FDPIC function references, too.  */
  if (TARGET_FDPIC && ba_contains_func_ref_p (x))
    return true;

  if (!flag_pic)
    return false;

  switch (GET_CODE (x))
    {
    case CONST:
    case SYMBOL_REF:
    case LABEL_REF:
      return true;
    default:
      return false;
    }

  gcc_unreachable ();
}

/* Functions returning costs and making code size/performance tradeoffs */

int
ba_register_move_cost (enum machine_mode mode ATTRIBUTE_UNUSED,
		       enum reg_class from ATTRIBUTE_UNUSED,
		       enum reg_class to ATTRIBUTE_UNUSED)
{
  return 2;
}

/* A C expressions returning the cost of moving data of MODE from a register to
   or from memory.  */

int
ba_memory_move_cost (enum machine_mode mode ATTRIBUTE_UNUSED,
		     enum reg_class regclass ATTRIBUTE_UNUSED,
		     int in ATTRIBUTE_UNUSED)
{
  return 2;
}

/* Return the number of instructions needed to load a symbol of the
   given type into a register.  */

static int
ba_symbol_insns (enum ba_symbol_type type)
{
  switch (type)
    {
    case SYMBOL_GENERAL:
    case SYMBOL_TLS:
      return 0;

    case SYMBOL_GOTOFF:
      return 2;

    case SYMBOL_TLSGD:
    case SYMBOL_TLSLDM:
    case SYMBOL_TPREL:
    case SYMBOL_GOTTPREL:
    case SYMBOL_GOTTPABS:
    case SYMBOL_DTPREL:
    case SYMBOL_FDPIC:
    case SYMBOL_FDPIC_LOCAL:
    case SYMBOL_SMALL_DATA:
      return 1;
    }
  gcc_unreachable ();
}


/* Return the number of instructions needed to load or store a value
   of mode MODE at X.  Return 0 if X isn't valid for MODE.  */

static int
ba_address_insns (rtx x, enum machine_mode mode)
{
  struct ba_address_info addr;
  int factor;

  if (mode == BLKmode)
    /* BLKmode is used for single unaligned loads and stores.  */
    factor = 1;
  else
    /* Each word of a multi-word value will be accessed individually.  */
    factor = (GET_MODE_SIZE (mode) + UNITS_PER_WORD - 1) / UNITS_PER_WORD;

  if (ba_classify_address (&addr, x, mode, false))
    switch (addr.type)
      {
      case ADDRESS_REG:
      case ADDRESS_LO_SUM:
	return factor * 2;

      case ADDRESS_CONST_INT:
	return factor;

      case ADDRESS_SYMBOLIC:
	return factor * ba_symbol_insns (addr.symbol_type);
      }

  return 0;
}

/* Provide the costs of an addressing mode that contains ADDR.
   If ADDR is not a valid address, its cost is irrelevant.  */

static int
ba_address_cost (rtx addr, machine_mode, addr_space_t, bool speed ATTRIBUTE_UNUSED)
{
  return ba_address_insns (addr, SImode);
}

/* Compute a (partial) cost for rtx X.  Return true if the complete
   cost has been computed, and false if subexpressions should be
   scanned.  In either case, *TOTAL contains the cost result.  */

static bool
ba_rtx_costs (rtx x, machine_mode, int outer_code ATTRIBUTE_UNUSED,
	      int opno ATTRIBUTE_UNUSED, int *total,
	      bool speed ATTRIBUTE_UNUSED)
{
  switch (GET_CODE (x))
    {
    case CONST_INT:
      /* These can be used anywhere. */
      *total = 0;
      return true;

    case CONST:
    case SYMBOL_REF:
    case LABEL_REF:
    case CONST_DOUBLE:
      if (ba_legitimate_constant_p (VOIDmode, x))
	*total = COSTS_N_INSNS (1);
      else
	/* The value will need to be fetched from the constant pool.  */
	*total = COSTS_N_INSNS (8);
      return true;

    case MEM:
      {
	/* If the address is legitimate, return the number of
	   instructions it needs, otherwise use the default handling.  */
	int n = ba_address_insns (XEXP (x, 0), GET_MODE (x));
	if (n > 0)
	  {
	    *total = COSTS_N_INSNS (n + 1);
	    return true;
	  }
	return false;
      }

    case LO_SUM:
      *total = COSTS_N_INSNS (1);
      return true;

    case SIGN_EXTEND:
    case ZERO_EXTEND:
      *total = COSTS_N_INSNS (1);
      return true;

    case MULT:
      if (TARGET_HARD_MUL)
	{
	  *total = COSTS_N_INSNS (1);
	  return true;
	}
      /* A library multiply keeps the default cost.  */
      gcc_fallthrough ();

    default:
      return false;
    }
}

/* Output assembler code for a block containing the constant parts
   of a trampoline, leaving space for the variable parts.  */

static void
ba_asm_trampoline_template (FILE *f)
{
  asm_fprintf (f, "\tbt.nop\t0\n");
  asm_fprintf (f, "\tbw.ori\tr%i,r0,0\n", STATIC_CHAIN_REGNUM);
  asm_fprintf (f, "\tbt.nop\t0\n");
  asm_fprintf (f, "\tbw.ja\t0\n");
}

/* Emit RTL insns to initialize the variable parts of a trampoline.  */

static void
ba_trampoline_init (rtx m_tramp, tree fndecl, rtx chain_value)
{
  rtx mem, fnaddr = XEXP (DECL_RTL (fndecl), 0);
  rtx temp = gen_reg_rtx (SImode);

  emit_block_move (m_tramp, assemble_trampoline_template (),
		   GEN_INT (TRAMPOLINE_SIZE), BLOCK_OP_NORMAL);

  emit_insn (gen_bitrev (temp, force_reg (SImode, chain_value)));
  if (TARGET_BYTES_LITTLE_ENDIAN)
    emit_insn (gen_swab (temp, temp));
  mem = adjust_address (m_tramp, SImode, 4);
  emit_move_insn (mem, temp);

  emit_insn (gen_bitrev (temp, force_reg (SImode, fnaddr)));
  if (TARGET_BYTES_LITTLE_ENDIAN)
    emit_insn (gen_swab (temp, temp));
  mem = adjust_address (m_tramp, SImode, 12);
  emit_move_insn (mem, temp);
}

/* Return an RTX indicating where the return address to the
   calling function can be found.  */
rtx
ba_return_addr (int count, rtx frame ATTRIBUTE_UNUSED)
{
  if (count != 0)
    return NULL_RTX;

  return get_hard_reg_initial_val (Pmode, LINK_REGNUM);
}

/* Emit code to change the current function's return address to
   ADDRESS.  SCRATCH is available as a scratch register, if needed.  */
void
ba_set_return_address (rtx address, rtx scratch)
{
  struct ba_frame frame;
  int offset = -GET_MODE_SIZE (Pmode);
  rtx slot_address;
  rtx mem;

  ba_compute_frame_layout (&frame);

  gcc_assert (frame.reg_mask & (1 << LINK_REGNUM));

  if (frame_pointer_needed)
    slot_address
      = ba_add_offset (scratch, hard_frame_pointer_rtx, offset);
  else
    {
      offset += (frame.stack_pointer_offset
		 - frame.hard_frame_pointer_offset);

      slot_address
	= ba_add_offset (scratch, stack_pointer_rtx, offset);
    }

  mem = gen_frame_mem (GET_MODE (address), slot_address);
  MEM_VOLATILE_P (mem) = 1;
  emit_move_insn (mem, address);
}

/* Builtins.  */

enum ba_builtin
{
  BA2_BUILTIN_MAC,

  BA2_BUILTIN_MACS,
  BA2_BUILTIN_MACSU,
  BA2_BUILTIN_MACUU,
  BA2_BUILTIN_SMACTT,
  BA2_BUILTIN_SMACBB,
  BA2_BUILTIN_SMACTB,
  BA2_BUILTIN_UMACTT,
  BA2_BUILTIN_UMACBB,
  BA2_BUILTIN_UMACTB,
  BA2_BUILTIN_MSU,
  BA2_BUILTIN_MSUS,

  BA2_BUILTIN_MFMAC,
  BA2_BUILTIN_MTMAC,

  BA2_BUILTIN_SLLS,
  BA2_BUILTIN_SQR,
  BA2_BUILTIN_SQRA,
  BA2_BUILTIN_ABS,
  BA2_BUILTIN_NEG,
  BA2_BUILTIN_MULAS,
  BA2_BUILTIN_MULUAS,
  BA2_BUILTIN_MULRAS,
  BA2_BUILTIN_MULURAS,
  BA2_BUILTIN_ADDS,
  BA2_BUILTIN_SUBS,
  BA2_BUILTIN_MULSU,
  BA2_BUILTIN_MULHSU,
  BA2_BUILTIN_MULHLSU,
  BA2_BUILTIN_SMULTT,
  BA2_BUILTIN_SMULTB,
  BA2_BUILTIN_SMULBB,
  BA2_BUILTIN_SMULWB,
  BA2_BUILTIN_SMULWT,
  BA2_BUILTIN_UMULTT,
  BA2_BUILTIN_UMULTB,
  BA2_BUILTIN_UMULBB,
  BA2_BUILTIN_UMULWB,
  BA2_BUILTIN_UMULWT,
  BA2_BUILTIN_MAX,
  BA2_BUILTIN_MIN,
  BA2_BUILTIN_LIM,
  BA2_BUILTIN_SMADTT,
  BA2_BUILTIN_SMADTB,
  BA2_BUILTIN_SMADBB,
  BA2_BUILTIN_SMADWB,
  BA2_BUILTIN_SMADWT,
  BA2_BUILTIN_UMADTT,
  BA2_BUILTIN_UMADTB,
  BA2_BUILTIN_UMADBB,
  BA2_BUILTIN_UMADWB,
  BA2_BUILTIN_UMADWT,

  BA2_BUILTIN_LWZA,
  BA2_BUILTIN_SWA,

  BA2_BUILTIN_FLB,

  BA_BUILTIN_max
};

/* Classifies the prototype of a builtin function.  */
enum ba_function_type
{
  BA_SI_FTYPE,
  BA_SI_FTYPE_SI,
  BA_SI_FTYPE_SI_SI,
  BA_SI_FTYPE_SI_SI_SI,
  BA_SI_FTYPE_PTR_SI,
  BA_DI_FTYPE_VOID,
  BA_DI_FTYPE_SI_SI,
  BA_VOID_FTYPE_SI_SI,
  BA_VOID_FTYPE_PTR_SI_SI,
  BA_VOID_FTYPE_DI,

  /* The last type.  */
  BA_MAX_FTYPE_MAX
};

/* Specifies how a builtin function should be converted into rtl.  */
enum ba_builtin_type
{
  /* The builtin corresponds directly to an .md pattern.  The return
     value is mapped to operand 0 and the arguments are mapped to
     operands 1 and above.  */
  BA_BUILTIN_DIRECT,

  /* The builtin corresponds directly to an .md pattern.  There is no return
     value and the arguments are mapped to operands 0 and above.  */
  BA_BUILTIN_DIRECT_NO_TARGET
};

/* BA builtin function support. */
struct builtin_description
{
  /* The code of the main .md file instruction.  See ba_builtin_type
     for more information.  */
  enum insn_code icode;

  /* The name of the builtin function.  */
  const char *name;

  /* The code for the builtin.  */
  enum ba_builtin code;

  /* Specifies how the function should be expanded.  */
  enum ba_builtin_type builtin_type;

  /* The function's prototype.  */
  enum ba_function_type function_type;

  /* The target flags required for this function.  */
  int flag;
};

/* Define a BA_BUILTIN_DIRECT function for instruction CODE_FOR_ba_<INSN>.
   FUNCTION_TYPE and TARGET_FLAGS are builtin_description fields.  */
#define DIRECT_BUILTIN(INSN, CODE, FUNCTION_TYPE, TARGET_FLAGS)		\
  { CODE_FOR_ ## INSN, "__builtin_" #INSN, CODE,			\
    BA_BUILTIN_DIRECT, FUNCTION_TYPE, TARGET_FLAGS }

/* Define a BA_BUILTIN_DIRECT_NO_TARGET function for instruction
   CODE_FOR_ba_<INSN>.  FUNCTION_TYPE and TARGET_FLAGS are
   builtin_description fields.  */
#define DIRECT_NO_TARGET_BUILTIN(INSN, CODE, FUNCTION_TYPE, TARGET_FLAGS) \
  { CODE_FOR_ ## INSN, "__builtin_" #INSN, CODE,			\
    BA_BUILTIN_DIRECT_NO_TARGET, FUNCTION_TYPE, TARGET_FLAGS }

static const struct builtin_description ba_bdesc[(int) BA_BUILTIN_max] =
{
  DIRECT_NO_TARGET_BUILTIN (ba2_mac, BA2_BUILTIN_MAC, BA_VOID_FTYPE_SI_SI, MASK_MAC),

  DIRECT_NO_TARGET_BUILTIN (ba2_macs, BA2_BUILTIN_MACS, BA_VOID_FTYPE_SI_SI, MASK_MAC | MASK_DSP),
  DIRECT_NO_TARGET_BUILTIN (ba2_macsu, BA2_BUILTIN_MACSU, BA_VOID_FTYPE_SI_SI, MASK_MAC | MASK_DSP),
  DIRECT_NO_TARGET_BUILTIN (ba2_macuu, BA2_BUILTIN_MACUU, BA_VOID_FTYPE_SI_SI, MASK_MAC | MASK_DSP),
  DIRECT_NO_TARGET_BUILTIN (ba2_smactt, BA2_BUILTIN_SMACTT, BA_VOID_FTYPE_SI_SI, MASK_MAC | MASK_DSP),
  DIRECT_NO_TARGET_BUILTIN (ba2_smacbb, BA2_BUILTIN_SMACBB, BA_VOID_FTYPE_SI_SI, MASK_MAC | MASK_DSP),
  DIRECT_NO_TARGET_BUILTIN (ba2_smactb, BA2_BUILTIN_SMACTB, BA_VOID_FTYPE_SI_SI, MASK_MAC | MASK_DSP),
  DIRECT_NO_TARGET_BUILTIN (ba2_umactt, BA2_BUILTIN_UMACTT, BA_VOID_FTYPE_SI_SI, MASK_MAC | MASK_DSP),
  DIRECT_NO_TARGET_BUILTIN (ba2_umacbb, BA2_BUILTIN_UMACBB, BA_VOID_FTYPE_SI_SI, MASK_MAC | MASK_DSP),
  DIRECT_NO_TARGET_BUILTIN (ba2_umactb, BA2_BUILTIN_UMACTB, BA_VOID_FTYPE_SI_SI, MASK_MAC | MASK_DSP),
  DIRECT_NO_TARGET_BUILTIN (ba2_msu, BA2_BUILTIN_MSU, BA_VOID_FTYPE_SI_SI, MASK_MAC | MASK_DSP),
  DIRECT_NO_TARGET_BUILTIN (ba2_msus, BA2_BUILTIN_MSUS, BA_VOID_FTYPE_SI_SI, MASK_MAC | MASK_DSP),

  DIRECT_BUILTIN (ba2_mfmac, BA2_BUILTIN_MFMAC, BA_DI_FTYPE_VOID, MASK_MAC),
  DIRECT_NO_TARGET_BUILTIN (ba2_mtmac, BA2_BUILTIN_MTMAC, BA_VOID_FTYPE_DI, MASK_MAC),

  DIRECT_BUILTIN (ba2_slls, BA2_BUILTIN_SLLS, BA_SI_FTYPE_SI_SI, MASK_DSP),
  DIRECT_BUILTIN (ba2_sqr, BA2_BUILTIN_SQR, BA_SI_FTYPE_SI, MASK_DSP),
  DIRECT_BUILTIN (ba2_sqra, BA2_BUILTIN_SQRA, BA_SI_FTYPE_SI_SI, MASK_DSP),
  DIRECT_BUILTIN (ba2_abs, BA2_BUILTIN_ABS, BA_SI_FTYPE_SI, MASK_DSP),
  DIRECT_BUILTIN (ba2_neg, BA2_BUILTIN_NEG, BA_SI_FTYPE_SI, MASK_DSP),
  DIRECT_BUILTIN (ba2_mulas, BA2_BUILTIN_MULAS, BA_SI_FTYPE_SI_SI_SI, MASK_DSP),
  DIRECT_BUILTIN (ba2_muluas, BA2_BUILTIN_MULUAS, BA_SI_FTYPE_SI_SI_SI, MASK_DSP),
  DIRECT_BUILTIN (ba2_mulras, BA2_BUILTIN_MULRAS, BA_SI_FTYPE_SI_SI_SI, MASK_DSP),
  DIRECT_BUILTIN (ba2_muluras, BA2_BUILTIN_MULURAS, BA_SI_FTYPE_SI_SI_SI, MASK_DSP),
  DIRECT_BUILTIN (ba2_adds, BA2_BUILTIN_ADDS, BA_SI_FTYPE_SI_SI, MASK_DSP),
  DIRECT_BUILTIN (ba2_subs, BA2_BUILTIN_SUBS, BA_SI_FTYPE_SI_SI, MASK_DSP),
  DIRECT_BUILTIN (ba2_mulsu, BA2_BUILTIN_MULSU, BA_SI_FTYPE_SI_SI, MASK_DSP),
  DIRECT_BUILTIN (ba2_mulhsu, BA2_BUILTIN_MULHSU, BA_SI_FTYPE_SI_SI, MASK_DSP),
  DIRECT_BUILTIN (ba2_mulhlsu, BA2_BUILTIN_MULHLSU, BA_DI_FTYPE_SI_SI, MASK_DSP),
  DIRECT_BUILTIN (ba2_smultt, BA2_BUILTIN_SMULTT, BA_SI_FTYPE_SI_SI, MASK_DSP),
  DIRECT_BUILTIN (ba2_smultb, BA2_BUILTIN_SMULTB, BA_SI_FTYPE_SI_SI, MASK_DSP),
  DIRECT_BUILTIN (ba2_smulbb, BA2_BUILTIN_SMULBB, BA_SI_FTYPE_SI_SI, MASK_DSP),
  DIRECT_BUILTIN (ba2_smulwb, BA2_BUILTIN_SMULWB, BA_SI_FTYPE_SI_SI, MASK_DSP),
  DIRECT_BUILTIN (ba2_smulwt, BA2_BUILTIN_SMULWT, BA_SI_FTYPE_SI_SI, MASK_DSP),
  DIRECT_BUILTIN (ba2_umultt, BA2_BUILTIN_UMULTT, BA_SI_FTYPE_SI_SI, MASK_DSP),
  DIRECT_BUILTIN (ba2_umultb, BA2_BUILTIN_UMULTB, BA_SI_FTYPE_SI_SI, MASK_DSP),
  DIRECT_BUILTIN (ba2_umulbb, BA2_BUILTIN_UMULBB, BA_SI_FTYPE_SI_SI, MASK_DSP),
  DIRECT_BUILTIN (ba2_umulwb, BA2_BUILTIN_UMULWB, BA_SI_FTYPE_SI_SI, MASK_DSP),
  DIRECT_BUILTIN (ba2_umulwt, BA2_BUILTIN_UMULWT, BA_SI_FTYPE_SI_SI, MASK_DSP),
  DIRECT_BUILTIN (ba2_max, BA2_BUILTIN_MAX, BA_SI_FTYPE_SI_SI, MASK_DSP),
  DIRECT_BUILTIN (ba2_min, BA2_BUILTIN_MIN, BA_SI_FTYPE_SI_SI, MASK_DSP),
  DIRECT_BUILTIN (ba2_lim, BA2_BUILTIN_LIM, BA_SI_FTYPE_SI_SI, MASK_DSP),
  DIRECT_BUILTIN (ba2_smadtt, BA2_BUILTIN_SMADTT, BA_SI_FTYPE_SI_SI_SI, MASK_DSP),
  DIRECT_BUILTIN (ba2_smadtb, BA2_BUILTIN_SMADTB, BA_SI_FTYPE_SI_SI_SI, MASK_DSP),
  DIRECT_BUILTIN (ba2_smadbb, BA2_BUILTIN_SMADBB, BA_SI_FTYPE_SI_SI_SI, MASK_DSP),
  DIRECT_BUILTIN (ba2_smadwb, BA2_BUILTIN_SMADWB, BA_SI_FTYPE_SI_SI_SI, MASK_DSP),
  DIRECT_BUILTIN (ba2_smadwt, BA2_BUILTIN_SMADWT, BA_SI_FTYPE_SI_SI_SI, MASK_DSP),
  DIRECT_BUILTIN (ba2_umadtt, BA2_BUILTIN_UMADTT, BA_SI_FTYPE_SI_SI_SI, MASK_DSP),
  DIRECT_BUILTIN (ba2_umadtb, BA2_BUILTIN_UMADTB, BA_SI_FTYPE_SI_SI_SI, MASK_DSP),
  DIRECT_BUILTIN (ba2_umadbb, BA2_BUILTIN_UMADBB, BA_SI_FTYPE_SI_SI_SI, MASK_DSP),
  DIRECT_BUILTIN (ba2_umadwb, BA2_BUILTIN_UMADWB, BA_SI_FTYPE_SI_SI_SI, MASK_DSP),
  DIRECT_BUILTIN (ba2_umadwt, BA2_BUILTIN_UMADWT, BA_SI_FTYPE_SI_SI_SI, MASK_DSP),

  DIRECT_BUILTIN (ba2_lwza, BA2_BUILTIN_LWZA, BA_SI_FTYPE_PTR_SI, MASK_DSP),
  DIRECT_NO_TARGET_BUILTIN (ba2_swa, BA2_BUILTIN_SWA, BA_VOID_FTYPE_PTR_SI_SI, MASK_DSP),

  DIRECT_BUILTIN (flb, BA2_BUILTIN_FLB, BA_SI_FTYPE_SI_SI, MASK_FLB)
};

/* Table for the ba builtin decls.  */
static tree ba_builtins[(int) BA_BUILTIN_max];

/* Return the ba builtin for CODE.  */

static tree
ba_builtin_decl (unsigned code, bool initialize_p ATTRIBUTE_UNUSED)
{
  if (code >= BA_BUILTIN_max)
    return error_mark_node;
  return ba_builtins[code];
}

/* Init builtin functions.  This is called from TARGET_INIT_BUILTIN.  */

static void
ba_init_builtins (void)
{
  tree types[(int) BA_MAX_FTYPE_MAX];

  const struct builtin_description *d = ba_bdesc;
  size_t i;

  types[BA_SI_FTYPE]
    = build_function_type_list (integer_type_node,
				NULL_TREE);
  types[BA_SI_FTYPE_SI]
    = build_function_type_list (integer_type_node,
				integer_type_node,
				NULL_TREE);
  types[BA_SI_FTYPE_SI_SI]
    = build_function_type_list (integer_type_node,
				integer_type_node, integer_type_node,
				NULL_TREE);
  types[BA_SI_FTYPE_SI_SI_SI]
    = build_function_type_list (integer_type_node, integer_type_node,
				integer_type_node, integer_type_node,
				NULL_TREE);
  types[BA_SI_FTYPE_PTR_SI]
    = build_function_type_list (integer_type_node,
				ptr_type_node, integer_type_node,
				NULL_TREE);
  types[BA_DI_FTYPE_SI_SI]
    = build_function_type_list (long_long_integer_type_node,
				integer_type_node, integer_type_node,
				NULL_TREE);
  types[BA_DI_FTYPE_VOID]
    = build_function_type_list (intDI_type_node, void_type_node,
				NULL_TREE);

  types[BA_VOID_FTYPE_SI_SI]
    = build_function_type_list (void_type_node,
				integer_type_node, integer_type_node,
				NULL_TREE);
  types[BA_VOID_FTYPE_PTR_SI_SI]
    = build_function_type_list (void_type_node, ptr_type_node,
				integer_type_node, integer_type_node,
				NULL_TREE);
  types[BA_VOID_FTYPE_DI]
    = build_function_type_list (void_type_node, intDI_type_node,
				NULL_TREE);

  /* Iterate through all of the bdesc arrays, initializing all of the
     builtin functions.  */

  for (i = 0; i < ARRAY_SIZE (ba_bdesc); ++i, ++d)
    if ((d->flag & target_flags) == d->flag)
      ba_builtins [(int) d->code]
	= add_builtin_function (d->name, types[d->function_type], d->code,
				BUILT_IN_MD, NULL, NULL_TREE);
}

/* Take argument ARGNO from EXP's argument list and convert it into a
   form suitable for input operand OPNO of instruction ICODE.  Return the
   value.  */

static rtx
ba_prepare_builtin_arg (enum insn_code icode,
			unsigned int opno, tree exp, unsigned int argno)
{
  tree arg;
  rtx value;
  enum machine_mode mode;

  arg = CALL_EXPR_ARG (exp, argno);
  value = expand_normal (arg);
  mode = insn_data[icode].operand[opno].mode;
  if (!insn_data[icode].operand[opno].predicate (value, mode))
    {
      value = copy_to_mode_reg (TYPE_MODE (TREE_TYPE (arg)), value);

      /* Check the predicate again.  */
      if (!insn_data[icode].operand[opno].predicate (value, mode))
	{
	  error ("invalid argument to builtin function");
	  return const0_rtx;
	}
    }

  return value;
}

/* Return an rtx suitable for output operand OP of instruction ICODE.
   If TARGET is non-null, try to use it where possible.  */

static rtx
ba_prepare_builtin_target (enum insn_code icode, unsigned int op, rtx target)
{
  enum machine_mode mode;

  mode = insn_data[icode].operand[op].mode;
  if (target == 0 || !insn_data[icode].operand[op].predicate (target, mode))
    target = gen_reg_rtx (mode);

  return target;
}


/* Expand an BA_BUILTIN_DIRECT function.  ICODE is the code of the
   .md pattern and ARGLIST is the list of function arguments.  TARGET,
   if nonnull, suggests a good place to put the result.
   HAS_TARGET indicates the function must return something.  */

static rtx
ba_expand_builtin_direct (enum insn_code icode, rtx target, tree exp,
			  bool has_target)
{
  rtx ops[MAX_RECOG_OPERANDS];
  int opno = 0;
  int argno;

  if (has_target)
    {
      /* We save target to ops[0].  */
      ops[opno] = ba_prepare_builtin_target (icode, opno, target);
      opno++;
    }

  /* Map the arguments to the other operands.  The n_operands value
     for an expander includes match_dups and match_scratches as well as
     match_operands, so n_operands is only an upper bound on the number
     of arguments to the expander function.  */
  gcc_assert (opno + call_expr_nargs (exp) <= insn_data[icode].n_operands);
  for (argno = 0; argno < call_expr_nargs (exp); argno++, opno++)
    ops[opno] = ba_prepare_builtin_arg (icode, opno, exp, argno);

  switch (opno)
    {
    case 1:
      emit_insn (GEN_FCN (icode) (ops[0]));
      break;

    case 2:
      emit_insn (GEN_FCN (icode) (ops[0], ops[1]));
      break;

    case 3:
      emit_insn (GEN_FCN (icode) (ops[0], ops[1], ops[2]));
      break;

    case 4:
      emit_insn (GEN_FCN (icode) (ops[0], ops[1], ops[2], ops[3]));
      break;

    default:
      gcc_unreachable ();
    }
  return has_target ? ops[0] : NULL_RTX;
}

/* Expand builtin functions.  This is called from TARGET_EXPAND_BUILTIN.  */

static rtx
ba_expand_builtin (tree exp, rtx target, rtx subtarget ATTRIBUTE_UNUSED,
		   enum machine_mode mode ATTRIBUTE_UNUSED,
		   int ignore ATTRIBUTE_UNUSED)
{
  tree fndecl = TREE_OPERAND (CALL_EXPR_FN (exp), 0);
  unsigned int fcode = DECL_FUNCTION_CODE (fndecl);
  enum insn_code icode;
  enum ba_builtin_type type;

  if (fcode >= BA_BUILTIN_max)
    internal_error ("bad builtin fcode");

  icode = ba_bdesc[fcode].icode;
  type = ba_bdesc[fcode].builtin_type;

  switch (type)
    {
    case BA_BUILTIN_DIRECT:
      return ba_expand_builtin_direct (icode, target, exp, true);

    case BA_BUILTIN_DIRECT_NO_TARGET:
      return ba_expand_builtin_direct (icode, target, exp, false);

    default:
      return 0;
    }
}

void
ba_expand_call (rtx retval, rtx addr, rtx memargs, bool sibcall)
{
  rtx clo_use[5];
  unsigned int plels;
  rtx temp = NULL_RTX;

  rtx picreg = get_hard_reg_initial_val (SImode, FDPTR_REGNUM);

  plels = 1;

  if (register_operand (XEXP (addr, 0), Pmode))
    {
      if (TARGET_FDPIC)
	{
	  rtx fd1, fd2;

	  temp = gen_reg_rtx (Pmode);
	  picreg = gen_rtx_REG (Pmode, FDPTR_REGNUM);

	  fd1 = gen_rtx_MEM (Pmode, XEXP (addr, 0));
	  fd2 = gen_rtx_MEM (Pmode,
			     gen_rtx_PLUS (Pmode, XEXP (addr, 0),
					   GEN_INT (4)));

	  emit_move_insn (temp, fd1);
	  emit_move_insn (picreg, fd2);

	  XEXP (addr, 0) = temp;
	}
    }
  else if (flag_pic && TARGET_PICI && !SYMBOL_REF_LOCAL_P (XEXP (addr, 0))
	   && call_insn_operand (XEXP (addr, 0), VOIDmode))
    {
      XEXP (addr, 0)
	= gen_rtx_MEM (Pmode, gen_rtx_PLUS (Pmode, pic_offset_table_rtx,
					    XEXP (addr, 0)));
      clo_use[plels++]
	= gen_rtx_CLOBBER (VOIDmode,
			   gen_rtx_REG (Pmode, TEMP_REGNO));
    }
  else if (!call_insn_operand (XEXP (addr, 0), VOIDmode))
    XEXP (addr, 0) = copy_addr_to_reg (XEXP (addr, 0));

  clo_use[0] = gen_rtx_CALL (VOIDmode, addr, memargs);

  if (retval)
    clo_use[0] = gen_rtx_SET (retval, clo_use[0]);

  if (flag_pic)
    {
      if (TARGET_FDPIC)
	clo_use[plels++] = gen_rtx_USE (VOIDmode, picreg);
      else if (TARGET_PICI)
	;
      else if (GET_CODE (XEXP (addr, 0)) == SYMBOL_REF)
	clo_use[plels++] = gen_rtx_USE (VOIDmode, pic_offset_table_rtx);
    }

  if (!sibcall)
    clo_use[plels++] = gen_rtx_CLOBBER (VOIDmode,
					gen_rtx_REG (Pmode, LINK_REGNUM));

  rtx_insn *call_insn;
  if (plels > 1)
    call_insn = emit_call_insn (gen_rtx_PARALLEL (VOIDmode,
					  gen_rtvec_v (plels, clo_use)));
  else
    call_insn = emit_call_insn (clo_use[0]);

  /* An indirect call may enter a nested-function trampoline that writes the
     static-chain register before branching to its target.  If that register
     is call-saved, expose the write on this call without changing the ordinary
     ABI.  The explicit hard-register definition also makes the enclosing
     function preserve its incoming value through the normal frame machinery.  */
  if (!sibcall && REG_P (XEXP (addr, 0))
      && !call_used_regs[STATIC_CHAIN_REGNUM])
    clobber_reg (&CALL_INSN_FUNCTION_USAGE (call_insn),
		 gen_rtx_REG (Pmode, STATIC_CHAIN_REGNUM));
}

#ifndef USE_HIDDEN_LINKONCE
# if (defined(HAVE_GAS_HIDDEN) && (SUPPORTS_ONE_ONLY - 0))
#  define USE_HIDDEN_LINKONCE 1
# else
#  define USE_HIDDEN_LINKONCE 0
# endif
#endif

static void
set_gp_name (char name[32])
{
  if (USE_HIDDEN_LINKONCE)
    strncpy (name, "__set_gp", 32);
  else
    ASM_GENERATE_INTERNAL_LABEL (name, "LPR", 0);
}

void
ba_file_end (void)
{
  rtx xops[2];

  if (set_gp_needed)
    {
      char name[32];
      tree decl;

      set_gp_name (name);

      decl = build_decl (BUILTINS_LOCATION, FUNCTION_DECL,
			 get_identifier (name),
			 build_function_type (void_type_node, void_list_node));
      DECL_RESULT (decl) = build_decl (BUILTINS_LOCATION, RESULT_DECL,
				       NULL_TREE, void_type_node);
      TREE_PUBLIC (decl) = 1;
      TREE_STATIC (decl) = 1;

      if (USE_HIDDEN_LINKONCE)
	{
	  cgraph_node::create (decl)->set_comdat_group (DECL_ASSEMBLER_NAME (decl));

	  (*targetm.asm_out.unique_section) (decl, 0);
	  switch_to_section (get_named_section (decl, NULL, 0));

	  (*targetm.asm_out.globalize_label) (asm_out_file, name);
	  fputs ("\t.hidden\t", asm_out_file);
	  assemble_name (asm_out_file, name);
	  fputc ('\n', asm_out_file);
	  ASM_DECLARE_FUNCTION_NAME (asm_out_file, name, decl);
	}
      else
	{
	  switch_to_section (text_section);
	  ASM_OUTPUT_LABEL (asm_out_file, name);
	}

      DECL_INITIAL (decl) = make_node (BLOCK);
      current_function_decl = decl;
      init_function_start (decl);
      first_function_block_is_cold = false;
      /* Make sure unwind info is emitted for the thunk if needed.  */
      final_start_function (emit_barrier (), asm_out_file, 1);

      xops[0] = stack_pointer_rtx;
      xops[1] = gen_rtx_REG (Pmode, LINK_REGNUM);
      output_asm_insn ("b.sw  \t-4(%0),%1", xops);

      xops[0] = pic_offset_table_rtx;

      output_asm_insn ("b.jal  \t1f", xops);
      /* XXX: We should generate a local label here.. */
      output_asm_insn ("1:", xops);
      output_asm_insn ("b.addi \t%0,%1,gp_minus(1b)", xops);

      xops[0] = stack_pointer_rtx;
      xops[1] = gen_rtx_REG (Pmode, LINK_REGNUM);
      output_asm_insn ("b.lwz  \t%1,-4(%0)", xops);
      output_asm_insn ("b.jr   \t%1", xops);

      final_end_function ();
      init_insn_lengths ();
      free_after_compilation (cfun);
      set_cfun (NULL);
      current_function_decl = NULL;
    }
}


/* Initialize the GCC target structure.  */

/* Forward the modern argument descriptor without changing the vendor ABI. */
static bool
ba_pass_by_reference_hook (cumulative_args_t cum, const function_arg_info &arg)
{
  return ba_pass_by_reference (cum, arg.mode, arg.type, arg.named);
}
static int
ba_arg_partial_bytes_hook (cumulative_args_t cum, const function_arg_info &arg)
{
  return ba_arg_partial_bytes (cum, arg.mode, arg.type, arg.named);
}
static rtx
ba_function_arg_hook (cumulative_args_t cum, const function_arg_info &arg)
{
  return ba_function_arg (cum, arg.mode, arg.type, arg.named);
}
static void
ba_function_arg_advance_hook (cumulative_args_t cum, const function_arg_info &arg)
{
  ba_function_arg_advance (cum, arg.mode, arg.type, arg.named);
}
static void
ba_setup_incoming_varargs_hook (cumulative_args_t cum,
                                const function_arg_info &arg,
                                int *pretend_size, int no_rtl)
{
  ba_setup_incoming_varargs (cum, arg.mode, arg.type, pretend_size, no_rtl);
}

#undef TARGET_ASM_ALIGNED_DI_OP
#define TARGET_ASM_ALIGNED_DI_OP "\t.dword\t"

#undef TARGET_PRINT_OPERAND
#define TARGET_PRINT_OPERAND ba_print_operand
#undef TARGET_PRINT_OPERAND_ADDRESS
#define TARGET_PRINT_OPERAND_ADDRESS ba_print_operand_address
#undef TARGET_PRINT_OPERAND_PUNCT_VALID_P
#define TARGET_PRINT_OPERAND_PUNCT_VALID_P ba_print_operand_punct_valid_p
#undef TARGET_ASM_OUTPUT_ADDR_CONST_EXTRA
#define TARGET_ASM_OUTPUT_ADDR_CONST_EXTRA ba_asm_output_addr_const_extra

#undef TARGET_OPTION_OVERRIDE
#define TARGET_OPTION_OVERRIDE ba_option_override
#undef TARGET_OPTION_OPTIMIZATION_TABLE
#define TARGET_OPTION_OPTIMIZATION_TABLE ba_option_optimization_table

#undef TARGET_ASM_INTEGER
#define TARGET_ASM_INTEGER ba_assemble_integer

#undef  TARGET_ASM_FILE_START
#define TARGET_ASM_FILE_START ba_file_start

#undef  TARGET_ASM_FUNCTION_PROLOGUE
#define TARGET_ASM_FUNCTION_PROLOGUE ba_output_function_prologue

#undef TARGET_ATTRIBUTE_TABLE
#define TARGET_ATTRIBUTE_TABLE ba_attribute_table

#undef TARGET_ASM_SELECT_RTX_SECTION
#define TARGET_ASM_SELECT_RTX_SECTION ba_select_rtx_section

#undef TARGET_FUNCTION_OK_FOR_SIBCALL
#define TARGET_FUNCTION_OK_FOR_SIBCALL ba_function_ok_for_sibcall

#undef TARGET_FUNCTION_VALUE
#define TARGET_FUNCTION_VALUE ba_function_value

#undef TARGET_FUNCTION_VALUE_REGNO_P
#define TARGET_FUNCTION_VALUE_REGNO_P ba_function_value_regno_p

#undef  TARGET_PROMOTE_FUNCTION_MODE
#define TARGET_PROMOTE_FUNCTION_MODE \
  default_promote_function_mode_always_promote

#undef TARGET_RETURN_IN_MEMORY
#define TARGET_RETURN_IN_MEMORY ba_return_in_memory

#undef TARGET_PASS_BY_REFERENCE
#define TARGET_PASS_BY_REFERENCE ba_pass_by_reference_hook

#undef TARGET_ARG_PARTIAL_BYTES
#define TARGET_ARG_PARTIAL_BYTES ba_arg_partial_bytes_hook

#undef TARGET_FUNCTION_ARG
#define TARGET_FUNCTION_ARG ba_function_arg_hook

#undef TARGET_FUNCTION_ARG_ADVANCE
#define TARGET_FUNCTION_ARG_ADVANCE ba_function_arg_advance_hook

#undef TARGET_SETUP_INCOMING_VARARGS
#define TARGET_SETUP_INCOMING_VARARGS ba_setup_incoming_varargs_hook

#undef TARGET_STRICT_ARGUMENT_NAMING
#define TARGET_STRICT_ARGUMENT_NAMING hook_bool_CUMULATIVE_ARGS_true

#undef TARGET_LEGITIMATE_CONSTANT_P
#define TARGET_LEGITIMATE_CONSTANT_P ba_legitimate_constant_p

#undef TARGET_CANNOT_FORCE_CONST_MEM
#define TARGET_CANNOT_FORCE_CONST_MEM ba_cannot_force_const_mem

#undef TARGET_DEFAULT_TARGET_FLAGS
#define TARGET_DEFAULT_TARGET_FLAGS TARGET_DEFAULT

#undef TARGET_ADDRESS_COST
#define TARGET_ADDRESS_COST ba_address_cost

#undef TARGET_RTX_COSTS
#define TARGET_RTX_COSTS ba_rtx_costs

#undef TARGET_ASM_TRAMPOLINE_TEMPLATE
#define TARGET_ASM_TRAMPOLINE_TEMPLATE ba_asm_trampoline_template

#undef TARGET_TRAMPOLINE_INIT
#define TARGET_TRAMPOLINE_INIT ba_trampoline_init

#undef TARGET_IN_SMALL_DATA_P
#define TARGET_IN_SMALL_DATA_P ba_in_small_data_p

#undef  TARGET_BUILTIN_DECL
#define TARGET_BUILTIN_DECL  ba_builtin_decl

#undef  TARGET_INIT_BUILTINS
#define TARGET_INIT_BUILTINS  ba_init_builtins

#undef  TARGET_EXPAND_BUILTIN
#define TARGET_EXPAND_BUILTIN ba_expand_builtin

#undef TARGET_FRAME_POINTER_REQUIRED
#define TARGET_FRAME_POINTER_REQUIRED ba_frame_pointer_required

#undef TARGET_CAN_ELIMINATE
#define TARGET_CAN_ELIMINATE ba_can_eliminate

#undef TARGET_CONDITIONAL_REGISTER_USAGE
#define TARGET_CONDITIONAL_REGISTER_USAGE ba_conditional_register_usage

#undef TARGET_LEGITIMIZE_ADDRESS
#define TARGET_LEGITIMIZE_ADDRESS ba_legitimize_address


/* GCC 15 hooks replacing the vendor storage and register macros. */
static unsigned int
ba_hard_regno_nregs (unsigned int, machine_mode mode)
{
  return (GET_MODE_SIZE (mode) + UNITS_PER_WORD - 1) / UNITS_PER_WORD;
}

static bool
ba_hard_regno_mode_ok (unsigned int, machine_mode)
{
  return true;
}

static bool
ba_modes_tieable_p (machine_mode, machine_mode)
{
  return true;
}

static HOST_WIDE_INT
ba_starting_frame_offset (void)
{
  return 0;
}

static HOST_WIDE_INT
ba_constant_alignment (const_tree expression, HOST_WIDE_INT alignment)
{
  return TREE_CODE (expression) == STRING_CST && alignment < BITS_PER_WORD
    && TARGET_ALIGN32 ? BITS_PER_WORD : alignment;
}

static machine_mode
ba_c_mode_for_floating_type (enum tree_index type)
{
  if (type == TI_FLOAT_TYPE)
    return SFmode;
  if (type == TI_DOUBLE_TYPE)
    return TARGET_SINGLE_FLOAT ? SFmode : DFmode;
  if (type == TI_LONG_DOUBLE_TYPE)
    return DFmode;
  return default_mode_for_floating_type (type);
}

#undef TARGET_HARD_REGNO_NREGS
#define TARGET_HARD_REGNO_NREGS ba_hard_regno_nregs
#undef TARGET_HARD_REGNO_MODE_OK
#define TARGET_HARD_REGNO_MODE_OK ba_hard_regno_mode_ok
#undef TARGET_MODES_TIEABLE_P
#define TARGET_MODES_TIEABLE_P ba_modes_tieable_p
#undef TARGET_STARTING_FRAME_OFFSET
#define TARGET_STARTING_FRAME_OFFSET ba_starting_frame_offset
#undef TARGET_CONSTANT_ALIGNMENT
#define TARGET_CONSTANT_ALIGNMENT ba_constant_alignment
#undef TARGET_C_MODE_FOR_FLOATING_TYPE
#define TARGET_C_MODE_FOR_FLOATING_TYPE ba_c_mode_for_floating_type
static bool
ba_legitimate_address_hook (machine_mode mode, rtx address, bool strict, code_helper)
{
  return ba_legitimate_address_p (mode, address, strict);
}

#undef TARGET_LEGITIMATE_ADDRESS_P
#define TARGET_LEGITIMATE_ADDRESS_P ba_legitimate_address_hook
/* Preserve the vendor reload route while the backend is migrated. */
#undef TARGET_LRA_P
#define TARGET_LRA_P hook_bool_void_false

#undef TARGET_CAN_USE_DOLOOP_P
#define TARGET_CAN_USE_DOLOOP_P can_use_doloop_if_innermost

struct gcc_target targetm = TARGET_INITIALIZER;
