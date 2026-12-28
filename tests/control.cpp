#include "../TankController/Control.h"
#include <cassert>
#include <cstdio>
int main(){
  Control t;
  t.step(0,true,false); assert(!t.running);
  t.step(1,false,false);assert(t.running);
  t.step(2,true,false);assert(t.running);
  t.step(3,true,false,2);assert(!t.running);
  t.step(4,false,false);assert(!t.running);
  t.step(5,true,false,1);assert(t.running);
  t.step(6,true,false,2);assert(!t.running);
  t.step(7,true,false,3);assert(t.running);
  t.step(8,true,false,0);assert(!t.running);
  t.step(9,false,false,4);assert(t.running);
  for(int event=-1;event<=5;event++){
    t.step(10,true,true,event);assert(!t.running);
    t.step(11,false,true,event);assert(!t.running);
  }
  t.step(12,true,false);assert(!t.running);
  t.limit=100;
  t.step(20,false,false);
  t.step(119,true,false,3);assert(t.running);
  t.step(120,true,false,1);assert(!t.running && t.trip);
  t.step(121,false,false,3);assert(!t.running && t.trip);
  t.step(122,false,false,5);assert(!t.running && !t.trip);
  t.step(123,false,false,4);assert(t.running);
  Control w;w.limit=10;w.step(UINT32_MAX-5,false,false);
  w.step(3,false,false);assert(w.running);
  w.step(4,false,false);assert(w.trip && !w.running);
  puts("Control tests passed");
}
