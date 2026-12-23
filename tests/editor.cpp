#include "../SmartClock_FastUrgent/SmartClock_FastUrgent.ino"
void waitMs(unsigned n){while(n--){tick++;loop();}}
void press(int p){pins[p]=0;waitMs(35);pins[p]=1;waitMs(35);}
void nextFields(int n){while(n--) press(2);}
int main(){
 for(auto &p:pins)p=1;
 setup(); waitMs(180);
 press(5);assert(editingClock&&fieldIndex==0); puts(lcd.row[0]);puts(lcd.row[1]);
 press(4);press(5);assert(!editingClock&&!Wire.writes&&!EEPROM.writes);waitMs(3600);
 press(5);nextFields(4);press(4);nextFields(2);puts(lcd.row[0]);puts(lcd.row[1]);
 assert(!Wire.writes&&fieldIndex==6);press(2);
 assert(!editingClock&&Wire.writes==8&&Wire.d[1]==0x26&&Wire.d[0]==0);puts(lcd.row[1]);
 assert(strstr(lcd.row[1],"Clock saved")&&strstr(lcd.row[0],"14:26:00"));
 assert(setClockOnce("SET 2028-01-31 23:59:59"));waitMs(200);press(5);press(2);press(4);assert(draft[2]==29);
 nextFields(4);press(3);assert(draft[5]==59);nextFields(2);assert(Wire.d[4]==0x29&&Wire.d[5]==2&&Wire.d[0]==0x59);
 assert(setClockOnce("SET 2027-01-31 23:59:59"));waitMs(200);press(5);press(2);press(4);assert(draft[2]==28);press(5);
 Wire.d[15]=128;waitMs(3600);assert(strstr(lcd.row[1],"Yellow to edit"));press(5);assert(editingClock);press(5);assert(Wire.d[15]==128);
 press(5);assert(editingClock);nextFields(7);assert(!editingClock&&!(Wire.d[15]&0x80)&&!pins[6]);assert(strstr(lcd.row[1],"Clock saved"));
 tick=0xfffff000;press(5);assert(editingClock);int writes=Wire.writes;
 int oldYear=draft[0];pins[4]=0;waitMs(1100);pins[4]=1;waitMs(120);assert(draft[0]!=oldYear);waitMs(120150);assert(!editingClock&&Wire.writes==writes);
 press(5);Wire.fail=true;waitMs(150);assert(!editingClock&&!pins[6]);Wire.fail=false;waitMs(250);
 assert(!EEPROM.writes);
 assert(setClockOnce("SET 2026-12-18 06:59:55"));waitMs(180);press(3);press(5);assert(editingClock&&dailyEnabled);
 Wire.d[0]=0;Wire.d[1]=0;Wire.d[2]=7;waitMs(120);assert(!editingClock&&phase==ALERTING&&pins[6]==pins[13]);
 press(5);assert(phase==SLEEPING&&!editingClock&&!pins[6]);press(2);assert(!pins[6]);assert(EEPROM.writes==1);
 puts("PASS offline confirm, cancel, time lost, leap and non-leap day, repeat, timeout, rollover, fault, preemption, no alarm-setting writes.");
}
