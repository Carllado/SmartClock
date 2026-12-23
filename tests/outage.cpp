// One process per case so each startup uses fresh RAM and an existing alarm.
#include "../SmartClock_FastUrgent/SmartClock_FastUrgent.ino"
static void timeAt(int day, int h, int minute, int s) {
  Wire.d[4]=toBcd(day); Wire.d[2]=toBcd(h);
  Wire.d[1]=toBcd(minute); Wire.d[0]=toBcd(s);
}
static void pollClock() {
  for (int i=0; i<110; ++i) { ++tick; loop(); }
}
int main(int argc,char** argv) {
  assert(argc==2);
  for (auto& p:pins) p=HIGH;
  AlarmRecord saved={{'S','C','A',2,13,1,1,1,0,0,0,0}};
  saved.bytes[11]=checksum8(saved.bytes);
  memcpy(EEPROM.data+slotAddr[0], saved.bytes, kRecordBytes);
  bool before=!strcmp(argv[1],"before"), during=!strcmp(argv[1],"during");
  assert(before || during || !strcmp(argv[1],"after"));
  if (before) timeAt(20,13,0,52);
  else if (during) timeAt(20,13,1,10);
  else timeAt(20,13,2,0);
  setup(); pollClock();
  assert(dailyEnabled && alarmHour==13 && alarmMinute==1);
  assert(phase==IDLE_VIEW && pins[6]==LOW);
  if (before) {
    timeAt(20,13,1,0); pollClock();
    assert(phase==ALERTING && !demo && pins[6]==HIGH);
    puts("PASS boot before 13:01, daily alarm rings at 13:01.");
  } else {
    if (during) {
      timeAt(20,13,1,59); pollClock();
      assert(phase==IDLE_VIEW && pins[6]==LOW);
    }
    timeAt(20,13,2,1); pollClock();
    assert(phase==IDLE_VIEW && pins[6]==LOW);
    timeAt(21,13,1,0); pollClock();
    assert(phase==ALERTING && !demo && pins[6]==HIGH);
    printf("PASS boot %s alarm minute, silent until next daily match.\n",argv[1]);
  }
}
