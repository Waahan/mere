#pragma once

#include <iostream>
#include <print>

#include <cstdlib>

#define release_assert(condition, errorMessage) \
    if(!(condition))\
    {\
        std::println(std::cerr, "{}:{}:{} \033[31m{}\033[0m", __FILE__, __LINE__, __func__, errorMessage);\
        std::exit(1);\
    }

#ifdef NDEBUG
    #define debug_assert(condition, errorMessage) ((void)0)
#else
    #define debug_assert(condition, errorMessage) release_assert(condition, errorMessage)
#endif
