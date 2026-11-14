/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Its indirect call must preserve the ordinary caller's incoming r15. */
__attribute__((noinline, noclone))
static unsigned plus_one (unsigned argument) { return argument + 1; }
unsigned (*volatile ordinary_callback) (unsigned) = plus_one;
__attribute__((noinline, noclone))
unsigned mixed_callee (unsigned a, unsigned b, unsigned c, unsigned d,
                       unsigned e, unsigned f, unsigned g)
{
  return ordinary_callback (a + b + c + d + e + f + g);
}
