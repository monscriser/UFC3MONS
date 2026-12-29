#pragma once
#include "ufc3_init.h"
#include <rex/hook.h>
#include <rex/logging.h>
#include <algorithm>
#include <cmath>
#include <cstdint>

// Ring intermissions use three entries, indexed by round. Extended fights
// can otherwise read allocator metadata and try to load a nonexistent prop.
// Keep the original entries and use the existing card mesh from the player's
// game. The object loader uses the low four decimal digits for IDs >= 2000.
namespace round_card {
// The supplied ring card contains the number in its diffuse map. Draw only
// the central numeral panel, keeping the artwork and the material's alpha.
static bool digit(int n, float x, float y) {
  constexpr unsigned mask[] = {63,6,91,79,102,109,125,7,127,111};
  const unsigned bits=mask[n];
  const float a=std::abs(x);
  if(a>1 || std::abs(y)>1 || a+std::abs(y)>1.81f) return false;
  if(a<.92f && ((y<-.67f && (bits&1)) || (y>.67f && (bits&8)) ||
                 (std::abs(y)<.16f && (bits&64)))) return true;
  if(n==1 && x>.02f && y<-.58f && y>-.86f-x*.2f) return true;
  return (x>.47f && (bits&(y<0?2:4))) || (x<-.47f && (bits&(y<0?32:16)));
}
static bool ink(int number, float x, float y) {
  y=(y-239)/82;
  x=x-256+12*y;
  if(number<10) return digit(number,x/57,y);
  return digit(1,(x+74)/35,y) || digit(number%10,(x-(number==11?16:29))/39,y);
}
static void level(uint8_t* pixels, int scale, int pitch, int number) {
  // Linear big-endian BC3. Each 16-bit word is byte swapped. The smallest
  // mip still has a 512-byte row stride. Leave the alpha block untouched.
  for(int y=0;y<512;y+=4*scale) for(int x=0;x<512;x+=4*scale) {
    int dx=std::abs(x+2*scale-256),dy=std::abs(y+2*scale-240);
    if(dx>104 || dy>104 || dx+dy>182) continue;
    auto* block=pixels+(y/(4*scale))*pitch+(x/(4*scale))*16;
    unsigned indices=0;
    for(int j=0;j<4;j++) for(int i=0;i<4;i++){
      unsigned samples=0;
      for(int v=0;v<2;v++) for(int u=0;u<2;u++)
        samples+=ink(number,x+(i+.25f+u*.5f)*scale,y+(j+.25f+v*.5f)*scale);
      constexpr unsigned palette[]={1,3,2,2,0};
      indices|=palette[samples]<<(2*(4*j+i));
    }
    block[8]=0xff; block[9]=0xff;
    block[10]=0x10; block[11]=0x82;
    for(unsigned i=0;i<4;i++) block[12+(i^1)]=uint8_t(indices>>(8*i));
  }
}
static thread_local unsigned active=0;
static void paint(uint8_t* base, uint32_t p) {
  const auto desc=REX_LOAD_U32(p+80);
  if(!desc || REX_LOAD_U32(p+36)!=512 || REX_LOAD_U32(p+40)!=512 ||
     REX_LOAD_U32(p+92)!=0x1a200054 || REX_LOAD_U32(desc+28)!=0x04000002 ||
     REX_LOAD_U32(desc+36)!=0x003fe1ff || REX_LOAD_U32(desc+44)!=0xc0) return;
  const auto data=REX_LOAD_U32(desc+32), mips=REX_LOAD_U32(desc+48);
  if((data&0xe0000fff)!=0xe0000054 || (mips&0xe0000fff)!=0xe0000a00) return;
  // The descriptors retain guest virtual addresses. Use the same platform
  // mapping as the game's BC3 upload, including the Windows E-range offset.
  if(data>=0xfffbf000 || mips>=0xfffe9000) return;
  auto* top=REX_RAW_ADDR(data&0xfffff000u);
  auto* small=REX_RAW_ADDR(mips&0xfffff000u);
  REXLOG_INFO("[ufc-round-card] number={}",active);
  level(top,1,2048,active);
  level(small,2,1024,active);
  level(small+65536,4,512,active);
  level(small+81920,8,512,active);
}
}
extern "C" void __imp__sub_82BFA690(PPCContext&,uint8_t*);
REX_HOOK_RAW(sub_82BFA690){
 const unsigned id=REX_LOAD_U32(ctx.r3.u32+16);
 auto previous=round_card::active;
 round_card::active=(id%10000==440 && id>=40440 && id<=160440)?id/10000:0;
 __imp__sub_82BFA690(ctx,base);
 round_card::active=previous;
}

extern "C" void __imp__sub_822BCD70(PPCContext&,uint8_t*);
REX_HOOK_RAW(sub_822BCD70) {
  const uint32_t src=ctx.r4.u32;
  if (ctx.r5.u32!=3 || ctx.r6.u32!=0 || ctx.r7.u32!=1440 || !src ||
      REX_LOAD_U32(src)!=1440 || REX_LOAD_U32(src+4)!=1440 || REX_LOAD_U32(src+8)!=1441) {
    __imp__sub_822BCD70(ctx,base);
    return;
  }
  // The guest copies this array synchronously. Reserve a guest frame with
  // a parameter save area, so no caller data or archive is overwritten.
  const auto sp=ctx.r1.u64;
  ctx.r1.u64-=160;
  const uint32_t array=ctx.r1.u32+80;
  for(unsigned i=0;i<16;++i) {
    const uint32_t id=i<3?REX_LOAD_U32(src+4*i):(i+1)*10000+440;
    REX_STORE_U32(array+4*i,id);
  }
  ctx.r4.u64=array;
  ctx.r5.u64=16;
  __imp__sub_822BCD70(ctx,base);
  ctx.r1.u64=sp;
}

// Texture registration runs synchronously on the model loader thread.
// Filter by exact texture name as well as the card's BC3 layout.
extern "C" void __imp__sub_8277E068(PPCContext&,uint8_t*);
REX_HOOK_RAW(sub_8277E068) {
  const auto p=ctx.r5.u32;
  if(round_card::active && p && REX_LOAD_U32(p+16)==0x726f756e &&
     REX_LOAD_U32(p+20)==0x64626f61 && REX_LOAD_U32(p+24)==0x72640000) {
    round_card::paint(base,p);
  }
  __imp__sub_8277E068(ctx,base);
}
