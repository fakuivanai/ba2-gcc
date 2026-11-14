/* SPDX-License-Identifier: GPL-3.0-or-later */
/* C trampoline and indirect caller participate in an exception unwind. */
extern void throw_from_cpp (void);
__attribute__((noinline, noclone))
void unwind_indirect (void (*function) (void)) { function (); }
__attribute__((noinline, noclone))
void invoke_nested_throw (unsigned captured)
{
  __attribute__((noinline, noclone))
  void nested (void)
  {
    if (captured == 7)
      throw_from_cpp ();
  }
  unwind_indirect (nested);
}
