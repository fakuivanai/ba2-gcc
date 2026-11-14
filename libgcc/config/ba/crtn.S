/* Adapted from the vendor backend.
   Source: https://github.com/GravisZro/BA2-toolchain/blob/077e3c7483dd3af8f4f5a27af5700afdc5211348/gcc-4.7.4-ba-r36379.tar.xz */
	.section .init, "ax"
	b.lwz	r10,0(r1)
	b.lwz	r9,4(r1)
	b.addi	r1,r1,8
	b.jr	r9

	.section .fini, "ax"
	b.lwz	r10,0(r1)
	b.lwz	r9,4(r1)
	b.addi	r1,r1,8
	b.jr	r9
