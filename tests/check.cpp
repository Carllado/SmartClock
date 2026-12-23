#include "../SmartClock_FastUrgent/SmartClock_FastUrgent.ino"
void waitMs(unsigned n){while(n--){tick++;loop();}}
void press(int p){pins[p]=0; waitMs(35);pins[p]=1;waitMs(35);}
void rtc(int h,int m,int s){Wire.d[0]=toBcd(s);Wire.d[1]=toBcd(m);Wire.d[2]=toBcd(h);waitMs(105);}
int main(){
for(int &p:pins)p=1;
pins[4]=0;setup();waitMs(500);assert(!pins[6] && phase==IDLE_VIEW);pins[4]=1;waitMs(80);
press(4);assert(phase==WAIT_DEMO);puts(lcd.row[1]);rtc(14,26,7);assert(!pins[6]);rtc(14,26,8);
assert(phase==ALERTING && pins[6]==pins[13]);puts(lcd.row[1]);press(5);assert(!pins[6]&&phase==SLEEPING);puts(lcd.row[1]);
waitMs(9700);assert(!pins[6]);waitMs(420);assert(phase==ALERTING);press(2);assert(!pins[6]&&phase==IDLE_VIEW);
tick=0xfffffa00;press(4);rtc(14,26,18);assert(phase==ALERTING);waitMs(29800);assert(phase==ALERTING);waitMs(210);assert(!pins[6]);
rtc(23,59,55);press(4);Wire.d[4]=0x19;rtc(0,0,4);assert(!pins[6]);rtc(0,0,5);assert(phase==ALERTING);press(2);
press(2);assert(phase==EDIT_HOUR);press(4);press(2);press(3);press(2);press(2);
assert(alarmHour==8 && alarmMinute==59 && dailyEnabled);puts(lcd.row[1]);
rtc(8,59,0);assert(phase==ALERTING&&!demo);press(5);assert(!pins[6]);waitMs(299800);assert(!pins[6]);waitMs(320);assert(phase==ALERTING);press(2);waitMs(500);assert(!pins[6]);
press(3);assert(!dailyEnabled);Wire.d[4]=0x20;rtc(8,59,15);assert(!pins[6]);press(3);waitMs(200);assert(!pins[6]);Wire.d[4]=0x21;rtc(8,59,0);assert(phase==ALERTING);waitMs(60150);assert(!pins[6]);
press(2);press(3);press(5);assert(alarmHour==8&&phase==IDLE_VIEW);press(4);rtc(8,59,10);assert(phase==ALERTING);Wire.fail=true;waitMs(150);assert(!pins[6]&&dailyEnabled);Wire.fail=false;Wire.d[15]=128;waitMs(200);assert(!pins[6]&&strstr(lcd.row[0],"Set clock"));assert(!Wire.writes);
setClockOnce("SET 2026-12-18 14:30:00");assert(Wire.writes==8);loop();assert(strstr(lcd.row[0],"14:30:00"));
puts("PASS LCD, green, yellow, dismissal, auto-stop, daily edit and cancel, 5 min snooze, midnight, no double fire, disable, I2C fault, OSF and SET.");
}
