/* Adapted from the vendor backend.
   Source: https://github.com/GravisZro/BA2-toolchain/blob/077e3c7483dd3af8f4f5a27af5700afdc5211348/gcc-4.7.4-ba-r36379.tar.xz */
/*
 * Assembly functions for software multiplication and division.
 */

#define ENTRY(symbol)	\
	.align 4	;\
	.global symbol	;\
symbol:

#ifdef L__mulsi3
ENTRY(__mulsi3)
	bt.movi	r6,0
	b.beqi	r3,0,mulsi_label3
	bt.movi	r5,0
	b.andi	r7,r3,1
	b.add	r6,r5,r4
	b.sfnei	r7,0
	b.cmov	r5,r6,r5
	b.srli	r3,r3,1
	b.beqi	r3,0,mulsi_label2
mulsi_label1:
	b.slli	r8,r4,1
	b.andi	r6,r3,1
	bt.add	r8,r5
	b.sfnei	r6,0
	b.cmov	r5,r8,r5
	b.srli	r6,r3,1
	b.beqi	r6,0,mulsi_label2
	b.slli	r7,r4,2
	b.andi	r8,r6,1
	bt.add	r7,r5
	b.sfnei	r8,0
	b.cmov	r5,r7,r5
	b.srli	r6,r3,2
	b.beqi	r6,0,mulsi_label2
	b.slli	r7,r4,3
	b.andi	r6,r6,1
	bt.add	r7,r5
	b.sfnei	r6,0
	b.cmov	r5,r7,r5
	b.srli	r6,r3,3
	b.beqi	r6,0,mulsi_label2
	b.slli	r8,r4,4
	b.andi	r7,r6,1
	bt.add	r8,r5
	b.sfnei	r7,0
	b.cmov	r5,r8,r5
	b.srli	r6,r3,4
	b.beqi	r6,0,mulsi_label2
	b.slli	r8,r4,5
	b.andi	r6,r6,1
	bt.add	r8,r5
	b.sfnei	r6,0
	b.cmov	r5,r8,r5
	b.srli	r6,r3,5
	b.beqi	r6,0,mulsi_label2
	b.slli	r7,r4,6
	b.andi	r8,r6,1
	bt.add	r7,r5
	b.sfnei	r8,0
	b.cmov	r5,r7,r5
	b.srli	r6,r3,6
	b.beqi	r6,0,mulsi_label2
	b.slli	r7,r4,7
	b.andi	r6,r6,1
	bt.add	r7,r5
	b.sfnei	r6,0
	b.cmov	r5,r7,r5
	b.srli	r3,r3,7
	b.beqi	r3,0,mulsi_label2
	b.slli	r4,r4,8
	b.andi	r7,r3,1
	b.add	r6,r5,r4
	b.sfnei	r7,0
	b.cmov	r5,r6,r5
	b.srli	r3,r3,1
	b.bnei	r3,0,mulsi_label1
mulsi_label2:
	bt.mov	r6,r5
mulsi_label3:
	bt.mov	r3,r6
	b.jr	r9
#endif

#ifdef L__udivsi3
ENTRY(__udivsi3)
	b.entri		7,0
	bt.mov		r10,r3
	bt.mov		r11,r4
	bt.movi		r3,-1
	b.beqi		r4,0,udivsi_label5
	b.bgtu		r4,r10,udivsi_label4
	bt.movi		r3,1
	b.beq		r4,r10,udivsi_label5
	b.ori		r4,r0,32
	bt.movi		r6,0
	b.srli		r5,r10,31
	b.slli		r7,r6,1
	b.or		r6,r5,r7
	b.slli		r8,r10,1
	b.addi		r3,r4,-1
	bt.mov		r4,r3
	b.bleu		r11,r6,udivsi_label2
udivsi_label1:
	bt.mov		r10,r8
	b.srli		r5,r8,31
	b.slli		r14,r6,1
	b.or		r6,r5,r14
	b.slli		r8,r8,1
	b.addi		r4,r3,-1
	b.bleu		r11,r6,udivsi_label2
	bt.mov		r10,r8
	b.srli		r5,r8,31
	b.slli		r15,r6,1
	b.or		r6,r5,r15
	b.slli		r8,r8,1
	b.addi		r4,r3,-2
	b.bleu		r11,r6,udivsi_label2
	bt.mov		r10,r8
	b.srli		r5,r8,31
	b.slli		r13,r6,1
	b.or		r6,r5,r13
	b.slli		r8,r8,1
	b.addi		r4,r3,-3
	b.bleu		r11,r6,udivsi_label2
	bt.mov		r10,r8
	b.srli		r5,r8,31
	b.slli		r12,r6,1
	b.or		r6,r5,r12
	b.slli		r8,r8,1
	b.addi		r4,r3,-4
	b.bleu		r11,r6,udivsi_label2
	bt.mov		r10,r8
	b.srli		r5,r8,31
	b.slli		r4,r6,1
	b.or		r6,r5,r4
	b.slli		r8,r8,1
	b.addi		r4,r3,-5
	b.bleu		r11,r6,udivsi_label2
	bt.mov		r10,r8
	b.srli		r5,r8,31
	b.slli		r7,r6,1
	b.or		r6,r5,r7
	b.slli		r8,r8,1
	b.addi		r4,r3,-6
	b.bleu		r11,r6,udivsi_label2
	bt.mov		r10,r8
	b.srli		r5,r8,31
	b.slli		r14,r6,1
	b.or		r6,r5,r14
	b.slli		r8,r8,1
	b.addi		r4,r3,-7
	b.bleu		r11,r6,udivsi_label2
	bt.mov		r10,r8
	b.srli		r5,r10,31
	b.slli		r7,r6,1
	b.or		r6,r5,r7
	b.slli		r8,r10,1
	b.addi		r3,r4,-1
	bt.mov		r4,r3
	b.bgtu		r11,r6,udivsi_label1
udivsi_label2:
	b.beqi		r4,-1,udivsi_label4
	b.srli		r6,r6,1
	bt.movi		r14,0
	bt.movi		r3,0
	b.addi		r15,r4,1
	b.andi		r12,r4,3
	b.beqi		r12,0,udivsi_label7
	b.slli		r10,r6,1
	b.or		r6,r5,r10
	b.sub		r4,r6,r11
	bt.movi		r13,1
	b.sfltsi	r4,0
	b.cmov		r5,r0,r13
	bt.mov		r10,r8
	b.slli		r7,r3,1
	b.or		r3,r5,r7
	b.sfeqi		r5,0
	b.cmov		r6,r6,r4
	bt.addi		r14,1
	b.srli		r5,r8,31
	b.slli		r8,r8,1
	b.beqi		r12,1,udivsi_label7
	b.beqi		r12,2,udivsi_label3
	b.slli		r6,r6,1
	b.or		r12,r5,r6
	b.sub		r4,r12,r11
	b.sfltsi	r4,0
	b.cmov		r5,r0,r13
	b.slli		r7,r3,1
	b.or		r3,r5,r7
	b.sfeqi		r5,0
	b.cmov		r6,r12,r4
	bt.addi		r14,1
	b.srli		r5,r8,31
	b.slli		r8,r8,1
udivsi_label3:
	b.slli		r10,r6,1
	b.or		r12,r5,r10
	b.sub		r4,r12,r11
	b.sfltsi	r4,0
	b.cmov		r5,r0,r13
	bt.mov		r10,r8
	b.slli		r13,r3,1
	b.or		r3,r5,r13
	b.sfeqi		r5,0
	b.cmov		r6,r12,r4
	bt.addi		r14,1
	b.srli		r5,r8,31
	b.slli		r8,r8,1
	b.j		udivsi_label7
udivsi_label4:
	bt.movi		r3,0
udivsi_label5:
	b.reti		7,0
udivsi_label6:
	b.srli		r6,r8,31
	b.slli		r5,r10,2
	b.slli		r8,r4,1
	b.or		r6,r6,r8
	b.sub		r3,r6,r11
	b.sfltsi	r3,0
	b.cmov		r4,r0,r13
	b.slli		r7,r12,1
	b.or		r8,r4,r7
	b.sfeqi		r4,0
	b.cmov		r12,r6,r3
	b.srli		r5,r5,31
	b.slli		r4,r10,3
	b.slli		r3,r12,1
	b.or		r12,r5,r3
	b.sub		r3,r12,r11
	b.sfltsi	r3,0
	b.cmov		r6,r0,r13
	b.slli		r7,r8,1
	b.or		r7,r6,r7
	b.sfeqi		r6,0
	b.cmov		r8,r12,r3
	b.srli		r3,r4,31
	b.slli		r5,r8,1
	b.or		r12,r3,r5
	b.sub		r8,r12,r11
	b.sfltsi	r8,0
	b.cmov		r6,r0,r13
	b.slli		r10,r10,4
	b.slli		r7,r7,1
	b.or		r3,r6,r7
	b.sfeqi		r6,0
	b.cmov		r6,r12,r8
	bt.addi		r14,4
	b.srli		r5,r10,31
	b.slli		r8,r10,1
udivsi_label7:
	b.slli		r12,r6,1
	b.or		r6,r5,r12
	b.sub		r4,r6,r11
	bt.movi		r13,1
	b.sfltsi	r4,0
	b.cmov		r5,r0,r13
	b.slli		r7,r3,1
	b.or		r12,r5,r7
	b.sfeqi		r5,0
	b.cmov		r4,r6,r4
	b.addi		r3,r14,1
	b.bne		r3,r15,udivsi_label6
	bt.mov		r3,r12
	b.reti		7,0
#endif

#ifdef L__divsi3
ENTRY(__divsi3)
	b.entri 2,0
	b.addi	r5,r3,0
	b.addi	r10,r0,0
	b.addi	r3,r0,0
	b.bges	r5,r0,1f

	b.addi	r10,r0,1
	b.sub	r5,r0,r5
1:
	b.bges	r4,r0,1f
	b.addi	r10,r10,1
	b.sub	r4,r0,r4
1:
	b.addi	r3,r5,0
	b.jal	__udivsi3
	b.bnei	r10,1,1f
	b.sub	r3,r0,r3
1:
	b.reti	2,0
#endif

#ifdef L__umodsi3
ENTRY(__umodsi3)
	b.entri		5,0
	bt.mov		r10,r3
	b.beqi		r4,0,umodsi_label6
	b.bgtu		r4,r10,umodsi_label6
	bt.movi		r3,0
	b.beq		r4,r10,umodsi_label6
	b.ori		r11,r0,32
	bt.movi		r5,0
	b.srli		r6,r10,31
	b.slli		r7,r5,1
	b.or		r5,r6,r7
	b.slli		r8,r10,1
	b.addi		r3,r11,-1
	bt.mov		r11,r3
	b.bleu		r4,r5,umodsi_label2
umodsi_label1:
	bt.mov		r10,r8
	b.srli		r6,r8,31
	b.slli		r12,r5,1
	b.or		r5,r6,r12
	b.slli		r8,r8,1
	b.addi		r11,r3,-1
	b.bleu		r4,r5,umodsi_label2
	bt.mov		r10,r8
	b.srli		r6,r8,31
	b.slli		r13,r5,1
	b.or		r5,r6,r13
	b.slli		r8,r8,1
	b.addi		r11,r3,-2
	b.bleu		r4,r5,umodsi_label2
	bt.mov		r10,r8
	b.srli		r6,r8,31
	b.slli		r7,r5,1
	b.or		r5,r6,r7
	b.slli		r8,r8,1
	b.addi		r11,r3,-3
	b.bleu		r4,r5,umodsi_label2
	bt.mov		r10,r8
	b.srli		r6,r8,31
	b.slli		r11,r5,1
	b.or		r5,r6,r11
	b.slli		r8,r8,1
	b.addi		r11,r3,-4
	b.bleu		r4,r5,umodsi_label2
	bt.mov		r10,r8
	b.srli		r6,r8,31
	b.slli		r12,r5,1
	b.or		r5,r6,r12
	b.slli		r8,r8,1
	b.addi		r11,r3,-5
	b.bleu		r4,r5,umodsi_label2
	bt.mov		r10,r8
	b.srli		r6,r8,31
	b.slli		r13,r5,1
	b.or		r5,r6,r13
	b.slli		r8,r8,1
	b.addi		r11,r3,-6
	b.bleu		r4,r5,umodsi_label2
	bt.mov		r10,r8
	b.srli		r6,r8,31
	b.slli		r7,r5,1
	b.or		r5,r6,r7
	b.slli		r8,r8,1
	b.addi		r11,r3,-7
	b.bleu		r4,r5,umodsi_label2
	bt.mov		r10,r8
	b.srli		r6,r10,31
	b.slli		r7,r5,1
	b.or		r5,r6,r7
	b.slli		r8,r10,1
	b.addi		r3,r11,-1
	bt.mov		r11,r3
	b.bgtu		r4,r5,umodsi_label1
umodsi_label2:
	b.srli		r3,r5,1
	b.beqi		r11,-1,umodsi_label6
	bt.movi		r12,0
	b.addi		r13,r11,1
	b.andi		r11,r11,3
	b.beqi		r11,0,umodsi_label5
	b.slli		r10,r3,1
	b.or		r7,r6,r10
	b.sub		r5,r7,r4
	bt.mov		r10,r8
	b.sfltsi	r5,0
	b.cmov		r3,r7,r5
	bt.addi		r12,1
	b.srli		r6,r8,31
	b.slli		r8,r8,1
	b.beqi		r11,1,umodsi_label5
	b.beqi		r11,2,umodsi_label3
	b.slli		r5,r3,1
	b.or		r11,r6,r5
	b.sub		r6,r11,r4
	b.sfltsi	r6,0
	b.cmov		r3,r11,r6
	bt.addi		r12,1
	b.srli		r6,r8,31
	b.slli		r8,r8,1
umodsi_label3:
	b.slli		r10,r3,1
	b.or		r7,r6,r10
	b.sub		r6,r7,r4
	bt.mov		r10,r8
	b.sfltsi	r6,0
	b.cmov		r3,r7,r6
	bt.addi		r12,1
	b.srli		r6,r8,31
	b.slli		r8,r8,1
	b.slli		r7,r3,1
	b.or		r11,r6,r7
	b.sub		r6,r11,r4
	b.sfltsi	r6,0
	b.cmov		r3,r11,r6
	b.addi		r5,r12,1
	b.beq		r5,r13,umodsi_label6
umodsi_label4:
	b.srli		r11,r8,31
	b.slli		r6,r10,2
	b.slli		r8,r3,1
	b.or		r7,r11,r8
	b.sub		r5,r7,r4
	b.sfltsi	r5,0
	b.cmov		r11,r7,r5
	b.srli		r3,r6,31
	b.slli		r5,r10,3
	b.slli		r8,r11,1
	b.or		r11,r3,r8
	b.sub		r7,r11,r4
	b.sfltsi	r7,0
	b.cmov		r8,r11,r7
	b.srli		r3,r5,31
	b.slli		r6,r8,1
	b.or		r11,r3,r6
	b.sub		r8,r11,r4
	b.slli		r10,r10,4
	b.sfltsi	r8,0
	b.cmov		r3,r11,r8
	bt.addi		r12,4
	b.srli		r6,r10,31
	b.slli		r8,r10,1
umodsi_label5:
	b.slli		r7,r3,1
	b.or		r11,r6,r7
	b.sub		r6,r11,r4
	b.sfltsi	r6,0
	b.cmov		r3,r11,r6
	b.addi		r5,r12,1
	b.bne		r5,r13,umodsi_label4
umodsi_label6:
	b.reti		5,0
#endif

#ifdef L__modsi3
ENTRY(__modsi3)
	b.entri	2,0
	b.addi	r10,r0,0
	b.bges	r3,r0,1f
	b.addi	r10,r0,1
	b.sub	r3,r0,r3
1:
	b.bges	r4,r0,1f
	b.sub	r4,r0,r4
1:
	b.jal	__umodsi3
	b.bnei	r10,1,1f
	b.sub	r3,r0,r3
1:
	b.reti	2,0
#endif
