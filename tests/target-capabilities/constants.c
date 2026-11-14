/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Compile-time capability observations, independent of target execution. */
#ifdef __GCC_HAVE_SYNC_COMPARE_AND_SWAP_4
# define HAVE_WORD_CAS 1
#else
# define HAVE_WORD_CAS 0
#endif
const unsigned capability_words[5] __attribute__((section(".capability"))) = {
  HAVE_WORD_CAS,
  __GCC_ATOMIC_INT_LOCK_FREE,
  __GCC_ATOMIC_POINTER_LOCK_FREE,
  __atomic_always_lock_free (sizeof (unsigned), 0),
  __atomic_always_lock_free (sizeof (void *), 0)
};
