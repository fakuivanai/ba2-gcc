/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Defined callback ABI controls: register, stack, variadic, void and wide. */
typedef unsigned (*six_fn) (unsigned, unsigned, unsigned, unsigned, unsigned, unsigned);
typedef unsigned (*eight_fn) (unsigned, unsigned, unsigned, unsigned, unsigned, unsigned, unsigned, unsigned);
typedef unsigned (*variadic_fn) (unsigned, ...);
volatile unsigned captured_input = 9;
volatile unsigned observed;

__attribute__((noinline, noclone))
static unsigned call_six (six_fn f) { return f (1, 2, 3, 4, 5, 6); }
__attribute__((noinline, noclone))
static unsigned call_eight (eight_fn f) { return f (1, 2, 3, 4, 5, 6, 7, 8); }
__attribute__((noinline, noclone))
static unsigned call_variadic (variadic_fn f) { return f (8, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u); }
__attribute__((noinline, noclone))
static void call_void (void (*f) (void)) { f (); }
__attribute__((noinline, noclone))
static unsigned long long call_wide (unsigned long long (*f) (unsigned)) { return f (5); }

int main (void)
{
  unsigned captured = captured_input;
  unsigned six (unsigned a, unsigned b, unsigned c, unsigned d, unsigned e, unsigned f)
  { return captured + a + b + c + d + e + f; }
  unsigned eight (unsigned a, unsigned b, unsigned c, unsigned d, unsigned e, unsigned f, unsigned g, unsigned h)
  { return captured + a + b + c + d + e + f + g + h; }
  unsigned variadic (unsigned count, ...)
  {
    __builtin_va_list args;
    unsigned sum = captured;
    unsigned i;
    __builtin_va_start (args, count);
    for (i = 0; i < count; ++i)
      sum += __builtin_va_arg (args, unsigned);
    __builtin_va_end (args);
    return sum;
  }
  void no_result (void) { observed = captured + 2; }
  unsigned long long wide (unsigned argument)
  { return ((unsigned long long) captured << 32) | argument; }

  if (call_six (six) != 30 || call_eight (eight) != 45
      || call_variadic (variadic) != 45)
    return 1;
  call_void (no_result);
  if (observed != 11 || call_wide (wide) != (((unsigned long long) 9 << 32) | 5))
    return 2;
  return 0;
}
