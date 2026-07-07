#pragma once

#include <bit>

template<typename T>
inline T native_to_little(T value)
{
    if constexpr(std::endian::native != std::endian::little)
        value = std::byteswap(value);

    return value;
}

template<typename T>
inline T little_to_native(T value)
{
    if constexpr(std::endian::native != std::endian::little)
        value = std::byteswap(value);

    return value;
}
