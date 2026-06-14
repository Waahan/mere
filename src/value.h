#pragma once

#include <format>

using ValueType = float;

inline std::string valueString(ValueType value)
{
    return std::format("{}", value);
}
