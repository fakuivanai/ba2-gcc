/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Headerless C++ indirect-call control for private slim-LTO tool selection. */
volatile unsigned lto_values[7] = {11, 13, 17, 19, 23, 29, 31};
__attribute__((noinline, noclone))
static unsigned plus_seven (unsigned argument) { return argument + 7; }
unsigned (*volatile lto_callback) (unsigned) = plus_seven;
__attribute__((noinline, noclone))
static unsigned invoke (unsigned argument)
{
  unsigned a = lto_values[0];
  unsigned b = lto_values[1];
  unsigned c = lto_values[2];
  unsigned d = lto_values[3];
  unsigned e = lto_values[4];
  unsigned f = lto_values[5];
  unsigned g = lto_values[6];
  return lto_callback (argument) + a + b + c + d + e + f + g;
}
int main (void) { return invoke (5) == 155 ? 0 : 1; }
