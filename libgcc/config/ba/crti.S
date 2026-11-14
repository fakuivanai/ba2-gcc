/* Adapted from the vendor backend.
   Source: https://github.com/GravisZro/BA2-toolchain/blob/077e3c7483dd3af8f4f5a27af5700afdc5211348/gcc-4.7.4-ba-r36379.tar.xz */
	.section .init, "ax"
	.global	_init
	.type	_init,@function
_init:
	b.addi	r1,r1,-8
	b.sw	4(r1),r9
	b.sw	0(r1),r10

	.section .fini, "ax"
	.global	_fini
	.type	_fini,@function
_fini:
	b.addi	r1,r1,-8
	b.sw	4(r1),r9
	b.sw	0(r1),r10
