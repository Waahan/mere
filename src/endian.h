#pragma once

#include <bit>

#include <cstdint>

inline void uint24_to_bytes(uint32_t value, uint8_t* output, std::endian outputFormat)
{
    if(outputFormat == std::endian::native)
    {
        output[0] = value & 0xFF;
        output[1] = (value >> 8) & 0xFF;
        output[2] = (value >> 16) & 0xFF;
    }
    else
    {
        output[0] = (value >> 16) & 0xFF;
        output[1] = (value >> 8) & 0xFF;
        output[2] = value & 0xFF;
    }
}

inline uint32_t bytes_to_uint24(const uint8_t* input, std::endian format)
{
    if(format == std::endian::native)
        return (uint32_t)input[0] | ((uint32_t)input[1] << 8) | ((uint32_t)input[2] << 16);
    else
        return ((uint32_t)input[0] << 16) | ((uint32_t)input[1] << 8) | (uint32_t)input[2];
}
