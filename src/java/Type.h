#pragma once

#include <memory>
#include <cstdint>

// Standard fixed-width integer types
typedef std::int8_t  byte_t;
typedef std::uint8_t ubyte_t;

typedef std::uint16_t char_t;
typedef std::uint16_t uchar_t;

typedef std::int16_t  short_t;
typedef std::uint16_t ushort_t;

// Use explicit 'int' (32-bit) and 'long long' (64-bit) types across all platforms.
// This resolves C++ name mangling discrepancies on 64-bit host compilers (LP64)
// while preventing std::min/max template argument deduction failures on MIPS (PS2/PSP)
// and devkitARM (3DS) toolchains.
typedef int                int_t;
typedef unsigned int       uint_t;
typedef long long          long_t;
typedef unsigned long long ulong_t;

// Java primitive type aliases matching JVM specification size guarantees
typedef byte_t   jbyte;
typedef short_t  jshort;
typedef int_t    jint;
typedef long_t   jlong;
typedef float    jfloat;
typedef double   jdouble;
typedef bool     jboolean;
typedef char_t   jchar;

// Convenience floating-point and boolean aliases
typedef float  float_t;
typedef double double_t;
typedef bool   bool_t;
