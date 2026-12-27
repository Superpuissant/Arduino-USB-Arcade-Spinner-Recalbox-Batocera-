🕹️ Arduino USB Arcade Spinner (Recalbox & Batocera)

A complete, ultra-optimized firmware for Arduino Pro Micro / Leonardo (ATmega32U4) that turns a quadrature optical rotary encoder into a Plug & Play USB Arcade Spinner compatible with Recalbox, Batocera, MAME, and FBNeo, featuring a native 128×64 OLED display and 5 built-in playable mini-games.

✨ Key Features

• Dual USB HID Modes:

	• Mouse Mode (MOUSE): 10 calibrated sensitivity profiles (from Tempest 72 PPR up to Puchi Carat 1944 PPR) with smooth scroll-wheel support for frontend game lists.

	• Atari Mode (ATARI): Keyboard emulation (Left/Right arrow pulses) with 10 pulse-width profiles for classic console/computer paddle games.
	
• Recalbox & Batocera Support (R / B): Instant toggle between Recalbox mapping (pure mouse buttons) and Batocera mapping (mouse clicks + Select / Start / Hotkey keyboard shortcuts).

• Advanced Controls: Direction invert, dynamic speed acceleration, precision clutch mode (1/3 sensitivity divider while holding A), rapid-fire (Turbo), and 4-level piezo buzzer volume (0 to 3).

• EEPROM Persistence: All user settings are automatically saved to internal EEPROM.

• Animated Screensaver: Automatically triggers a random attract-mode demo (starfield or AI-played mini-games) after 15 seconds of inactivity.

• 5 Built-in Standalone Mini-Games:

	1. Breakout (reinforced bricks + 3 power-up capsules: wide paddle, twin lasers, and energy floor shield)
	2. Pong vs CPU (3 difficulty levels)
	3. Lunar Lander (procedural mountainous terrain, fuel/thrust gauges, and lateral RCS thrusters)
	4. Tempest Tube (3D vector web, Flippers & Pulsars, and Superzapper lightning flash)
	5. Super Hang-On (3D pseudo-perspective road, countdown timer, and +15s Checkpoint arches)

🛠️ Hardware & Wiring

• Microcontroller: Arduino Pro Micro or Leonardo (ATmega32U4 required for native USB HID)

• Rotary Encoder: Incremental quadrature optical encoder (e.g., 600 PPR, 5V)

• Display: 128×64 I2C OLED (SH1106 controller, I2C address 0x3C)

• Audio: Passive piezo buzzer

• Buttons: 5 arcade pushbuttons (B, A, SELECT, START, MODE)

Component	Arduino Pin (Pro Micro / Leonardo)	Notes

Encoder Phase A

	D0 (RX / INT2)	Hardware interrupt

Encoder Phase B

	D1 (TX / INT3)	Hardware interrupt

OLED SDA

	D2	Hardware I2C bus

OLED SCL / SCK

	D3	Hardware I2C bus

OLED VCC

	5V (or A0)	Display power

Button A

	D4	Internal pull-up enabled (connect to GND)
Button B

	D5	Internal pull-up enabled (connect to GND)
	
Button SELECT

	D6	Internal pull-up enabled (connect to GND)
	
Button START

	D14 (MISO)	Internal pull-up enabled (connect to GND)
	
Button MODE

	D15 (SCLK)	Internal configuration button (connect to GND)
	
Piezo Buzzer (+)

	D9	Hardware PWM output (Timer 1)

### Wiring Diagram

```text
                       +-----------------------------+

                       |   Arduino Pro Micro / Leo   |
                       |        (ATmega32U4)         |
                       |                             |
  Optical Encoder      |                             |      128x64 OLED (SH1106)
  +-------------+      |                             |      +------------------+

  |   Phase A   |----->| D0 (RX / INT2)          D2  |<---->| SDA              |
  |   Phase B   |----->| D1 (TX / INT3)          D3  |----->| SCL / SCK        |
  |   VCC (5V)  |----->| VCC                     A0  |----->| VCC (or 5V)      |
  |   GND       |----->| GND                     GND |----->| GND              |
  +-------------+      |                             |      +------------------+

                       |                             |
  Arcade Buttons       |                             |      Piezo Buzzer
  (Active LOW to GND)  |                             |      +------------------+
  +-------------+      |                         D9  |----->| (+) Signal       |

  |  Button A   |----->| D4                      GND |----->| (-) GND          |
  |  Button B   |----->| D5                          |      +------------------+
  |  SELECT     |----->| D6                          |
  |  START      |----->| D14 (MISO)                  |
  |  MODE (Cfg) |----->| D15 (SCLK)                  |
  |  Common GND |----->| GND                         |
  +-------------+      +-----------------------------+
```

🎮 Controls & Navigation


Direct Shortcuts (Main Screen / In-Game)

• MODE + B: Switch to MOUSE mode

• MODE + A: Switch to ATARI mode

• MODE + Wheel: Adjust sensitivity profile (1/10 to 10/10) on the fly

• MODE (hold 1.5s): Open the Configuration Menu

Configuration Menu

• Wheel: Scroll through the 9 settings (MODE, PROFIL, SYSTEME, INVERSION, ACCEL., PRECIS A, TURBO, VOLUME, MINI-JEUX)

• B: Toggle/change the selected setting or launch Mini-Games

• A or MODE: Save settings to EEPROM and return to the main screen


Mini-Games Controls

• Wheel: Move / Steer

• B: Fire / Confirm / Accelerate

• A: Secondary action (Superzapper, Pong difficulty, handlebar recenter)

• SELECT: Return to the 5-game selection menu

• MODE: Exit Mini-Games back to the main screen

💻 Compilation & Upload

1. Install the Arduino IDE (1.8.x or 2.x).
   
3. Install the HID-Project library (by NicoHood) via the Arduino Library Manager.
   
5. Select Arduino Leonardo or Arduino Micro under Tools → Board.
   
7. Open firmware/arduino_arcade_spinner/arduino_arcade_spinner.ino, compile, and upload.
   

🙏 Credits & Acknowledgments

• Inspired by the USB-Spinner project by tinkerbuild for the original hardware concept and rotary encoder spinner idea.

• Uses the HID-Project library by NicoHood for native USB Mouse/Keyboard HID compatibility under Linux/Recalbox/Batocera.
