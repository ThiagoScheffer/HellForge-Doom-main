#pragma once
typedef unsigned long mz_ulong;
#define MZ_OK 0
extern int mz_uncompress(unsigned char*,mz_ulong*,const unsigned char*,mz_ulong);
