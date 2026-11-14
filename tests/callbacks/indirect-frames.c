/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Neither caller has an explicit r15 use; inspect its indirect-call frame. */
extern unsigned direct_target (unsigned);
__attribute__((noinline, noclone))
void indirect_void (void (*function) (void)) { function (); }
__attribute__((noinline, noclone))
unsigned indirect_value (unsigned (*function) (unsigned), unsigned argument)
{ return function (argument); }
__attribute__((noinline, noclone))
unsigned direct_value (unsigned argument) { return direct_target (argument); }
