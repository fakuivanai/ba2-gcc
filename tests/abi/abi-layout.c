#include "abi-probes.h"
#define ABI_SIZE(T) sizeof(T), __alignof__(T)
#define ABI_OFFSET(T, member) __builtin_offsetof(T, member)
const abi_u32 abi_layout_words[] __attribute__((section(".abi_layout"),used)) = {
    0x42413201,
    ABI_SIZE(char), ABI_SIZE(short), ABI_SIZE(int), ABI_SIZE(long),
    ABI_SIZE(long long), ABI_SIZE(void *), ABI_SIZE(float), ABI_SIZE(double),
    ABI_SIZE(long double), ABI_SIZE(__SIZE_TYPE__), ABI_SIZE(__PTRDIFF_TYPE__),
    ABI_SIZE(__WCHAR_TYPE__), ABI_SIZE(_Bool), ABI_SIZE(__builtin_va_list),
    ABI_SIZE(enum abi_small_enum), ABI_SIZE(enum abi_signed_enum), ABI_SIZE(enum abi_wide_enum),
    ABI_SIZE(struct abi_s3), ABI_SIZE(struct abi_s5), ABI_SIZE(struct abi_s8), ABI_SIZE(struct abi_s9),
    ABI_SIZE(struct abi_layout), ABI_OFFSET(struct abi_layout, wide),
    ABI_OFFSET(struct abi_layout, small), ABI_OFFSET(struct abi_layout, signed_value),
    ABI_OFFSET(struct abi_layout, half), ABI_OFFSET(struct abi_layout, last),
    ABI_SIZE(struct abi_packed), ABI_OFFSET(struct abi_packed, wide), ABI_OFFSET(struct abi_packed, last),
    ABI_SIZE(struct abi_bits), ABI_OFFSET(struct abi_bits, tail),
    (char)-1 < 0, __ABI__, __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
};
const struct abi_bits abi_bit_values __attribute__((section(".abi_bits"),used)) = {5, 41, 21, 0x7e};
