#pragma once

// The game is Windows code on every platform. Anything it calls, or that calls it, uses its
// calling convention, which on Linux has to be asked for.
#ifdef _WIN32
#define GAME_ABI
#else
#define GAME_ABI __attribute__((ms_abi))
#endif
