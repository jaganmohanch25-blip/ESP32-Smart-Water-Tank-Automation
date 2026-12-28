#pragma once
#include <stdint.h>
struct Control {
  enum Mode { AUTO_FILL, SWITCH_ON, SWITCH_OFF, CLOUD_ON, CLOUD_OFF };
  Mode mode=AUTO_FILL;
  bool running=false, trip=false;
  uint32_t started=0, limit=600000;
  void step(uint32_t now, bool wet, bool full, int event=-1) {
    // Codes 0/1 switch, 2/3 MQTT, 4 automatic, 5 local fault reset.
    if (running && uint32_t(now-started)>=limit) trip=true;
    if (event==5 && trip && !running) { trip=false; mode=SWITCH_OFF; }
    if (trip || full) {
      running=false;
      mode=AUTO_FILL;
      return;
    }
    if (event==0) mode=SWITCH_OFF;
    if (event==1) mode=SWITCH_ON;
    if (event==2) mode=CLOUD_OFF;
    if (event==3) mode=CLOUD_ON;
    if (event==4) mode=AUTO_FILL;
    bool demand=mode==AUTO_FILL ? (running || !wet) :
                mode==SWITCH_ON || mode==CLOUD_ON;
    if (demand && !running) started=now;
    running=demand;
  }
  const char* source() const {
    return mode==AUTO_FILL?"AUTO":mode<=SWITCH_OFF?"SWITCH":"CLOUD";
  }
};
