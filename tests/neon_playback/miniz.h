#pragma once
#include <zlib.h>
struct tinfl_decompressor {};
#define tinfl_init(x) ((void)0)
#define TINFL_FLAG_PARSE_ZLIB_HEADER 1
#define TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF 4
#define TINFL_STATUS_DONE Z_OK
int tinfl_decompress(tinfl_decompressor*, const uint8_t* input, size_t* n, uint8_t*, uint8_t* data, size_t* size, int){uLongf len=*size; int result=uncompress(data,&len,input,*n); *size=len;return result;}
