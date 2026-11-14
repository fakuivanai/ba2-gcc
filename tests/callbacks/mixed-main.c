/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Ordinary old/new call compatibility, including an outgoing stack argument. */
extern unsigned mixed_callee (unsigned, unsigned, unsigned, unsigned, unsigned, unsigned, unsigned);
volatile unsigned mixed_values[7] = {101, 103, 107, 109, 113, 127, 131};
int main (void)
{
  unsigned a = mixed_values[0];
  unsigned b = mixed_values[1];
  unsigned c = mixed_values[2];
  unsigned d = mixed_values[3];
  unsigned e = mixed_values[4];
  unsigned f = mixed_values[5];
  unsigned g = mixed_values[6];
  unsigned result = mixed_callee (1, 2, 3, 4, 5, 6, 7);
  return result == 29 && a + b + c + d + e + f + g == 791 ? 0 : 1;
}
