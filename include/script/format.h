#pragma once

#include "as/string.h"
#include "types.h"

// The buffers of the formatting natives (0x710251e328): one conversion of the format at a time
// (then sprint's result), the format with every conversion turned into %s, and the converted
// arguments.
extern char s_FormatSpec[0x100];
extern char s_Format[0x100];
extern char s_FormatArgs[10][0x100];

// Converts the arguments the conversions of `fmt` name (strings the script passes, read back
// with sscanf) into `args`, and writes the format that prints them into `format`
// (0x7100317410; not decompiled yet).
const char* FormatArgs(char* spec, char* format, char (*args)[0x100], const as::string& fmt,
                       const as::string& p0, const as::string& p1, const as::string& p2,
                       const as::string& p3, const as::string& p4, const as::string& p5,
                       const as::string& p6, const as::string& p7, const as::string& p8,
                       const as::string& p9);
