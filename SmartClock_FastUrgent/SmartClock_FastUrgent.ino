// SmartClock Q.4 | UNO R4 WiFi | DS3231 V858 | parallel 1602A
// Remove the AA pack and USB before wiring. Use USB alone when uploading.
// Remove the buzzer until its ratings and driver compatibility are verified.
// D6 controls the Q.1 transistor via 10k. Never wire a sounder directly to D6.
// White cycles through alarm hour, minute, mode, then saves and enables.
// Blue/green adjust numbers. In mode selection blue=Adaptive, green=Urgent.
// Yellow cancels the draft. At idle blue toggles enable, green starts a
// 10-second test countdown. The test works even with daily alarm disabled.
// Yellow snoozes a test for 10 s. White dismisses. Test auto-stop is 30 s.
// P.2/P.3 and Q.2 Gentle map to Adaptive. Q.2 Urgent remains Urgent.
// Q.2 record layout is unchanged. No EEPROM writes needed for migration.
// Adaptive adds a beep at 10 and 20 s. A fresh ring after snooze restarts it.
// Urgent repeats four short beeps and a longer fifth beep every second.
// Same D6 level and total 750 ms HIGH per second as Q.3 Urgent.
// Back up your time and enable state before reverting to the P.3 firmware.
// Yellow when idle (or at "Set clock") opens date/time setup.
// White advances Year > Month > Day > Hour > Min > Sec > Save?.
// Blue/green adjust or hold to repeat. Yellow cancels. White at Save? commits.
// When RTC is invalid, correct the suggested build date and noon before saving.
// Seconds start at 00. The draft is frozen. Commit on the reference second.
// Editing does not change stored alarms. A due alarm takes priority.
// Daily mode: 5 min snooze, 60 s auto-stop. One scheduled trigger per minute.
// Alarm HH:MM + mode + enable persist in two 12-byte EEPROM slots (4096, 5120).
// Only a confirmed edit or a blue toggle can write. Snoozes and tests are temporary.
// No valid record -> 07:00 OFF. First valid RTC minute after boot or time
// correction is skipped to avoid a duplicate alert. Set a future minute.
// On time loss, alarm output waits for a valid RTC. SET keeps the saved alarm.
// Buttons to GND: D2 white, D3 blue, D4 green, D5 yellow. 25 ms debounce.
// Use a CR2032 only with a verified non-charging holder. See README.md.
// RTC: VCC -> shared 5V rail, GND -> common GND, SDA -> A4, SCL -> A5.
// Leave 32K and SQW open. No temporary test resistors on the RTC.
// LCD: keep Test L wiring. 1,5,16 GND / 2 5V / 3 contrast / 15 via 220 ohms to 5V.
// 4->D7, 6->D8, 7..10 open, 11..14 -> D9..D12.
// Wire, EEPROM and Arduino LiquidCrystal. Times are local, 24h.
// Serial Monitor: 115200 baud and Newline. Send SET YYYY-MM-DD HH:MM:SS.
// Accepted years 2000-2099. The RTC is never set automatically on boot.
// After power loss use yellow to restore wall time, or send SET over USB.
#include <LiquidCrystal.h>

const int kRS = 7, kEnable = 8;
const int kDB4 = 9, kDB5 = 10, kDB6 = 11, kDB7 = 12;
LiquidCrystal lcd(kRS, kEnable, kDB4, kDB5, kDB6, kDB7);

#include <Wire.h>
#include <EEPROM.h>
#include <stdio.h>
#include <string.h>

const uint8_t kRtc = 0x68;
const uint8_t kStatus = 0x0F;
char lineBuf[32];
uint8_t used = 0;
bool overflowed = false;
uint32_t lastPoll = 0;
bool firstPoll = true;


const uint8_t drivePin = 6;
const uint8_t keyPins[] = {2,3,4,5};
const uint8_t kSetKey=1, kMinusKey=2, kPlusKey=4, kSleepKey=8;
bool raw[4]={}, held[4]={}, armedKey[4]={};
uint32_t changed[4]={};
uint8_t events=0;

enum Phase { IDLE_VIEW, EDIT_HOUR, EDIT_MINUTE, EDIT_MODE, WAIT_DEMO, ALERTING, SLEEPING };
Phase phase=IDLE_VIEW;
bool dailyEnabled=false, demo=false;
bool urgent=false, editUrgent=false;
uint32_t alarmEditMs=0;

const char* modeName(bool isUrgent) {
  return isUrgent ? "Urgent" : "Adaptive";
}
int alarmHour=7, alarmMinute=0, editHour=0, editMinute=0;
uint32_t targetSec=0, firedMinute=0xffffffffUL, alertStart=0;
uint32_t sleepStart=0, sleepLength=0;
bool editingClock=false, invalidAtEntry=false;
int draft[6]={};  // Year, month, day, hour, minute, second.
uint8_t fieldIndex=0;
uint32_t lastEditMs=0, repeatMs=0;
uint8_t repeatKey=0;
bool repeating=false;
const uint32_t editTimeoutMs=120000UL;

// Two copies on different RA4M1 data-flash blocks. Store one complete record
// at a time and read it back before accepting the change. Never clear EEPROM.
const int slotAddr[2] = {4096, 5120};
const uint8_t kRecordBytes = 12;
struct AlarmRecord { uint8_t bytes[kRecordBytes]; };
int currentSlot=-1;
uint32_t generation=0;
bool firstValidMinute=true;
bool noticeActive=false;
uint32_t noticeSince=0;
char notice[32]={};

void showNotice(const char* label) {
  snprintf(notice,sizeof(notice),"%s %02d:%02d %s",label,alarmHour,alarmMinute,
           dailyEnabled ? "ON" : "OFF");
  noticeSince=millis();
  noticeActive=true;
  Serial.println(notice);
}
void saveError() {
  strcpy(notice,"Save failed!");
  noticeSince=millis();
  noticeActive=true;
  Serial.println(F("EEPROM save failed. Previous settings retained."));
}
uint8_t checksum8(const uint8_t *p) {
  uint8_t crc=0;
  for (uint8_t i=0;i<11;++i) {
    crc^=p[i];
    for (uint8_t bit=0;bit<8;++bit)
      crc=(uint8_t)((crc & 0x80) ? (crc<<1)^0x07 : crc<<1);
  }
  return crc;
}
bool knownHeader(const uint8_t *p) {
  return p[0]=='S' && p[1]=='C' && p[2]=='A' && (p[3]==1 || p[3]==2);
}
bool validRecord(const uint8_t *p) {
  // v1 byte 6 was just enabled. v2 adds Urgent in bit 1.
  return knownHeader(p) && p[4]<24 && p[5]<60 &&
         p[6] <= (p[3]==1 ? 1 : 3) && p[11]==checksum8(p);
}
bool usableSlot(const uint8_t *p) {
  if (knownHeader(p)) return true;
  bool blankFF=true,blank00=true;
  for (unsigned i=0;i<kRecordBytes;i++) {
    blankFF &= p[i]==0xff;
    blank00 &= p[i]==0;
  }
  return blankFF || blank00;
}
uint32_t sequenceOf(const uint8_t *p) {
  uint32_t n=0;
  for (unsigned i=0;i<4;i++) n|=(uint32_t)p[7+i]<<(8*i);
  return n;
}
bool hasSpace() {
  return (int)EEPROM.length() >= slotAddr[1]+kRecordBytes;
}
void restoreAlarm() {
  currentSlot=-1; generation=0;
  alarmHour=7; alarmMinute=0; dailyEnabled=false; urgent=false;
  firstValidMinute=true;
  if (hasSpace()) {
    for (int slot=0;slot<2;++slot) {
      AlarmRecord r={};
      EEPROM.get(slotAddr[slot],r);
      const uint8_t *p=r.bytes;
      if (!validRecord(p)) continue;
      const uint32_t seq=sequenceOf(p);
      const uint32_t delta=seq-generation;
      if (currentSlot<0 || (delta && delta<0x80000000UL)) {
        currentSlot=slot; generation=seq;
        alarmHour=p[4]; alarmMinute=p[5]; dailyEnabled=(p[6]&1)!=0;
        urgent=(p[6]&2)!=0;
      }
    }
  }
  showNotice(currentSlot<0 ? "Init" : "Loaded");
}
void commitAlarm(int hh,int mm,bool enabled,bool useUrgent) {
  if (currentSlot>=0 && alarmHour==hh && alarmMinute==mm && dailyEnabled==enabled && urgent==useUrgent) {
    showNotice("Kept");
    return;
  }
  if (!hasSpace()) { saveError(); return; }
  int slot=(currentSlot==0 ? 1 : 0);
  AlarmRecord old={};
  EEPROM.get(slotAddr[slot],old);
  if (!usableSlot(old.bytes)) {
    if (currentSlot>=0) { saveError(); return; }
    slot=1;
    EEPROM.get(slotAddr[slot],old);
    if (!usableSlot(old.bytes)) { saveError(); return; }
  }
  const uint8_t flags=(enabled?1:0) | (useUrgent?2:0);
  AlarmRecord r={{'S','C','A',2,(uint8_t)hh,(uint8_t)mm,flags,0,0,0,0,0}};
  const uint32_t next=generation+1U;
  for (unsigned i=0;i<4;i++) r.bytes[7+i]=(uint8_t)(next>>(8*i));
  r.bytes[11]=checksum8(r.bytes);
  EEPROM.put(slotAddr[slot],r);
  AlarmRecord check={};
  EEPROM.get(slotAddr[slot],check);
  if (memcmp(check.bytes,r.bytes,kRecordBytes)!=0 || !validRecord(check.bytes)) {
    saveError();
    return;
  }
  currentSlot=slot; generation=next;
  alarmHour=hh; alarmMinute=mm; dailyEnabled=enabled; urgent=useUrgent;
  showNotice("Saved");
}

// Both test and daily alarms run the same progression. Use unsigned
// elapsed milliseconds so timekeeping remains valid across millis() wrap.
const uint32_t kTestRingMs=30000UL, kDailyRingMs=60000UL;
uint32_t ringDurationMs() {
  return demo ? kTestRingMs : kDailyRingMs;
}
uint8_t adaptiveStage(uint32_t elapsed) {
  if (elapsed>=20000UL) return 3;
  if (elapsed>=10000UL) return 2;
  return 1;
}
// All timing is relative to the beginning of this alert. No blocking delays.
// Urgent starts pulses at 0, 175, 350, 525 and 700 ms. Each gap is 50 ms.
// Adaptive retains Q.3's 250 ms pulses and three progressive stages.
bool patternOn(uint32_t elapsed,bool isUrgent) {
  const uint32_t t=elapsed%1000UL;
  if (isUrgent) {
    if (t<700UL) return (t%175UL)<125UL;
    return t<950UL;
  }
  const uint8_t stage=adaptiveStage(elapsed);
  if (stage==1) return t<250UL;
  if (stage==2) return (t%500UL)<250UL;
  return t<250UL || (t>=333UL && t<583UL) || (t>=666UL && t<916UL);
}
void drivePattern(uint32_t elapsed) {
  const int level=patternOn(elapsed,urgent) ? HIGH : LOW;
  digitalWrite(drivePin,level);
  digitalWrite(LED_BUILTIN,level);
}
void silence() {
  digitalWrite(drivePin, LOW);
  digitalWrite(LED_BUILTIN, LOW);
}
void cancelEvent() {
  editingClock=false;
  silence();
  phase=IDLE_VIEW;
  demo=false;
  firstPoll=true;
}
void beginAlert(bool test, uint32_t now) {
  editingClock=false;
  phase=ALERTING;
  demo=test;
  alertStart=now;
  drivePattern(0);
  Serial.println(test ? F("TEST ALARM ON") : F("DAILY ALARM ON"));
}

void scanButtons(uint32_t now) {
  for (unsigned i=0; i<4; i++) {
    bool down=digitalRead(keyPins[i])==LOW;
    if (down!=raw[i]) { raw[i]=down; changed[i]=now; }
    if (now-changed[i]<25UL) continue;
    if (!down) armedKey[i]=true; // Ignore held buttons on reset
    if (held[i]==down) continue;
    held[i]=down;
    if (down && armedKey[i]) { events |= (1U<<i); firstPoll=true; }
  }
}
// DS3231 register access (standard Wire on the UNO R4 main header).
bool readBytes(uint8_t reg, uint8_t *data, uint8_t count) {
  Wire.beginTransmission(kRtc);
  Wire.write(reg); // Set register pointer only.
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(kRtc, count) != count) return false;
  for (uint8_t i = 0; i < count; ++i) data[i] = Wire.read();
  return true;
}

bool writeBytes(uint8_t reg, const uint8_t *data, uint8_t count) {
  Wire.beginTransmission(kRtc);
  Wire.write(reg);
  for (uint8_t i = 0; i < count; ++i) Wire.write(data[i]);
  return Wire.endTransmission() == 0;
}

// Calendar conversion and validation.
uint8_t toBcd(int n) { return (n / 10) * 16 + n % 10; }
int fromBcd(uint8_t n) {
  if ((n & 15) > 9 || (n >> 4) > 9) return -1;
  return (n >> 4) * 10 + (n & 15);
}

int monthDays(int y, int m) {
  const uint8_t lengths[] = {31,28,31,30,31,30,31,31,30,31,30,31};
  if (m < 1 || m > 12) return 0;
  return lengths[m-1] + (m == 2 && y % 4 == 0);
}

bool validStamp(int y, int m, int d, int h, int mi, int s) {
  return y >= 2000 && y <= 2099 && d >= 1 && d <= monthDays(y,m)
         && h >= 0 && h <= 23 && mi >= 0 && mi <= 59 && s >= 0 && s <= 59;
}

uint8_t weekdayCode(int y, int m, int d) {
  // Sunday = 1. January 1, 2000 was Saturday. Valid through 2099.
  uint32_t days = d - 1;
  for (int i = 2000; i < y; ++i) days += (i % 4 == 0) ? 366 : 365;
  for (int i = 1; i < m; ++i) days += monthDays(y,i);
  return (days + 6) % 7 + 1;
}

int pairAt(const char *p) { return 10 * (p[0] - '0') + (p[1] - '0'); }

bool parseStamp(const char *text, uint8_t *out) {
  const char mask[] = "SET ####-##-## ##:##:##";
  if (strlen(text) != sizeof(mask)-1) return false;
  for (uint8_t i = 0; mask[i]; ++i) {
    if (mask[i] == '#') {
      if (text[i] < '0' || text[i] > '9') return false;
    } else if (text[i] != mask[i]) return false;
  }
  int y = pairAt(text+4)*100 + pairAt(text+6);
  int m = pairAt(text+9), d = pairAt(text+12);
  int h = pairAt(text+15), mi = pairAt(text+18), s = pairAt(text+21);
  if (!validStamp(y,m,d,h,mi,s)) return false;
  out[0]=toBcd(s); out[1]=toBcd(mi); out[2]=toBcd(h); // 24-hour mode
  out[3]=weekdayCode(y,m,d); out[4]=toBcd(d);
  out[5]=toBcd(m); out[6]=toBcd(y-2000);
  return true;
}

bool setClockOnce(const char *cmd) {
  uint8_t target[7], check[7], status;
  if (!parseStamp(cmd, target)) {
    Serial.println(F("Invalid. Use SET YYYY-MM-DD HH:MM:SS (2000-2099)."));
    return false;
  }
  cancelEvent();
  firstValidMinute=true; // Do not ring in the newly selected minute.
  // One consecutive transfer sets seconds through year. No alarm writes.
  if (!writeBytes(0, target, 7) || !readBytes(0, check, 7) ||
      memcmp(target, check, 7) != 0 || !readBytes(kStatus, &status, 1)) {
    Serial.println(F("Time write/readback failed. OSF not cleared."));
    return false;
  }
  // OSF is bit 7. Preserve EN32kHz. Alarm flags ignore a written 1.
  uint8_t newStatus = (status & 0x08) | 0x03;
  if (!writeBytes(kStatus, &newStatus, 1) ||
      !readBytes(kStatus, &status, 1) || (status & 0x80)) {
    Serial.println(F("Time written. Could not confirm OSF clear."));
    return false;
  }
  Serial.println(F("SET OK | readback verified | OSF=0"));
  firstPoll = true;
  return true;
}

void handleInput() {
  for (int budget=64; budget>0 && Serial.available()>0; --budget) {
    char c = Serial.read();
    if (c == '\r' || c == '\n') {
      lineBuf[used] = 0;
      if (overflowed) Serial.println(F("Line too long or invalid. No write."));
      else if (used && setClockOnce(lineBuf)) noticeActive=false;
      used = 0;
      overflowed = false;
    } else if (c < 32 || c > 126 || used >= sizeof(lineBuf)-1) {
      overflowed = true;
    } else lineBuf[used++] = c;
  }
}

// Update only changed characters. The display stays on between reads.
char previousRows[2][17] = {};
bool drawRow(uint8_t row, const char *text) {
  char padded[17];
  memset(padded, ' ', 16);
  padded[16] = 0;
  size_t len = strlen(text);
  memcpy(padded, text, len < 16 ? len : 16);
  bool changed = false;
  for (uint8_t i = 0; i < 16; ++i) {
    if (previousRows[row][i] == padded[i]) continue;
    lcd.setCursor(i, row);
    lcd.write((uint8_t)padded[i]);
    previousRows[row][i] = padded[i];
    changed = true;
  }
  return changed;
}


// Build an absolute RTC second number for the demo, including midnight.
// Jan 1 2000 = day 0. Valid through 2099. Snooze uses elapsed millis().
uint32_t dayIndex(int year,int month,int day) {
  uint32_t n=year-2000;
  uint32_t result=365UL*n+(n+3UL)/4UL+day-1;
  for (int i=1;i<month;i++) result+=monthDays(year,i);
  return result;
}

void updateAlarm(uint32_t stamp, int h, int mi, uint32_t now, uint8_t ev) {
  const uint32_t minuteId=stamp/60UL;
  if (firstValidMinute) { firedMinute=minuteId; firstValidMinute=false; }
  if (ev) noticeActive=false;
  // A scheduled event takes priority over a simultaneous demo or edit.
  if (dailyEnabled && h==alarmHour && mi==alarmMinute && firedMinute!=minuteId) {
    firedMinute=minuteId;
    beginAlert(false,now);
    return; // An edit button event cannot dismiss a newly due alarm.
  }
  if (phase==ALERTING || phase==SLEEPING || phase==WAIT_DEMO) {
    if (ev & kSetKey) {
      cancelEvent();
      Serial.println(F("Dismissed"));
      return;
    }
    if (phase==WAIT_DEMO && stamp>=targetSec) beginAlert(true,now);
    if (phase==SLEEPING && now-sleepStart>=sleepLength) beginAlert(demo,now);
    if (phase==ALERTING && (ev & kSleepKey)) {
      silence();
      sleepStart=now;
      sleepLength=demo ? 10000UL : 300000UL;
      phase=SLEEPING;
      Serial.println(F("Snoozed"));
    }
    return;
  }
  if (phase==IDLE_VIEW) {
    if (ev & kSetKey) {
      editHour=alarmHour; editMinute=alarmMinute; editUrgent=urgent;
      alarmEditMs=now; phase=EDIT_HOUR;
    } else if (ev & kMinusKey) {
      commitAlarm(alarmHour,alarmMinute,!dailyEnabled,urgent);
      // Arming during the target minute applies to the next occurrence.
      if (dailyEnabled && h==alarmHour && mi==alarmMinute) firedMinute=minuteId;
    } else if (ev & kPlusKey) {
      targetSec=stamp+10UL;
      demo=true;
      phase=WAIT_DEMO;
      Serial.println(F("Test armed for 10 RTC seconds"));
    }
    return;
  }
  if ((ev & kSleepKey) || now-alarmEditMs>=editTimeoutMs) {
    phase=IDLE_VIEW;
    strcpy(notice,"Edit canceled");
    noticeActive=true; noticeSince=now;
    return;
  }
  if (ev) alarmEditMs=now;
  if (ev & kSetKey) {
    if (phase==EDIT_HOUR) phase=EDIT_MINUTE;
    else if (phase==EDIT_MINUTE) phase=EDIT_MODE;
    else {
      commitAlarm(editHour,editMinute,true,editUrgent);
      if (h==alarmHour && mi==alarmMinute) firedMinute=minuteId;
      phase=IDLE_VIEW;
    }
  } else {
    int step=((ev & kPlusKey)?1:0)-((ev & kMinusKey)?1:0);
    if (phase==EDIT_HOUR) editHour=(editHour+24+step)%24;
    else if (phase==EDIT_MINUTE) editMinute=(editMinute+60+step)%60;
    else if (ev==kMinusKey) editUrgent=false;
    else if (ev==kPlusKey) editUrgent=true;
  }
}

// Date and time stay in a draft until explicit confirmation. No EEPROM writes.
void startClockEdit(int y, int m, int d, int h, int mi, bool invalid, uint32_t now) {
  cancelEvent();
  noticeActive=false;
  editingClock=true;
  invalidAtEntry=invalid;
  fieldIndex=0;
  draft[0]=y; draft[1]=m; draft[2]=d; draft[3]=h; draft[4]=mi; draft[5]=0;
  lastEditMs=now;
  repeatKey=0;
}

void changeClockField(int step) {
  if (fieldIndex>=6) return;
  const int low[]={2000,1,1,0,0,0};
  const int high[]={2099,12,monthDays(draft[0],draft[1]),23,59,59};
  int &value=draft[fieldIndex];
  value+=step;
  if (value<low[fieldIndex]) value=high[fieldIndex];
  if (value>high[fieldIndex]) value=low[fieldIndex];
  // Clamp Jan 31 to the last day of February, including leap years.
  const int maxDay=monthDays(draft[0],draft[1]);
  if (draft[2]>maxDay) draft[2]=maxDay;
}

void editClock(uint32_t now, uint8_t ev) {
  if ((ev & kSleepKey) || now-lastEditMs>=editTimeoutMs) {
    editingClock=false;
    firstPoll=true;
    strcpy(notice,"Edit canceled"); noticeActive=true; noticeSince=now;
    return;
  }
  if (ev) lastEditMs=now;
  if (ev & kSetKey) {
    repeatKey=0;
    if (fieldIndex<6) {
      ++fieldIndex;
    } else {
      // Reuse the validated Serial SET path, including weekday and readback.
      char cmd[80];
      snprintf(cmd,sizeof(cmd),"SET %04d-%02d-%02d %02d:%02d:%02d",
               draft[0],draft[1],draft[2],draft[3],draft[4],draft[5]);
      const bool ok=setClockOnce(cmd);
      editingClock=false;
      strcpy(notice,ok?"Clock saved":"Check clock!");
      noticeSince=millis();
      noticeActive=true;
      firstPoll=true;
      return;
    }
  } else if (fieldIndex<6) {
    const uint8_t edge=ev & (kPlusKey|kMinusKey);
    if (edge) {
      repeatKey=(edge==kPlusKey || edge==kMinusKey)?edge:0;
      repeatMs=now;
      repeating=false;
      if (repeatKey) changeClockField(repeatKey==kPlusKey?1:-1);
    } else if (repeatKey) {
      const unsigned i=repeatKey==kPlusKey?2:1;
      if (!held[i] || !raw[i] || held[3-i]) repeatKey=0;
      else if (now-repeatMs >= (repeating?140UL:600UL)) {
        changeClockField(repeatKey==kPlusKey?1:-1);
        repeating=true;
        repeatMs=lastEditMs=now;
      }
    }
  }
  const char *names[]={"Year","Month","Day","Hour","Min","Sec","Save?"};
  char top[64],bottom[64];
  snprintf(top,sizeof(top),"%04d-%02d-%02d %s",draft[0],draft[1],draft[2],names[fieldIndex]);
  snprintf(bottom,sizeof(bottom),"%02d:%02d:%02d %s",draft[3],draft[4],draft[5],
           fieldIndex==6?"SET=OK":"- / +");
  drawRow(0,top); drawRow(1,bottom);
}

void clockFault(const char *top, const char *bottom) {
  cancelEvent();
  firstValidMinute=true; // Suspend output until RTC is valid. Preserve preference.
  events=0;
  firstPoll=false;
  if (drawRow(0,top)) Serial.println(top);
  drawRow(1,noticeActive ? notice : bottom);
}

void renderClock(uint32_t now) {
  if (noticeActive && now-noticeSince>=3500UL) noticeActive=false;
  uint8_t r[7],status;
  if (!readBytes(0,r,7) || !readBytes(kStatus,&status,1)) {
    clockFault("RTC read error","Check SDA / SCL");
    return;
  }
  int y=2000+fromBcd(r[6]),m=fromBcd(r[5]),d=fromBcd(r[4]);
  int h=fromBcd(r[2]),mi=fromBcd(r[1]),s=fromBcd(r[0]);
  const bool invalid=(status & 0x80) || !validStamp(y,m,d,h,mi,s);
  const uint8_t ev=events;
  events=0;
  if (invalid) {
    // Data may be stale after power loss. The fallback is a draft only.
    firstValidMinute=true;
    if (!editingClock && ev==kSleepKey) {
      // Start at noon on the compilation date. This is only an editable hint.
      const char *months="JanFebMarAprMayJunJulAugSepOctNovDec";
      const char build[]=__DATE__;
      int month=1;
      for (int j=0;j<12;j++) if (strncmp(build,months+3*j,3)==0) month=j+1;
      int year=pairAt(build+7)*100+pairAt(build+9);
      int day=build[4]==' ' ? build[5]-'0' : pairAt(build+4);
      if (!validStamp(year,month,day,12,0,0)) { year=2026; month=1; day=1; }
      startClockEdit(year,month,day,12,0,true,now);
      editClock(now,0);
      return;
    }
    if (editingClock && invalidAtEntry) { editClock(now,ev); return; }
    clockFault("Set clock","Yellow to edit");
    return;
  }
  uint32_t days=dayIndex(y,m,d);
  uint32_t stamp=days*86400UL+3600UL*h+60UL*mi+s;
  const bool openEditor=!editingClock && phase==IDLE_VIEW && ev==kSleepKey;
  // Keep checking the live RTC while the draft is frozen. Do not let an
  // editor key press dismiss an alert that just became due.
  updateAlarm(stamp,h,mi,now,(editingClock||openEditor)?0:ev);
  if (openEditor && phase==IDLE_VIEW) startClockEdit(y,m,d,h,mi,false,now);
  if (editingClock) { editClock(now,openEditor?0:ev); return; }
  char top[40],bottom[40];
  const char* weekday[]={"Sun","Mon","Tue","Wed","Thu","Fri","Sat"};
  snprintf(top,sizeof(top),"%02d:%02d:%02d  %s",h,mi,s,weekday[(days+6)%7]);
  switch (phase) {
    case IDLE_VIEW:
      if (noticeActive) snprintf(bottom,sizeof(bottom),"%s",notice);
      else if (s%6<3)
        snprintf(bottom,sizeof(bottom)," %s %04d-%02d-%02d",weekday[(days+6)%7],y,m,d);
      else
        snprintf(bottom,sizeof(bottom),"%02d:%02d %s %s",alarmHour,alarmMinute,urgent?"Urgent":"Adapt.",dailyEnabled?"ON":"OFF");
      break;
    case EDIT_HOUR: case EDIT_MINUTE:
      snprintf(bottom,sizeof(bottom),"%s %02d:%02d  -/+",phase==EDIT_HOUR?"Hour":"Min ",editHour,editMinute);
      break;
    case EDIT_MODE:
      snprintf(top,sizeof(top),"%02d:%02d %s",editHour,editMinute,modeName(editUrgent));
      snprintf(bottom,sizeof(bottom),"Blue:A Green:U");
      break;
    case WAIT_DEMO:
      snprintf(bottom,sizeof(bottom),"Test in %2lu s",(unsigned long)(targetSec-stamp));
      break;
    case ALERTING: {
      const uint32_t elapsed=now-alertStart;
      const uint32_t limit=ringDurationMs();
      const unsigned left=(elapsed<limit) ? (unsigned)((limit-elapsed+999UL)/1000UL) : 0;
      snprintf(top,sizeof(top),"%02d:%02d:%02d  %s",h,mi,s,demo?"TEST":"ALARM");
      // The longest line is exactly 16 characters: Adaptive 1/3 30s
      if (urgent) snprintf(bottom,sizeof(bottom),"Urgent 4+1 %2us",left);
      else snprintf(bottom,sizeof(bottom),"Adaptive %u/3 %2us",
                    (unsigned)adaptiveStage(elapsed),left);
      break;
    }
    case SLEEPING:
      snprintf(bottom,sizeof(bottom),"Snooze %3lu s",(unsigned long)((sleepLength-(now-sleepStart)+999UL)/1000UL));
      break;
  }
  bool topChanged=drawRow(0,top);
  if (drawRow(1,bottom)||topChanged) {
    Serial.print(top); Serial.print(F(" | ")); Serial.println(bottom);
  }
}

void setup() {
  pinMode(drivePin,OUTPUT);
  pinMode(LED_BUILTIN,OUTPUT);
  silence();
  Serial.begin(115200);
  for (unsigned i=0;i<4;i++) pinMode(keyPins[i],INPUT_PULLUP);
  lcd.begin(16,2);
  Wire.begin(); Wire.setClock(100000UL);
  restoreAlarm();
  Serial.println(F("Q.4 | LED mirrors D6. SET YYYY-MM-DD HH:MM:SS"));
}

void loop() {
  handleInput();
  uint32_t now=millis();
  scanButtons(now);
  if (phase==ALERTING) {
    const uint32_t elapsed=now-alertStart;
    if (elapsed >= ringDurationMs()) {
      cancelEvent();
      events=0;
      Serial.println(F("Auto-stop"));
    } else {
      drivePattern(elapsed);
    }
  }
  if (firstPoll || now-lastPoll>=100UL) {
    firstPoll=false; lastPoll=now;
    renderClock(now);
  }
}
