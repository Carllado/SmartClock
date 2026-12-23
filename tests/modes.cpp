#include "../SmartClock_FastUrgent/SmartClock_FastUrgent.ino"
void waitMs(unsigned n){while(n--){++tick;loop();}}
void press(int p){pins[p]=LOW;waitMs(35);pins[p]=HIGH;waitMs(35);}
void editMode(){press(2);press(2);press(2);assert(phase==EDIT_MODE);puts(lcd.row[0]);puts(lcd.row[1]);}
void reboot(){
  tick=0;phase=IDLE_VIEW;events=0;demo=false;urgent=false;firstPoll=true;lastPoll=0;
  memset(previousRows,0,sizeof previousRows);
  memset(raw,0,sizeof raw);memset(held,0,sizeof held);memset(armedKey,0,sizeof armedKey);memset(changed,0,sizeof changed);
  for(auto &p:pins)p=1;
  setup();waitMs(150);
}
void pulses(bool u,bool test){
 urgent=u; tick=0xfffffe00;beginAlert(test,tick);
 int count=0,n=0,starts=0;bool last=false;
 const int duration=test?30000:60000;
 for(int i=0;i<duration;++i){
  int t=i%1000;
  int rate=u||i>=20000 ? 3 : (i>=10000 ? 2 : 1);
  bool expected=false;
  for(int j=0;j<rate;j++){
    int at=(1000*j)/rate;
    if(t>=at && t<at+250) expected=true;
  }
  if(u) expected=t<125 || (t>=175 && t<300) || (t>=350 && t<475) ||
                 (t>=525 && t<650) || (t>=700 && t<950);
  if(test && (i==101 || i==10101 || i==20101)){
    puts(lcd.row[1]);
    assert(strstr(lcd.row[1],u?"Urgent":"Adaptive"));
    assert(strstr(lcd.row[1],u?"4+1":rate==3?"3/3":rate==2?"2/3":"1/3"));
    assert(strstr(lcd.row[1],i<10000?"30s":i<20000?"20s":"10s"));
  }
  assert(phase==ALERTING && pins[6]==expected && pins[13]==expected);
  if(pins[6]&&!last)++starts;
  last=pins[6];count+=pins[6];++n;waitMs(1);
 }
 if(u) assert(starts==5*n/1000 && count==750*n/1000);
 else assert(starts==3*n/1000-30 && count==starts*250);
 assert(phase==IDLE_VIEW&&!pins[6]&&!pins[13]);
 printf("%s %d ms, %d pulses, %d ms ON. PASS\n",modeName(u),n,starts,count);
}
int main(){
 AlarmRecord old={{'S','C','A',1,6,28,1,5,0,0,0,0}};
 old.bytes[11]=checksum8(old.bytes);
 memcpy(EEPROM.data+4096,old.bytes,12);reboot();
 assert(dailyEnabled && !urgent && alarmHour==6 && alarmMinute==28 && EEPROM.writes==0);
 editMode();press(4);assert(editUrgent && !urgent);press(5);assert(!urgent&&EEPROM.writes==0);
 editMode();press(4);puts(lcd.row[0]);press(2);assert(urgent&&dailyEnabled&&EEPROM.writes==1);
 reboot();assert(urgent && alarmHour==6 && alarmMinute==28 && dailyEnabled);
 waitMs(4000);puts(lcd.row[1]);assert(strstr(lcd.row[1],"06:28 Urgent ON"));
 press(3);reboot();assert(!dailyEnabled&&urgent);waitMs(4000);assert(!strcmp(lcd.row[1],"06:28 Urgent OFF"));
 press(4);Wire.d[1]=0x26;Wire.d[0]=8;waitMs(150);assert(phase==ALERTING&&urgent&&demo);
 press(5);assert(phase==SLEEPING&&!pins[6]);waitMs(10100);assert(phase==ALERTING&&urgent&&strstr(lcd.row[1],"4+1"));press(2);assert(!pins[6]&&!pins[13]);
 editMode();press(3);EEPROM.reject=true;press(2);assert(urgent&&!dailyEnabled&&strstr(lcd.row[1],"Save failed"));EEPROM.reject=false;
 editMode();press(3);press(2);reboot();assert(!urgent&&dailyEnabled);
 editMode();press(4);waitMs(120100);assert(phase==IDLE_VIEW&&!urgent);
 Wire.d[0]=0x09;waitMs(4000);assert(!strcmp(lcd.row[1],"06:28 Adapt. ON "));
 press(3);waitMs(4000);assert(!strcmp(lcd.row[1],"06:28 Adapt. OFF"));
 press(3);
 beginAlert(true,tick);waitMs(21200);assert(strstr(lcd.row[1],"Adaptive 3/3"));
 press(5);waitMs(10140);assert(phase==ALERTING && strstr(lcd.row[1],"Adaptive 1/3"));
 press(2);
 for(int i=0;i<4;i++)pulses(i&1,i&2);
 int before=EEPROM.writes;
 urgent=true;beginAlert(true,tick);waitMs(15);press(2);assert(phase==IDLE_VIEW&&!pins[6]&&!pins[13]);
 beginAlert(true,tick);waitMs(225);press(5);assert(phase==SLEEPING&&!pins[6]&&!pins[13]);press(2);
 assert(EEPROM.writes==before);
 editMode();Wire.d[2]=6;Wire.d[1]=0x28;Wire.d[0]=0;events=kSetKey;firstPoll=true;waitMs(1);
 assert(!demo && phase==ALERTING&&pins[6]);Wire.fail=true;waitMs(105);assert(phase==IDLE_VIEW&&!pins[6]);
 assert(EEPROM.writes==before);
 puts("PASS v1 import, mode selection, OFF and ON restore, failed save, cancel, alarm priority, rollover, timeout, output, and RTC fault.");
}
