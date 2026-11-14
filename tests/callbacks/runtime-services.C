/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Original finite controls for the single-threaded freestanding C++ runtime. */
#include <exception>
#include <new>

static volatile unsigned initializations;
static volatile unsigned seed = 37;
static volatile unsigned live_exceptions;

struct once_value {
  unsigned value;
  once_value () : value (seed) { ++initializations; }
};

__attribute__((noinline, noclone))
static unsigned local_value ()
{
  static once_value object;
  return object.value;
}

struct payload {
  unsigned value;
  explicit payload (unsigned v) : value (v) { ++live_exceptions; }
  payload (const payload &other) : value (other.value) { ++live_exceptions; }
  ~payload () { --live_exceptions; }
};

static void terminate_handler () { }
static void allocation_handler () { }

int main ()
{
  std::terminate_handler previous_terminate = std::set_terminate (terminate_handler);
  if (std::get_terminate () != terminate_handler
      || std::set_terminate (previous_terminate) != terminate_handler)
    return 1;
  std::new_handler previous_new = std::set_new_handler (allocation_handler);
  if (std::get_new_handler () != allocation_handler
      || std::set_new_handler (previous_new) != allocation_handler)
    return 2;

  if (local_value () != 37)
    return 3;
  seed = 91;
  if (local_value () != 37 || initializations != 1)
    return 4;

  std::exception_ptr retained;
  try { throw payload (73); }
  catch (const payload &object) {
    if (object.value != 73)
      return 5;
    retained = std::current_exception ();
  }
  if (!retained || live_exceptions == 0)
    return 6;
  {
    std::exception_ptr copy (retained);
    std::exception_ptr assigned;
    assigned = copy;
    retained = std::exception_ptr ();
    copy = std::exception_ptr ();
    try { std::rethrow_exception (assigned); }
    catch (const payload &object) {
      if (object.value != 73 || !std::current_exception ())
        return 7;
    }
  }
  return live_exceptions == 0 ? 0 : 8;
}
