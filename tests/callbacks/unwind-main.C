/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Natural live values only; no register-bound assembly or hosted headers. */
extern "C" void invoke_nested_throw (unsigned);
extern "C" void throw_from_cpp (void) { throw 7u; }
volatile unsigned unwind_values[7] = {101, 103, 107, 109, 113, 127, 131};
int main (void)
{
  unsigned a = unwind_values[0];
  unsigned b = unwind_values[1];
  unsigned c = unwind_values[2];
  unsigned d = unwind_values[3];
  unsigned e = unwind_values[4];
  unsigned f = unwind_values[5];
  unsigned g = unwind_values[6];
  unsigned caught = 0;
  try { invoke_nested_throw (7); }
  catch (unsigned value) { caught = value; }
  return caught == 7 && a + b + c + d + e + f + g == 791 ? 0 : 1;
}
