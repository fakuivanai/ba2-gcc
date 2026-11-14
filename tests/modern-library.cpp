#include <expected>
#include <optional>
#include <span>

enum class LookupError { out_of_range };

std::expected<unsigned, LookupError> lookup(std::span<const unsigned> values,
                                          unsigned position)
{
    if (position >= values.size())
        return std::unexpected(LookupError::out_of_range);
    return values[position];
}

extern "C" unsigned modern_library_probe(const unsigned *values,
                                         unsigned length, unsigned position)
{
    const auto result = lookup(std::span<const unsigned>(values, length), position);
    const std::optional<unsigned> value = result ? std::optional<unsigned>(*result)
                                                 : std::nullopt;
    return value.value_or(0);
}
