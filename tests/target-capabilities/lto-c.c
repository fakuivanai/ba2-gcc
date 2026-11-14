/* SPDX-License-Identifier: GPL-3.0-or-later */
/* No runtime dependencies: suitable for early front-end LTO links. */
volatile unsigned lto_input = 17;
__attribute__((noinline, noclone))
static unsigned value (unsigned argument) { return lto_input + argument; }
int main (void) { return value (1) == 18 ? 0 : 1; }
