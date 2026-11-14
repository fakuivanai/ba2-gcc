/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Native exit wrapper for these model controls. It preserves main's result
   instead of relying on the SDK CRT to preserve it through finalization.
   These fixtures do not qualify process-exit destructor handling. */
extern int __real_main (int, char **, char **);
extern void __real__exit (int) __attribute__((noreturn));

void __wrap_exit (int status) { __real__exit (status); }
void __wrap__exit (int status) { __real__exit (status); }
void __wrap_abort (void) { __real__exit (1); }
void __wrap_main (int argc, char **argv, char **envp)
{
  __real__exit (__real_main (argc, argv, envp));
}
