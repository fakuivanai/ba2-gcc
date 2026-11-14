/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Original minimum reproducer for the pinned vendor EH relaxation path.
   The first FDE's advance_loc4 can shrink, moving the second range field.
   Both FDEs carry an absolute LSDA pointer behind a size-four augmentation. */

.text
.global first
.global first_cfa
.global first_end
.type first,@function
first:
  b.entri 1,1
  bw.ori r7,r0,ordinary_diff
first_cfa:
  b.jal helper
  b.reti 1,1
first_end:
.size first,first_end-first
.global second
.global second_cfa
.global second_end
.type second,@function
second:
  b.entri 1,1
  bw.ori r7,r0,ordinary_diff
second_cfa:
  b.jal helper
  b.reti 1,1
second_end:
.size second,second_end-second
helper:
  b.jr r9

.data
.global ordinary_diff
ordinary_diff: .4byte helper-first

.section .gcc_except_table,"a",@progbits
.global first_lsda
.global second_lsda
first_lsda: .4byte 0x11223344
second_lsda: .4byte 0x55667788

.section .eh_frame,"aw",@progbits
frame:
  .4byte cie_end-cie_body
cie_body:
  .4byte 0
  .byte 3
  .string "zL"
  .byte 1,0x7c,9
  .byte 1,0
  .byte 0x0c,1,0
  .balign 4
cie_end:
  .4byte first_fde_end-first_fde_body
first_fde_body:
  .4byte first_fde_body-frame
  .4byte first
  .4byte first_end-first
  .byte 4
  .4byte first_lsda
  .byte 4
  .4byte first_cfa-first
  .byte 0x0e,8,0x89,1
  .balign 4
first_fde_end:
  .4byte second_fde_end-second_fde_body
second_fde_body:
  .4byte second_fde_body-frame
  .4byte second
  .4byte second_end-second
  .byte 4
  .4byte second_lsda
  .byte 4
  .4byte second_cfa-second
  .byte 0x0e,8,0x89,1
  .balign 4
second_fde_end:
