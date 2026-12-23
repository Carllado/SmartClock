#include "../SmartClock_FastUrgent/SmartClock_FastUrgent.ino"
void waitMs(unsigned n){while(n--){tick++;loop();}}
void press(int p){pins[p]=0; waitMs(35);pins[p]=1;waitMs(35);}
void reboot(){
  tick=0;
  phase=IDLE_VIEW;demo=false;events=0;firstPoll=true;lastPoll=0;
  firedMinute=0xffffffffUL;firstValidMinute=true;
  alarmHour=23;alarmMinute=59;dailyEnabled=false;
  memset(previousRows,0,sizeof previousRows);
  memset(raw,0,sizeof raw);memset(held,0,sizeof held);memset(armedKey,0,sizeof armedKey);memset(changed,0,sizeof changed);
  for(auto &p:pins)p=1;
  setup();waitMs(150);puts(lcd.row[1]);
}
int main(){
  reboot();assert(!dailyEnabled && alarmHour==7 && !alarmMinute && !EEPROM.writes);
  press(2);press(4);press(2);press(4);press(4);assert(!EEPROM.writes);press(2);press(2);
  assert(strstr(lcd.row[1],"Saved 08:02 ON")&&EEPROM.writes==1);
  reboot();assert(strstr(lcd.row[1],"Loaded 08:02 ON")&&EEPROM.writes==1);
  press(2);press(2);press(2);press(2);assert(EEPROM.writes==1);press(3);assert(EEPROM.writes==2);
  reboot();assert(strstr(lcd.row[1],"Loaded 08:02 OFF"));press(2);press(4);press(5);reboot();
  assert(!dailyEnabled&&alarmHour==8&&alarmMinute==2&&EEPROM.writes==2);
  press(4);waitMs(200);press(2);assert(EEPROM.writes==2);
  press(3);assert(EEPROM.writes==3); Wire.d[2]=0x08;Wire.d[1]=0x02;reboot();
  assert(!pins[6]&&dailyEnabled);waitMs(4000);assert(!pins[6]&&EEPROM.writes==3);
  Wire.d[4]=0x19;waitMs(200);assert(phase==ALERTING);press(2);reboot();assert(!pins[6]&&dailyEnabled);
  Wire.d[15]=128;reboot();assert(strstr(lcd.row[0],"Set clock")&&dailyEnabled&&!pins[6]);
  setClockOnce("SET 2026-12-18 08:02:05");waitMs(150);assert(!pins[6]&&dailyEnabled&&EEPROM.writes==3);
  EEPROM.reject=true;press(3);assert(strstr(lcd.row[1],"Save failed!")&&dailyEnabled);EEPROM.reject=false;
  reboot();assert(dailyEnabled);
  EEPROM.data[slotAddr[currentSlot]+4]^=4;reboot();assert(!dailyEnabled&&alarmHour==8 && generation==2);
  EEPROM.data[slotAddr[currentSlot]+11]^=4;reboot();assert(!dailyEnabled&&alarmHour==7&&generation==0);
  memset(EEPROM.data,0xa4,sizeof EEPROM.data);reboot();press(3);assert(!dailyEnabled&&EEPROM.data[4096]==0xa4);
  puts("PASS settings across restarts, limited writes, no same-minute refire, invalid RTC, save failure, checksum corruption and fallback.");
}
