// Language-only C++20 probe. No hosted C++ library is required.
template<class Value>
concept Addable = requires(Value value) { value + value; };

consteval unsigned expected_value() { return 42; }

template<Addable Value>
constexpr Value twice(Value value) { return value + value; }

static_assert(twice(21u) == expected_value());

extern "C" unsigned modern_language_probe(unsigned value)
{
    return twice(value);
}
