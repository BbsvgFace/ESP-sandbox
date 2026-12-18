// Doom on ESP32-S3 (N16R8) + ILI9341 320x240 SPI + analog joystick.
// Game code: github.com/kilograham/rp2040-doom (GPL-2.0), built as plain Chocolate Doom.
#include <SPI.h>
#include <LittleFS.h>
#include "esp_partition.h"
#include "esp_ota_ops.h"

// ---- wiring
#define TFT_CS 15
#define TFT_DC 2
#define TFT_SCK 14
#define TFT_MOSI 13
#define TFT_MISO 12
#define TFT_BL 21
#define JOY_X 47
#define JOY_Y 48
#define JOY_SW 45
#define BTN_MENU 0          // the BOOT button
#define TFT_HZ 40000000
#define TFT_MADCTL 0x28     // landscape, BGR. 0xE8 = upside down
#define JOY_INVERT_X 0
#define JOY_INVERT_Y 0

enum { K_RIGHT=0xae, K_LEFT=0xac, K_UP=0xad, K_DOWN=0xaf, K_ESC=27, K_ENTER=13, K_FIRE=0x80+0x1d, K_USE=32 };

extern "C" {
  void D_DoomMain(void); void s3_alloc(void); void s3_key(int key, int down);
  extern int myargc; extern char **myargv; extern uint8_t menuactive;
  const uint8_t *s3_wad; unsigned s3_wad_len;
}

// ---- display: core 0 converts and sends while core 1 runs the game
static uint8_t *front; static uint16_t fpal[256]; static SemaphoreHandle_t idle_, go_; static volatile uint32_t frames;
static void cmd(uint8_t c, const uint8_t *d=nullptr, int n=0){ digitalWrite(TFT_DC,0); digitalWrite(TFT_CS,0); SPI.write(c); digitalWrite(TFT_DC,1); if(n) SPI.writeBytes(d,n); digitalWrite(TFT_CS,1); }
#define C(c,...) do{ const uint8_t a[]={__VA_ARGS__}; cmd(c,a,sizeof a);}while(0)
static uint32_t hz=TFT_HZ;
// Panel power state: 0x9C = awake, display on. Read slowly; reads are far slower than writes on these panels.
static uint8_t tftPower(){ SPI.setFrequency(2000000); digitalWrite(TFT_DC,0); digitalWrite(TFT_CS,0); SPI.write(0x0A); digitalWrite(TFT_DC,1); uint8_t v=SPI.transfer(0); digitalWrite(TFT_CS,1); SPI.setFrequency(hz); return v; }
static bool tftInit(){
  for(int tries=0;tries<4;tries++){
    SPI.setFrequency(4000000);                       // commands go slowly, only pixels go fast
    cmd(0x01); delay(150); cmd(0x11); delay(150);    // reset, wake
    C(0xCF,0x00,0xC1,0x30); C(0xED,0x64,0x03,0x12,0x81); C(0xE8,0x85,0x00,0x78); C(0xCB,0x39,0x2C,0x00,0x34,0x02); C(0xF7,0x20); C(0xEA,0x00,0x00);
    C(0xC0,0x23); C(0xC1,0x10); C(0xC5,0x3E,0x28); C(0xC7,0x86); C(0xB1,0x00,0x18); C(0xB6,0x08,0x82,0x27); C(0xF2,0x00); C(0x26,0x01);
    C(0xE0,0x0F,0x31,0x2B,0x0C,0x0E,0x08,0x4E,0xF1,0x37,0x07,0x10,0x03,0x0E,0x09,0x00); C(0xE1,0x00,0x0E,0x14,0x03,0x11,0x07,0x31,0xC1,0x48,0x08,0x0F,0x0C,0x31,0x36,0x0F);
    C(0x3A,0x55); C(0x36,TFT_MADCTL); cmd(0x20); cmd(0x13); cmd(0x29); delay(50);
    C(0x2A,0,0,1,0x3F); C(0x2B,0,0,0,0xEF);
    uint8_t p=tftPower(); Serial.printf("TFT init power=%02X (want 9C) pixel clock=%lu\n",p,(unsigned long)hz);
    if(p==0x9C) return true;
  }
  return false;
}
static void tftFill(uint16_t c){ static uint16_t row[320]; for(auto&p:row) p=__builtin_bswap16(c); digitalWrite(TFT_DC,0); digitalWrite(TFT_CS,0); SPI.write(0x2C); digitalWrite(TFT_DC,1); for(int y=0;y<240;y++) SPI.writeBytes((uint8_t*)row,sizeof row); digitalWrite(TFT_CS,1); }
static void tftSelfTest(){   // visible check at power-on: 3 backlight blinks on white, then red, green, blue
  tftFill(0xFFFF); for(int i=0;i<3;i++){ digitalWrite(TFT_BL,0); delay(350); digitalWrite(TFT_BL,1); delay(350); }
  for(uint16_t c:{0xF800,0x07E0,0x001F}){ tftFill(c); delay(900); }
  Serial.println("TFT self-test done");
}
static void tftBegin(){

  pinMode(TFT_CS,OUTPUT); digitalWrite(TFT_CS,1); pinMode(TFT_DC,OUTPUT); pinMode(TFT_BL,OUTPUT); digitalWrite(TFT_BL,1);
  // display RESET is wired to the board's RST pin, so it resets together with the ESP32
  SPI.begin(TFT_SCK,TFT_MISO,TFT_MOSI,-1); tftInit(); tftSelfTest();
}
static void displayTask(void*){
  static uint16_t line[320*8];
  for(;;){
    xSemaphoreTake(go_,portMAX_DELAY);
    digitalWrite(TFT_DC,0); digitalWrite(TFT_CS,0); SPI.write(0x2C); digitalWrite(TFT_DC,1);
    for(int y=0;y<240;y+=8){
      uint16_t*o=line;
      for(int k=0;k<8;k++){ const uint8_t*s=front+((y+k)*200/240)*320; for(int x=0;x<320;x++) *o++=fpal[*s++]; }  // 200 -> 240 rows = original 4:3 shape
      SPI.writeBytes((uint8_t*)line,sizeof line);
    }
    digitalWrite(TFT_CS,1); frames++;
    if(frames%64==0){ uint8_t p=tftPower(); if(p!=0x9C){ Serial.printf("TFT lost: power=%02X at %lu Hz\n",p,(unsigned long)hz); tftInit(); } }  // loose jumper: wake the panel again and carry on
    xSemaphoreGive(idle_); vTaskDelay(1);
  }
}
extern "C" void s3_show(const uint8_t*fb,const uint16_t*pal){ xSemaphoreTake(idle_,portMAX_DELAY); memcpy(front,fb,64000); memcpy(fpal,pal,512); xSemaphoreGive(go_); }

// ---- input
// GPIO47/48 have no ADC, so the stick is read as low/centre/high: at mid voltage the weak
// internal pulls win (reads 1 with pull-up, 0 with pull-down); near a rail they cannot.
// ponytail: depends on the pot resting near the input threshold; move VRx/VRy to GPIO5/6 and use analogRead for real analog.
static int axis(int pin){ pinMode(pin,INPUT_PULLUP); delayMicroseconds(8); int u=digitalRead(pin); pinMode(pin,INPUT_PULLDOWN); delayMicroseconds(8); int d=digitalRead(pin); return u==d ? (u?1:-1) : 0; }
struct Key{ int code; uint8_t want, is; uint32_t until; };
static Key keys[]={{K_LEFT},{K_RIGHT},{K_UP},{K_DOWN},{K_FIRE},{K_USE},{K_ENTER},{K_ESC}};
enum{LEFT_,RIGHT_,UP_,DOWN_,FIRE_,USE_,ENTER_,ESC_};
static volatile int jx,jy,jb;
static void dump(){ Serial.setTxTimeoutMs(1000); Serial.printf("\nFRAME\n"); static const char h[]="0123456789abcdef"; char b[129]; b[128]=0;
  for(int i=0;i<256;i++) Serial.printf("%04x",fpal[i]); Serial.println();
  for(int i=0;i<64000;i+=64){ for(int k=0;k<64;k++){ b[k*2]=h[front[i+k]>>4]; b[k*2+1]=h[front[i+k]&15]; } Serial.println(b);} Serial.println("ENDFRAME"); Serial.setTxTimeoutMs(20); }
extern "C" void s3_poll_input(void){
  static uint32_t last,stat,lf; uint32_t t=millis(); if(t-last<10) return; last=t;
  // an axis must read the same twice in a row
  static int px,py; int x=axis(JOY_X),y=axis(JOY_Y); if(x==px) jx=x; if(y==py) jy=y; px=x; py=y;
  jb=!digitalRead(JOY_SW); bool menuBtn=!digitalRead(BTN_MENU);
  static uint32_t held; if(!menuBtn) held=t; else if(t-held>2000) ESP.restart();   // hold BOOT for 2 s: back to the desk pet
  int X=JOY_INVERT_X?-jx:jx, Y=JOY_INVERT_Y?-jy:jy;
  while(Serial.available()){ int c=Serial.read(), k=-1; switch(c){case'a':k=LEFT_;break;case'd':k=RIGHT_;break;case'w':k=UP_;break;case's':k=DOWN_;break;case'f':k=FIRE_;break;case' ':k=USE_;break;case'e':k=ENTER_;break;case'q':k=ESC_;break;case'P':dump();break;} if(k>=0) keys[k].until=t+150; }
  keys[LEFT_].want=X<0; keys[RIGHT_].want=X>0; keys[UP_].want=Y<0; keys[DOWN_].want=Y>0;
  keys[FIRE_].want=jb&&!menuactive; keys[ENTER_].want=jb&&menuactive; keys[ESC_].want=menuBtn;
  keys[USE_].want=Y<0&&!menuactive&&(t%600<150);      // one button only: walking into a door opens it
  for(auto&k:keys){ uint8_t w=k.want||(int32_t)(k.until-t)>0; if(w!=k.is){ k.is=w; s3_key(k.code,w);} }
  if(t-stat>5000){ Serial.printf("STAT fps=%.1f joy=%d,%d btn=%d heap=%u psram=%u stack=%u\n",(frames-lf)*1000.0/(t-stat),jx,jy,jb,(unsigned)ESP.getFreeHeap(),(unsigned)ESP.getFreePsram(),(unsigned)uxTaskGetStackHighWaterMark(NULL)); stat=t; lf=frames; }
}

static void doomTask(void*){
  static char*av[]={(char*)"doom",(char*)"-iwad",(char*)"doom1.wad",(char*)"-config",(char*)"/fs/default.cfg",(char*)"-extraconfig",(char*)"/fs/extra.cfg",(char*)"-savedir",(char*)"/fs",nullptr};
  myargc=9; myargv=av; s3_alloc(); D_DoomMain(); vTaskDelete(NULL);
}
// If the desk pet is installed next to Doom, the next reset goes back to it.
static void nextBootIsPet(){ const esp_partition_t*p=esp_partition_find_first(ESP_PARTITION_TYPE_APP,ESP_PARTITION_SUBTYPE_APP_OTA_0,NULL); if(p&&p!=esp_ota_get_running_partition()) esp_ota_set_boot_partition(p); }
void setup(){
  nextBootIsPet();
  Serial.begin(115200); Serial.setTxTimeoutMs(20); delay(300);
  pinMode(JOY_SW,INPUT_PULLUP); pinMode(BTN_MENU,INPUT_PULLUP);
  if(!LittleFS.begin(true,"/fs",5,"spiffs")) Serial.println("no save storage");
  const esp_partition_t*p=esp_partition_find_first(ESP_PARTITION_TYPE_DATA,(esp_partition_subtype_t)0x40,"wad");
  esp_partition_mmap_handle_t h; const void*m=nullptr;
  if(!p||esp_partition_mmap(p,0,p->size,ESP_PARTITION_MMAP_DATA,&m,&h)!=ESP_OK||memcmp(m,"IWAD",4)){ for(;;){Serial.println("WAD missing from flash at 0x310000"); delay(2000);} }
  s3_wad=(const uint8_t*)m; s3_wad_len=4196020;
  front=(uint8_t*)heap_caps_calloc(1,64000,MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT); if(!front) front=(uint8_t*)ps_calloc(1,64000);
  idle_=xSemaphoreCreateBinary(); go_=xSemaphoreCreateBinary(); xSemaphoreGive(idle_);
  tftBegin();
  xTaskCreatePinnedToCore(displayTask,"tft",4096,NULL,2,NULL,0);
  xTaskCreatePinnedToCore(doomTask,"doom",32768,NULL,1,NULL,1);
}
void loop(){ vTaskDelete(NULL); }

