# SmartClock V1 | Adaptive alarm clock

**[Watch the 60-second demo on YouTube](https://youtu.be/ZovSeeXDw0A)** · [Firmware](SmartClock_FastUrgent/SmartClock_FastUrgent.ino) · [Wiring guide](docs/wiring.pdf) · [Tests](tests/)

Most mornings, I want an alarm that starts gently. On exam days, I want it to get my attention immediately. I built SmartClock around an Arduino UNO R4 WiFi, a DS3231 real-time clock and a single buzzer. Four buttons control the clock, the daily alarm and snooze. Six AA cells power the prototype without a USB connection.

[![SmartClock prototype with its 16×2 LCD, four buttons and buzzer. Click to watch the demonstration on YouTube.](docs/prototype.jpg)](https://youtu.be/ZovSeeXDw0A)

| Jump to | What to watch for |
|---|---|
| [0:07 · Urgent](https://youtu.be/ZovSeeXDw0A?t=7) | Listen for four short beeps followed by a longer one. |
| [0:22 · Adaptive](https://youtu.be/ZovSeeXDw0A?t=22) | The same buzzer changes cadence twice. The LCD tracks each stage. |
| [0:46 · Dismiss](https://youtu.be/ZovSeeXDw0A?t=46) | Pressing the white button stops the buzzer. |
| [0:50 · Power loss](https://youtu.be/ZovSeeXDw0A?t=50) | The LCD goes blank. The clock shows the advanced time when power returns. The video shortens the wait. |

The video uses the built-in alarm test. I checked the scheduled alarm separately at 13:01. See the [bench observations](#bench-observations) below.

## How the alarm sounds

I wanted a gradual reminder for most mornings and an immediate, insistent pattern for important days. The firmware changes the spacing of the beeps. The two-pin buzzer supplies the audible tone.

| Mode | First 10 seconds | 10 to 20 seconds | 20 to 60 seconds |
|---|---|---|---|
| Adaptive | 1 beep per second | 2 per second | 3 per second |
| Urgent | 4 short + 1 longer beep each second | Same | Same |

A daily alarm stops automatically after 60 seconds. The built-in test has a 10-second countdown and a 30-second alarm limit. Both modes use elapsed time so the buttons stay responsive during a beep.

## What happens when the batteries come out?

The DS3231 uses a CR2032 to keep time. The UNO stores the daily alarm time, mode and enable flag in nonvolatile memory. The UNO reads the RTC, compares the time and drives the sounder through an NPN transistor. The alarm requires main power.

The firmware skips the first valid minute after a restart to avoid ringing twice. If the first valid reading is 13:01:10 and the daily alarm is set to 13:01, it stays silent until the next daily match. A missed alarm is never replayed. Active snooze and demo countdowns are lost on restart.

## Bench observations

| Check | Result |
|---|---|
| Six alkaline AA cells | 9.33 V at VIN and 4.97 V at each of three breadboard supply checks |
| Scheduled Adaptive alarm at 13:01 | Started on time. The cadence increased at 10 and 20 seconds and the final stage continued to 60 seconds. |
| Urgent mode | The faster pattern began immediately. |
| RTC backup | During one earlier interruption, time advanced from 02:02:20 to 02:08:30 and matched the phone at reconnection. Alarm settings were retained. |
| Restart behavior | An early startup showed corrupted LCD characters. RESET cleared them. Repeated later starts after about 10 seconds off produced a readable display with the time retained. |

I compared two loose buzzers and a three-pin module during troubleshooting. The spare two-pin unit gave the clearest sound in this circuit. The exact sounder rating is still unknown. The acoustic comparison was subjective. Battery endurance, startup fault rate and overnight reliability remain open.

## Hardware and controls

| UNO R4 WiFi pin | Connection |
|---|---|
| VIN, GND | Six series alkaline AA cells, positive to VIN and negative to GND |
| 5V, GND | Regulated supply to breadboard |
| A4, A5 | DS3231 SDA, SCL |
| D2, D3, D4, D5 | White, blue, green and yellow switches to ground using internal pull-ups |
| D6 | 10 kΩ to the NPN base. See the full sounder circuit in the wiring guide. |
| D7, D8 | LCD RS, Enable |
| D9–D12 | Parallel 1602A LCD DB4–DB7 |

**Power precautions.** Disconnect the pack and USB before changing wires. Raw pack voltage goes to VIN only. Use a verified non-charging RTC module for a non-rechargeable CR2032. This prototype used a modified V858 board with its charging path disabled and checked. Verify the circuit of your own module before inserting a cell. Check transistor lead order and sounder ratings before connecting the buzzer.

1. Open the sketch in the Arduino IDE with the UNO R4 WiFi selected. It uses LiquidCrystal, Wire and EEPROM. Disconnect the AA pack before uploading over USB.
2. Use yellow from the time display to set the clock. White advances fields, blue and green adjust values, and white on the save prompt commits. Yellow cancels an edit.
3. From the clock display, use white to edit the alarm. Set hour and minute, then select blue for Adaptive or green for Urgent. White saves and enables it. Blue at idle toggles the alarm.
4. For a quick test, press green at idle. During an alert, yellow snoozes and white dismisses. Daily snooze lasts five minutes. Demo snooze lasts ten seconds.

## Repeatable firmware tests

Run `sh tests/run.sh` from the project root with a C++11 compiler. The tests simulate GPIO, EEPROM, the LCD and RTC. They exercise the actual sketch logic, including the boot-minute rule, pulse timing, RTC errors, button handling, settings recovery and snooze. The tests run on a computer and cannot measure electrical or acoustic performance.

## Next hardware revision

I plan to measure battery life, design a four-button PCB in KiCad and fit the electronics into a 3D-printed enclosure.

A four-switch board can reuse the existing signals through a five-wire connector. The ATmega328P-based Funduino migration needs a new EEPROM layout. The R4 sketch uses offsets 4096 and 5120, outside the ATmega328P's 1 KB EEPROM. Check memory usage and saved settings on the target before committing to a controller PCB.

[UNO R4 WiFi](https://docs.arduino.cc/hardware/uno-r4-wifi/) · [DS3231 datasheet](https://www.analog.com/media/en/technical-documentation/data-sheets/DS3231.pdf) · [UNO R3 reference](https://docs.arduino.cc/hardware/uno-rev3/)
