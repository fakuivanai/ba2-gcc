/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Headerless C++ and no runtime dependencies for early front-end LTO links. */
volatile unsigned lto_input = 17;
template<unsigned Extra> struct increment {
  __attribute__((noinline, noclone))
  static unsigned value (unsigned argument) { return lto_input + argument + Extra; }
};
int main (void) { return increment<3>::value (1) == 21 ? 0 : 1; }
