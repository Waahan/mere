#pragma once

#include <string_view>

#include "chunk.h"

size_t disassembleInstruction(const Chunk& chunk, size_t offset);
void disassembleChunk(const Chunk& chunk);
void disassembleAll(const Chunk& chunk, std::string_view name);
