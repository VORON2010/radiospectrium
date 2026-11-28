#pragma once
#include "sim_core.h"
struct SPIClass { void begin(int = 0, int = 0, int = 0, int = 0) {} };
inline SPIClass SPI;
