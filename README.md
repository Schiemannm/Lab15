# showctl – DMX Lighting Cue Controller
## **Matthew Schiemann**
CPE 2600 Sys Pro 121
Lab 15 – Final Project

---

## Purpose

`showctl` is a command-line lighting console. 
It reads a **show file** of lighting cues and plays them back on lights through an **Art-Net node**, 
the same way a stage manager calls cues during a theater show.

Each cue is a complete "look" (a level for every DMX channel) plus a **fade time**. When the operator presses **Enter (GO)**, the program smoothly crossfades from whatever is on stage to the next cue. The DMX universe is sent over the network about 40 times per second while the operator keeps control of the show.

It was built and tested with an Art-Net pixel driver running a strip of **20 RGB pixels** (DMX channels 1–60).

## Features

- Loads any number of cues from a plain-text show file (pixel ranges, single pixels or single channels)
- Timed **crossfades** between cues, including reversing smoothly mid-fade with BACK
- **GO / BACK / BLACKOUT / QUIT** operator commands
- Sends standard **Art-Net (ArtDmx)** packets over UDP to any node or broadcast address
- Steady frame rate (default 40 fps) using absolute-time sleeps
- **Show log** (`show.log`): a timestamped line for every cue fired
- **Ctrl+C safety:** the lights black out before the program exits
- rror messages with line numbers for mistakes in the show file

---
## Building
make all 

## Use
./showctl -f <show file> -i <node IP> [-u universe] [-r fps]
./showctl -f demo_show.txt -i 192.168.1.40

| Option | Meaning | Default |
| --- | --- | --- |
| `-f <file>` | Show file to load (**required**) | – |
| `-i <ip>` | Art-Net node IP, or a broadcast address such as `192.168.1.255` (**required**) | – |
| `-u <num>` | Art-Net universe, 0–32767 | 0 |
| `-r <fps>` | Frames per second sent, 1–44 | 40 |
| `-h` | Show help | – |

### Commands

| Type | Action |
| --- | --- |
| **Enter** | **GO**: fade to the next cue |
| `b` | **BACK**: fade to the previous cue |
| `x` | **BLACKOUT**: all channels to 0 instantly |
| `q` | **QUIT**: black out and exit |
| Ctrl+C | Emergency stop: black out and exit |


## Show file format
One cue per line. Lines starting with `#` and blank lines are ignored.

<cue#> <fade seconds> <name> <settings...>

| Setting | Meaning | Example |
| --- | --- | --- |
| `ch=level` | One DMX channel (1–512) at a level (0–255) | `5=200` |
| `pA-B=R,G,B` | Pixels A through B set to a color (3 channels per pixel) | `p1-10=255,0,0` |
| `pA=R,G,B` | One pixel | `p7=0,0,255` |

- Any channel not in a cue goes to 0
- Settings are applied left to right, so they layer
- A fade time of `0` is an instant snap cue.
- Pixel *n* uses channels 3n−2, 3n−1, 3n (pixel 1 = channels 1–3), so one universe holds up to 170 pixels.

Example lines from `demo_show.txt`:

3   5.0   Sunrise     p1-20=160,40,0  p6-15=255,90,0  p9-12=255,160,40
6   0.0   Lightning   p1-20=255,255,255
11  3.0   Blackout

## How it works

### Program structure

| File | Purpose |
| --- | --- |
| `showctl.c` | `main`: getopt, operator command loop, output thread, fades, log, signal handling |
| `cues.c` / `cues.h` | Reads the show file into a dynamically sized array of cues |
| `artnet.c` / `artnet.h` | Opens a UDP socket and builds and sends Art-Net packets |
| `Makefile` | Builds the three object files and links them with `-pthread` |

### Two threads

 main thread (operator) 
 output thread (ran 40 times /s)

Mem check
valgrind --leak-check=full ./showctl -f show.txt -i 192.168.1.40

cpd