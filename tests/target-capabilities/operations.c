/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Compiler output only. No physical instruction availability is assumed. */
#define OPERATIONS(TYPE, SIZE) \
TYPE cap_sync_value_##SIZE (volatile TYPE *p, TYPE expected, TYPE desired) \
{ return __sync_val_compare_and_swap (p, expected, desired); } \
int cap_sync_bool_##SIZE (volatile TYPE *p, TYPE expected, TYPE desired) \
{ return __sync_bool_compare_and_swap (p, expected, desired); } \
void cap_sync_branch_##SIZE (volatile TYPE *p, TYPE expected, TYPE desired, volatile unsigned *out) \
{ if (__sync_bool_compare_and_swap (p, expected, desired)) *out = 1; } \
TYPE cap_add_new_##SIZE (volatile TYPE *p, TYPE value) \
{ return __sync_add_and_fetch (p, value); } \
TYPE cap_add_old_##SIZE (volatile TYPE *p, TYPE value) \
{ return __sync_fetch_and_add (p, value); } \
int cap_atomic_cas_##SIZE (volatile TYPE *p, TYPE *expected, TYPE desired) \
{ return __atomic_compare_exchange_n (p, expected, desired, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST); } \
TYPE cap_exchange_##SIZE (volatile TYPE *p, TYPE desired) \
{ return __atomic_exchange_n (p, desired, __ATOMIC_SEQ_CST); }
OPERATIONS (unsigned char, 1)
OPERATIONS (unsigned short, 2)
OPERATIONS (unsigned, 4)
OPERATIONS (unsigned long long, 8)

int cap_test_and_set (volatile unsigned char *p)
{ return __atomic_test_and_set (p, __ATOMIC_SEQ_CST); }
int cap_is_lock_free (unsigned size, const volatile void *p)
{ return __atomic_is_lock_free (size, p); }
