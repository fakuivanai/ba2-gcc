/* Instruction-selection probes independent of vendor headers and hardware. */
typedef unsigned long long wide_unsigned;
typedef long long wide_signed;

wide_unsigned multiply_wide(wide_unsigned left, wide_unsigned right)
{
    return left * right;
}
wide_unsigned divide_wide(wide_unsigned left, wide_unsigned right)
{
    return left / right;
}
wide_signed divide_signed(wide_signed left, wide_signed right)
{
    return left / right;
}
unsigned divide_word(unsigned left, unsigned right) { return left / right; }
unsigned remainder_word(unsigned left, unsigned right) { return left % right; }
wide_unsigned shift_wide(wide_unsigned value, unsigned count)
{
    return (value << count) ^ (value >> count);
}
unsigned compare_wide(wide_signed left, wide_signed right)
{
    return left < right ? 17u : left == right ? 31u : 47u;
}
float calculate_float(float left, float right) { return left * right + left / right; }
double calculate_double(double left, double right) { return left * right + left / right; }
wide_signed convert_double(double value) { return (wide_signed)value; }
double convert_wide(wide_unsigned value) { return (double)value; }
unsigned leading_zeroes(unsigned value) { return __builtin_clz(value); }
unsigned byte_swap(unsigned value) { return __builtin_bswap32(value); }

struct __attribute__((packed)) packed_value {
    unsigned char tag;
    unsigned value;
    unsigned short tail;
};
unsigned read_packed(const struct packed_value *value) { return value->value; }
void write_packed(struct packed_value *destination, unsigned value)
{
    destination->value = value;
}
unsigned read_volatile(const volatile unsigned *address) { return *address; }
void write_volatile(volatile unsigned *address, unsigned value) { *address = value; }

extern unsigned consume_bytes(unsigned char *bytes, unsigned length);
unsigned dynamic_frame(unsigned length)
{
    unsigned char *bytes = __builtin_alloca(length);
    for (unsigned index = 0; index < length; ++index)
        bytes[index] = (unsigned char)index;
    return consume_bytes(bytes, length);
}

unsigned choose_value(unsigned index)
{
    switch (index) {
    case 0: return 19;
    case 1: return 83;
    case 2: return 7;
    case 3: return 41;
    case 4: return 23;
    case 5: return 97;
    case 6: return 13;
    case 7: return 59;
    default: return 0;
    }
}

void force_trap(void) { __builtin_trap(); }
