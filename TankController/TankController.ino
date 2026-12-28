#include <driver/gpio.h>
#include <esp_system.h>
#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <PubSubClient.h>
#include <WebServer.h>
#include <Preferences.h>
#include <time.h>
#include "Control.h"
#include "Settings.h"

constexpr int RELAY=22, TOP=27, BOTTOM=25, MANUAL=13, LOW_LED=26, HIGH_LED=33;
Control tank;
Preferences prefs;
bool saved=false, previousTrip=false;
QueueHandle_t commands, snapshots;
struct Report { char json[256]; };
WebServer web(80);
WiFiClientSecure tls;
PubSubClient mqtt(tls);
Report latest={"{}"};
uint32_t nonce=0;
const char page[] PROGMEM=R"HTML(
<!doctype html><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Tank monitor</title><style>
body{background:#082436;color:#e5f5ff;font:18px system-ui;margin:8vh auto;width:min(90%,460px)}
h1{font-size:24px}strong{font-size:40px;color:#50e4cc}section{background:#14394c;padding:20px;border-radius:16px}
small{color:#b7d8ed}</style>
<h1>Water tank / ESP32</h1><section><strong id="level">Connecting</strong>
<p id="pump"></p><p id="details"></p></section><p><small>Read-only · Relay command only, no flow feedback</small></p>
<script>
async function update(){
try{const r=await fetch('/status',{cache:'no-store',signal:AbortSignal.timeout(3000)});
const d=await r.json();if(!d.level)throw Error();
level.textContent=d.level;
pump.textContent=(d.enabled?'Pump request':'Simulation')+(d.motor?' ON':' OFF');
details.textContent=d.trip?'Runtime lockout':d.source+' · '+d.limit_s+' s limit';
}catch(e){level.textContent='Offline';pump.textContent=details.textContent=''}
setTimeout(update,1500)}
update()</script>
)HTML";

// Require the exact compact payload and a fresh, single-use status token.
void received(char*, byte* bytes, unsigned int n) {
  if(!nonce) return;
  for(int i=0;i<3;i++){
    char expected[64];
    snprintf(expected,sizeof expected,"{\"motor\":%d,\"token\":%lu}",i,(unsigned long)nonce);
    if(n==strlen(expected) && !memcmp(bytes,expected,n)){
      int cmd=i+2;
      xQueueOverwrite(commands,&cmd);
      nonce=0;
      return;
    }
  }
}

void network(void*) {
  WiFi.mode(WIFI_STA);
  WiFi.begin(SSID,WIFI_PASS);
  WiFi.setAutoReconnect(true);
  web.on("/",HTTP_GET,[]{web.send_P(200,"text/html",page);});
  web.on("/status",HTTP_GET,[]{web.send(200,"application/json",latest.json);});
  web.begin();
  configTime(0,0,"pool.ntp.org","time.google.com");
  tls.setCACert(CA);
  mqtt.setServer(HOST,8883);
  mqtt.setCallback(received);
  mqtt.setBufferSize(512);
  mqtt.setSocketTimeout(3);
  char id[32];
  snprintf(id,sizeof id,"tank-%llx",(unsigned long long)ESP.getEfuseMac());
  uint32_t retry=0,published=0,wifiRetry=millis();
  bool online=false;
  for(;;){
    delay(15);
    uint32_t now=millis();
    if(WiFi.status()!=WL_CONNECTED){
      if(online){ tls.stop(); online=false; nonce=0; }
      if(now-wifiRetry>=20000){ WiFi.reconnect(); wifiRetry=now; }
      continue;
    }
    if(!online){ Serial.println(WiFi.localIP()); online=true; }
    xQueuePeek(snapshots,&latest,0);
    web.handleClient();
    if(!HOST[0] || !CA[0] || time(nullptr)<1700000000) continue;
    if(!mqtt.connected()){
      nonce=0;
      if(now-retry<10000) continue;
      retry=now;
      if(!mqtt.connect(id,USER,PASS)) continue;
      if(!mqtt.subscribe(SUB)){mqtt.disconnect();continue;}
      published=now-5000;
    }
    if(now-published>=5000 || !nonce){
      published=now;
      nonce=esp_random() | 1U;
      String msg(latest.json);
      msg.remove(msg.length()-1);
      msg+=",\"token\":";
      msg+=String((unsigned long)nonce);
      msg+="}";
      if(!mqtt.publish(PUB,msg.c_str())){nonce=0;mqtt.disconnect();continue;}
    }
    mqtt.loop();
  }
}

struct Input {
  int pin;
  bool raw=false,state=false;
  uint32_t changed=0;
  explicit Input(int p):pin(p){}
  void begin(){pinMode(pin,INPUT_PULLUP);state=raw=digitalRead(pin);changed=millis();}
  bool poll(uint32_t now){
    bool v=digitalRead(pin);
    if(v!=raw){raw=v;changed=now;}
    if(state!=raw && now-changed>=80){state=raw;return true;}
    return false;
  }
};
Input top(TOP),bottom(BOTTOM),manual(MANUAL);
uint32_t bootAt;
void setup(){
  gpio_set_level(GPIO_NUM_22,1);
  pinMode(RELAY,OUTPUT);
  digitalWrite(RELAY,HIGH);
  Serial.begin(115200);
  pinMode(LOW_LED,OUTPUT);pinMode(HIGH_LED,OUTPUT);
  top.begin();bottom.begin();manual.begin();
  saved=prefs.begin("tank",false);
  if(saved){
    uint32_t s=prefs.getUInt("seconds",600);
    if(s>=10 && s<=3600) tank.limit=s*1000;
    previousTrip=tank.trip=prefs.getBool("trip",false);
  }
  commands=xQueueCreate(1,sizeof(int));
  snapshots=xQueueCreate(1,sizeof(Report));
  if(!commands || !snapshots || !saved){
    Serial.println("Startup failure: relay disabled");
    while(true) delay(1000);
  }
  bootAt=millis();
  if(SSID[0]) xTaskCreate(network,"network",12288,nullptr,1,nullptr);
}

void loop(){
  static bool ready=false;
  static uint32_t lastReport=0;
  static String line;
  uint32_t now=millis();
  top.poll(now);bottom.poll(now);
  bool edge=manual.poll(now);
  if(!ready && now-bootAt<500){delay(5);return;}
  ready=true;
  bool wet=!bottom.state;
  bool full=(top.state!=INVERT_TOP) || (top.raw!=INVERT_TOP);
  int cmd=-1;
  xQueueReceive(commands,&cmd,0);
  if(edge) cmd=manual.state?0:1;
  if(Serial.available()){
    char c=Serial.read();
    if(c=='\n'){
      line.trim();
      if(line=="auto")cmd=4;
      if(line=="reset")cmd=5;
      if(line.startsWith("limit ") && !tank.running){
        long seconds=line.substring(6).toInt();
        if(seconds>=10 && seconds<=3600 && prefs.putUInt("seconds",seconds)==4)
          tank.limit=seconds*1000;
      }
      line="";
    }else if(line.length()<40)line+=c;
  }
  tank.step(now,wet,full,cmd);
  digitalWrite(RELAY,DRIVE_RELAY && tank.running?LOW:HIGH);
  digitalWrite(LOW_LED,wet);digitalWrite(HIGH_LED,full);
  if(previousTrip!=tank.trip){
    if(prefs.putBool("trip",tank.trip)) previousTrip=tank.trip;
    else {Serial.println("Fault storage failed");tank.trip=true;digitalWrite(RELAY,HIGH);}
  }
  if(now-lastReport>=1000){
    lastReport=now;
    Report r;
    snprintf(r.json,sizeof r.json,
      "{\"level\":\"%s\",\"motor\":%d,\"enabled\":%d,\"source\":\"%s\",\"trip\":%d,\"limit_s\":%lu}",
      full?(wet?"FULL":"CHECK FLOATS"):wet?"PARTIAL":"EMPTY",
      tank.running,DRIVE_RELAY,tank.source(),tank.trip,(unsigned long)(tank.limit/1000));
    xQueueOverwrite(snapshots,&r);
    Serial.println(r.json);
  }
  delay(5);
}
