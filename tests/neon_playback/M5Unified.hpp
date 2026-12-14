#pragma once
#include <cassert>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <lgfx/v1/misc/colortype.hpp>
struct {void println(const char* s) {fprintf(stderr,"%s\n",s);assert(false);}} Serial;
struct DisplayMock {
 uint16_t img[200][320]{}; int draws=0;
 void startWrite() {++draws;}
 void endWrite() {}
 // LGFXBase::create_pc(): default raw uint16_t buffers have panel byte order.
 static uint16_t panel(uint16_t c) {return __builtin_bswap16(c);}
 static uint16_t panel(lgfx::rgb565_t c) {
  lgfx::swap565_t wire; wire=c; return __builtin_bswap16(wire.raw);
 }
 template<class T> void pushImage(int x,int y,int w,int h,const T* p) {
  assert(x>=0 && x+w<=320 && y>=0 && y+h<=200);
  if(y<32)assert(x>=60 && x+w<=258);
  for(int i=0;i<h;++i)for(int j=0;j<w;++j)img[y+i][x+j]=panel(p[w*i+j]);
 }
};
struct {DisplayMock Display;} M5;
