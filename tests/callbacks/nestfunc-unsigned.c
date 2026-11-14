/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Adapted from GCC 15.3.0 gcc/testsuite/gcc.c-torture/execute/nestfunc-3.c,
   source SHA256 36e09b03bf4fb33aff71bf3b149530a02194a8f3955e5d7b210548e1aeb1c8e6.
   The only semantic edit replaces each long with unsigned long, making all
   accumulation/subtraction wrap defined. Expected low 32-bit result is retained.
   Provenance: https://gcc.gnu.org/git/?p=gcc.git;a=blob;f=gcc/testsuite/gcc.c-torture/execute/nestfunc-3.c;hb=releases/gcc-15.3.0 */
/* { dg-require-effective-target trampolines } */

void abort (void);
void exit (int);

extern unsigned long foo (unsigned long, unsigned long, unsigned long (*) (unsigned long, unsigned long));
extern unsigned long use (unsigned long (*) (unsigned long, unsigned long), unsigned long, unsigned long);

int
main (void)
{
  unsigned long sum = 0;
  unsigned long i;

  unsigned long nested_0 (unsigned long a, unsigned long b)
    {
      if (a > 2 * b)
        return a - b;
      else
        return b - a;
    }

  unsigned long nested_1 (unsigned long a, unsigned long b)
    {
      return use (nested_0, b, a) + sum;
    }

  unsigned long nested_2 (unsigned long a, unsigned long b)
    {
      return nested_1 (b, a);
    }

  for (i = 0; i < 10; ++i)
    {
      unsigned long j;

      for (j = 0; j < 10; ++j)
        {
          unsigned long k;

          for (k = 0; k < 10; ++k)
            sum += foo (i, j > k ? j - k : k - j, nested_2);
        }
    }

  if ((sum & 0xffffffff) != 0xbecfcbf5)
    abort ();

  exit (0);
}

unsigned long
use (unsigned long (* func)(unsigned long, unsigned long), unsigned long a, unsigned long b)
{
  return func (b, a);
}

unsigned long
foo (unsigned long a, unsigned long b, unsigned long (* func) (unsigned long, unsigned long))
{
  return func (a, b);
}
