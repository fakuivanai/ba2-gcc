/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Native link rejection control when no software RMW provider is installed. */
volatile unsigned word = 1;
int main (void)
{
  unsigned expected = 2;
  unsigned old = __sync_val_compare_and_swap (&word, 1, 2);
  unsigned added = __sync_add_and_fetch (&word, 1);
  int changed = __atomic_compare_exchange_n (&word, &expected, 4, 0,
                                             __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
  return old == 1 && added == 3 && !changed ? 0 : 1;
}
