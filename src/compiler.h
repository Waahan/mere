#pragma once

#include "chunk.h"
#include "scanner.h"

Chunk compile(Scanner&& scanner);
