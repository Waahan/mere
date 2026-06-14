#pragma once

#include "scanner.h"
#include "chunk.h"

Chunk compile(Scanner&& scanner);
