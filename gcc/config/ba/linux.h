/* Adapted from the BA vendor backend in gcc-4.7.4-ba-r36379.tar.xz.
   Source: https://github.com/GravisZro/BA2-toolchain/blob/077e3c7483dd3af8f4f5a27af5700afdc5211348/gcc-4.7.4-ba-r36379.tar.xz
   Original copyright and license follow. */
/* Definitions for Beyond Architecture running Linux-based GNU system
   Copyright (C) 2006, 2009, 2010, 2011  Free Software Foundation, Inc.

This file is part of GNU CC.

GNU CC is free software; you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation; either version 2, or (at your option)
any later version.

GNU CC is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; see the file COPYING.  If not, write to
the Free Software Foundation, 59 Temple Place - Suite 330,
Boston, MA 02111-1307, USA.  */

/* elfos.h should have already been included.  Now just override
   any conflicting definitions and add any extras.  */

#define SIZE_TYPE "unsigned int"
#define PTRDIFF_TYPE "int"
#define WCHAR_TYPE "unsigned int"
#define WCHAR_TYPE_SIZE 32

#define GLIBC_DYNAMIC_LINKER "/lib/ld-linux.so.2"

#define TARGET_OS_CPP_BUILTINS()		\
  do						\
    {						\
	LINUX_TARGET_OS_CPP_BUILTINS();		\
    }						\
  while (0)

#undef CPP_SPEC
#define CPP_SPEC "%{posix:-D_POSIX_SOURCE} %{pthread:-D_REENTRANT}"

/* The GNU C++ standard library requires that these macros be defined.  */
#undef CPLUSPLUS_CPP_SPEC
#define CPLUSPLUS_CPP_SPEC "-D_GNU_SOURCE %(cpp)"

/* Options passed to the assembler.  */

#undef ASM_SPEC
#define ASM_SPEC \
  "%{G*} %{mfdpic:-fdpic} -mba2 %{mle:-EL} %{mno-relax:-no-relax}"

/* Options passed to the linker.  */

#undef LINK_SPEC
#define LINK_SPEC							\
  "%{static:-static} %{shared:-shared} %{G*}				\
   %{mle:%{mfdpic:-mba2_fdpicl_linux}					\
	 %{!mfdpic:-mba2_elfl_linux}}					\
   %{!mle:%{mfdpic:-mba2_fdpic_linux}					\
	  %{!mfdpic:-mba2_elf_linux}}					\
   %{mle:-EL} %{mno-relax:-no-relax}					\
   %{!static: %{!dynamic-linker:-dynamic-linker " LINUX_DYNAMIC_LINKER "} \
              %{rdynamic:-export-dynamic}}"

#undef  USER_LABEL_PREFIX
#define USER_LABEL_PREFIX ""

#undef TARGET_HAVE_TLS
#define TARGET_HAVE_TLS true

#undef DEFAULT_STRUCTURE_SIZE_BOUNDARY
#define DEFAULT_STRUCTURE_SIZE_BOUNDARY 8
