<h1 align="center">Sonic and the Black Knight for PlayStation 3</h1>

<p align="center">
  <a href="https://discord.gg/RJD3N5F3x9"><b>Join our Discord</b></a> for help, news and feedback
</p>

Sonic and the Black Knight on the PlayStation 3. It isn't an emulator: the Wii and the PS3 both have PowerPC processors, so the game's own code runs directly on the console.

## How you can help

Play a level or two, then [open an issue](https://github.com/jpolo1224/sbk-ps3/issues) with:

- **Your console:** model, and whether it runs CFW or HEN.
- **What you saw:** whether it was smooth or slow, and in which level. Crashes, freezes, wrong colors, missing objects and sound problems are all worth reporting.
- **The log file:** `dev_hdd0/game/SBKPS3001/USRDIR/log.txt`. It holds the timings I need to make the game faster on a real PS3. Copy it before you start the game again, because every start writes a new one.

"It worked fine" is useful too!

## What's in it

- **Set up from USB.** Put your game's files on a USB drive, start the game, and it copies them to the console with a progress bar. You only need the drive once.
- **A check of your game files.** A damaged file is named, so it can't leave you stuck on a loading screen.
- **720p widescreen,** at the game's own 30 FPS target.
- **The whole game's controls on a PS3 controller.** One button swings the sword, and the game shows PlayStation buttons on screen.
- **A settings menu.** Press Select and Start together at any time for the volume, vibration, stick dead zone, and to change what each button does.
- **English, French, Spanish, German, Italian and Japanese.** A new save starts in your console's language, and you can change it in the game's own Options.
- **Battle mode for up to four players,** with a controller for each.

## What you need

- A PlayStation 3 that can run homebrew, or [ARMSX3](https://github.com/ARMSX2/ARMSX3) on Android.
- Your own copy of Sonic and the Black Knight, **US version (RENE8P)**. The game is not included.
- [Dolphin](https://dolphin-emu.org) on a computer, to extract the disc.
- About 3.5 GB of free space on the console, and a USB drive formatted as FAT32.

## How to play

1. Install `sbk-ps3.pkg` like any other package.
2. In Dolphin, right-click the game and choose **Properties**. In the **Filesystem** tab, right-click the disc and extract all of it.
3. Copy the extracted folder to a USB drive. It has the folders `sys` and `files` in it, and its name doesn't matter.
4. Plug the drive in and start the game.

**Why not the ISO itself?** Wii discs are encrypted, and the port doesn't include Nintendo's keys. Dolphin extracts the disc for you, and you only have to do it once.

## Controls

| Button | On the Wii |
| --- | --- |
| Left stick | Control stick |
| Left stick, while Sonic holds his sword into a beam of light | Tilt the Wii Remote |
| Square | Swing the Wii Remote (sword) |
| Cross | A |
| Circle, R1 or R2 | B |
| L1 | Z |
| L2 | Shake the Nunchuk |
| Triangle | C |
| D-pad | D-pad |
| Start | + |
| Select | - |
| L3 / R3 | 1 / 2 |
| Select + Start | The port's settings |

On the title screen, press Cross and Circle together. You can change the buttons in the settings, and the pictures in the game follow. The settings can also turn up and down around for the beams of light, and **Move with** moves Sonic with the D-pad instead of the left stick.

## About the code

No game file is in this repository. The game's code is translated on your own computer from your own disc.

`ps3/gx` is the renderer of [mkwps3](https://github.com/rooklz/mkwps3) by rooklz, with changes. Licence: GPL-3.0 or later (LICENSE), other notices are next to the files they are about.

## Thank you

To yunophilia for [BlackKnightRecomp](https://github.com/yunophilia/BlackKnightRecomp), which was a map of the game's code, to rooklz for the renderer of [mkwps3](https://github.com/rooklz/mkwps3), to the Dolphin team, and to the PS3 homebrew community behind PSL1GHT. None of this would exist without them.

This is a free fan project, not affiliated with or endorsed by Sega, Nintendo or Sony.
