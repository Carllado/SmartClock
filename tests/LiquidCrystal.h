#define LED_BUILTIN 13
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cassert>
#define HIGH 1
#define LOW 0
#define INPUT_PULLUP 2
#define OUTPUT 3
#define F(x) x
uint32_t tick; uint32_t millis(){return tick;}
int pins[20],modes[20];
void pinMode(int p,int m){modes[p]=m;}
int digitalRead(int p){return pins[p];}
void digitalWrite(int p,int v){assert((p==6||p==13) && modes[p]==OUTPUT);pins[p]=v;}
struct Port{void begin(int){} int available(){return 0;}char read(){return 0;}template<class T> void print(T){}template<class T>void println(T){}} Serial;
struct LiquidCrystal{
char row[2][17]={}; int x,y;
LiquidCrystal(int,int,int,int,int,int){}
void begin(int,int){} void setCursor(int a,int b){x=a;y=b;}
void write(uint8_t c){assert(x>=0&&x<16&&y<2);row[y][x++]=c;}
};
