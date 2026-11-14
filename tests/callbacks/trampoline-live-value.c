/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A defined unsigned-arithmetic control for live values across a trampoline. */
volatile unsigned chain_input = 7;
volatile unsigned inputs[7] = {11, 13, 17, 19, 23, 29, 31};

__attribute__((noinline, noclone))
static unsigned
invoke (unsigned (*function) (unsigned), unsigned argument)
{
  unsigned a = inputs[0];
  unsigned b = inputs[1];
  unsigned c = inputs[2];
  unsigned d = inputs[3];
  unsigned e = inputs[4];
  unsigned f = inputs[5];
  unsigned g = inputs[6];
  unsigned result = function (argument);
  return result + a + b + c + d + e + f + g;
}

int
main (void)
{
  unsigned captured = chain_input;
  unsigned nested (unsigned argument)
  {
    return captured + argument;
  }
  return invoke (nested, 5) == 155 ? 0 : 1;
}
