# Sony CDP-CX355 WiFi Remote Control

A WiFi-based remote control system for Sony CDP-CX355 disc changers using Arduino Uno R4 WiFi and the S-Link protocol. Transform your vintage Sony disc changer into a network-connected device with a web-based interface for disc management and playback control.

## What It Does

This project creates a bridge between your Sony CDP-CX355 disc changer and your home network, allowing you to:

- **Remote Control**: Play, stop, pause, skip tracks, and power on/off your disc changer from any device on your network
- **Disc Management**: Browse, edit, and organize disc titles/memos for up to 300 discs through a web interface
- **Direct Disc Selection**: Jump directly to any disc number (1-300) with a single click
- **Title Sync**: Write titles to the CDP-CX355's own memo memory over S-Link, and read titles back from the device
- **LED Matrix Display**: Visual feedback on the Arduino showing connection status and the device hostname
- **Now Playing**: A banner at the bottom of the page shows the disc, its title, and the track whenever the player reports it is playing or paused

### User Experience

1. **Setup**: Connect the Arduino to your CDP-CX355's S-Link port and power on
2. **Connect**: The device joins your WiFi network and scrolls its hostname (`sony-remote.local`) on the LED matrix
3. **Control**: Open any web browser and navigate to `http://sony-remote.local`
4. **Manage**: Use the web interface to:
   - Scroll through your discs with their titles; the list loads as you go
   - Click play buttons to directly select and play any disc
   - Edit disc titles and save them to the player and EEPROM
   - Control basic playback functions (play/stop/pause/next/previous)
   - See what is playing in a banner that follows the player, not the buttons

## Architecture

### Hardware Components
- **Arduino Uno R4 WiFi**: Main controller with built-in WiFi and LED matrix
- **S-Link Connection**: Communicates with Sony CDP-CX355 using Sony's proprietary S-Link protocol (single wire, pin 8)
- **EEPROM Storage**: Persistent storage for disc titles/memos (up to 300 discs)

### Software Components
- **S-Link Protocol** (`SLinkProtocol`): Sony S-Link/Control-A1 communication with command queuing
- **Web Server / UI** (`main.cpp` + `WebUI.hpp`): HTTP server serving the single-page interface and JSON API
- **Disc Storage** (`DiscStorage`): EEPROM-based persistence for disc metadata
- **LED Matrix Controller** (`LedMatrixController`): Visual feedback using Arduino's built-in LED matrix
- **WiFi Manager** (`WiFiManager`): Network connection and mDNS hostname management
- **HTTP Parser** (`HttpParser`): Minimal HTTP request parsing with a 2 s per-request deadline
- **Watchdog**: 5 s hardware watchdog; the board resets itself instead of hanging if the modem or a socket locks up

### Communication Flow
```
Web Browser → HTTP/JSON → Arduino Uno R4 WiFi → S-Link Protocol → CDP-CX355
```

## Getting Started

### Prerequisites

#### Hardware Required
- Arduino Uno R4 WiFi board
- Sony CDP-CX355 (or compatible CX-series) disc changer
- S-Link cable: a cable with a 3.5 mm mono plug for the player's Control A1 jack
- 220Ω resistor and a 1N4148 (or 1N914) small-signal diode for S-Link line protection; a 1N4007 rectifier diode also works (see Hardware Setup)

#### Software Required
- [PlatformIO](https://platformio.org/)

### Installation

1. **Clone the Repository**
   ```bash
   git clone <repository-url>
   cd cdp-cx355
   ```

2. **Install PlatformIO**
   ```bash
   pip install platformio
   ```

3. **Configure WiFi Credentials**
   - Create `src/Secrets.hpp` (it is gitignored)
   ```cpp
   #define WIFI_SSID "your-network-name"
   #define WIFI_PASSWORD "your-password"
   ```

4. **Build and Upload**
   ```bash
   pio run --target upload
   ```

### Hardware Setup

1. **S-Link Connection**
   - Connect Arduino pin 8 to your CDP-CX355's S-Link port
   - Use a 220Ω resistor and diode for line protection
   - Ensure proper ground connection between devices

   The S-Link port is the 3.5 mm mono jack labeled CONTROL A1 II on the back of the player. Tip is the signal, sleeve is ground. The line idles at 5 V.

   ```
   Arduino Uno R4 WiFi                               3.5 mm mono plug
                                                     (CONTROL A1 II jack)

     5V  ─────────────┐
                      │ cathode (stripe end)
                   1N4148
                      │ anode
     D8  ─────────────┴──────[ 220Ω ]──────────────  Tip    (signal)

     GND ──────────────────────────────────────────  Sleeve (ground)
   ```

   - **Signal**: pin D8 → 220Ω resistor → plug tip. The resistor is in series with the signal.
   - **Diode**: from the D8 wire, on the Arduino side of the resistor, to the 5V pin, stripe end toward 5V. It only conducts if a spike lifts the line above 5 V. Reversed, it holds D8 at 5 V and nothing works. A 1N4007 can be used in place of the 1N4148, wired the same way: the bus is far too slow (~355 bps) for its extra capacitance to matter. It is a slower diode, so it reacts a little later to a very fast spike such as a static discharge. The 1N4007 note is from the diode's data; only the 1N4148 has been tested on hardware.
   - **Ground**: GND → plug sleeve.

   The same circuit on a breadboard, with no solder:

   ![Breadboard wiring: 5V to row 3, D8 to row 7, GND to row 15, the diode from row 7 to row 3 with its stripe end in row 3, the resistor from row 7 to row 12, the plug tip to row 12 and the plug sleeve to row 15](docs/breadboard-wiring.svg)

   The five holes in one row of a breadboard half are joined inside, so parts in the same row are connected. The row numbers are examples; any rows work if the same parts share a row. Keep everything on one half of the board, because the two halves are not joined. D8 needs two parts on it (the resistor and the diode), which is why a breadboard or a soldered joint is needed. If every command times out, check first that the tip wire is in the same row as the resistor leg.

   > **The diode position comes from this fork, not from the original build.** The original build notes say only "220Ω resistor and diode"; they do not say where the diode goes. The clamp-to-5V position above is a standard input-protection arrangement chosen by reasoning. It has been tested on hardware on a breadboard with a 1N4148: the link works in both directions with the diode in place. That shows the diode does not disturb the bus; its protection against a spike has not been tested. Do not put a diode in series with the signal: the single wire carries data both ways, and a series diode blocks one direction. The series resistor and the ground wire are the documented parts.
   >
   > To bring it up safely: wire only the resistor and ground first, confirm that the web page shows the player's status, then add the diode and confirm again. Check tip and sleeve of your cable with a meter before connecting.

2. **Power Up**
   - Power on the Arduino (via USB or external power)
   - Power on your CDP-CX355
   - Watch the LED matrix for WiFi connection status

3. **Find Your Device**
   - The LED matrix scrolls the hostname (`sony-remote.local`) once connected
   - Navigate to `http://sony-remote.local` in your web browser
   - Alternative: check your router's DHCP client list for the IP address and use `http://[IP-ADDRESS]`

## Web Interface

The interface has three functional areas, protected by a global busy lock so commands can't be spammed while the slow S-Link bus is working.

### Transport Controls
- **Play / Stop / Pause / Next / Previous**: Basic playback control
- **Power On / Power Off**: Explicit power commands; no state is tracked, so they cannot get out of sync with the player

### Now Playing Banner
A fixed banner at the bottom of the page appears while the player is playing or paused and shows the disc number, its stored title, the track number, and the elapsed time and length of the track. It is hidden when the player is stopped or off.

The elapsed time is an estimate kept by the Arduino, not a value read from the player: a clock starts when the player announces a track start, holds while paused, and is cleared on stop, power off, a disc change, or a skip sent from this device. Only the track length is shown while the time is unknown, which is the case after the Arduino reboots (until the next track starts) and after a skip (until the player announces the new track). A fast-forward or rewind on the player's front panel or remote makes it wrong until the next track. See `src/PlaybackClock.hpp`.

The banner is driven entirely by status frames the player broadcasts on the S-Link bus; the Arduino listens passively and the page polls `GET /status` every 2 seconds. Pressing buttons in the UI never updates it directly, so it stays correct when the player is operated from its front panel or remote. After the Arduino reboots the state is unknown until the player next reports something, which happens at the latest when the next track starts.

### Queue
Lists the discs that play after the current disc, in order, from the `queue` field of `GET /status`. Each row has a remove button. **Play Next Now** plays the first queued disc at once; **Clear** empties the queue after a confirmation. A change shows at the next status poll, within 2 seconds.

### Disc Collection
The list loads 25 discs at a time as you scroll, so the Arduino never serves more than one page per request while the browser keeps every row it has loaded:

- **Infinite Scroll**: The first 25 discs load when the page opens; the next 25 load as you near the bottom, through disc 300
- **Jump to Range**: Pick a range (e.g., "Discs 101-125") from the dropdown to clear the list and restart scrolling from there
- **Disc Rows**: one line per disc showing its number, title (a dash for an empty slot), an Add to Queue button and a Play button:
  ```
  DISC 006  Jurassic Park            [+] [>]
  ```
  - **+**: Adds the disc to the end of the queue (see Disc Queue)
  - **Play**: Immediately selects and plays the disc
  - **Tap the row** to open the editor dialog for that disc, which holds the title field (13 character limit) and the Save and Discover buttons. There is one editor for the whole page rather than a set of controls under every row
  - **Save**: Writes the title to the CDP-CX355's memo memory via S-Link, then reads it back and stores it in EEPROM
  - **Discover**: Queries the CDP-CX355 for the disc's title (memo or CD TEXT) and stores it in EEPROM. If the player reports no title, the stored title is cleared. An empty slot and a disc with neither memo nor CD TEXT get the same reply, so both come back blank; type the title by hand for the latter

### UI Locking During Operations
- All buttons and inputs dim while an operation is in progress
- A status indicator shows the current operation (e.g., "Saving disc 5...")
- The UI re-enables automatically after the operation's expected duration (0.5-5s depending on the command)

## API Reference

### `GET /`
Returns the main HTML interface.

### `GET /discs?page=N&limit=M`
Paginated disc information.
- `page` (optional): page number, default 1
- `limit` (optional): items per page, default 25, max 50

```json
{
  "discs": [
    {"d": 1, "m": "Album Title"},
    {"d": 2, "m": "Another Album"}
  ],
  "page": 1,
  "limit": 25,
  "total": 300,
  "hasMore": true
}
```

### `GET /status`
Last playback state reported by the player.

```json
{"state":"playing","disc":6,"track":2,"len":"3:27","pos":65,"title":"Jurassic Park","queue":[12,40]}
```

- `state`: `unknown` (nothing heard since boot), `off`, `stopped`, `paused`, `playing`
- `disc`, `track`: 0 until the player has reported them
- `len`: track length `m:ss` from the last track-start frame
- `pos`: estimated elapsed seconds of the track, or `-1` if unknown (see Now Playing Banner)
- `title`: the EEPROM memo for `disc`, or `""`
- `queue`: the discs that play after the current disc, in order (see Disc Queue). Older software has no `queue` field

### `POST /`
Command execution. Content-Type: `application/x-www-form-urlencoded`. Responds `204 No Content`; results arrive asynchronously over S-Link and are visible by re-fetching `/discs`.

**Transport commands**:
- `command=play` / `stop` / `pause` / `next` / `prev` / `powerOn` / `powerOff`

**Disc operations**:
- `command=playDisc&disc=5` — select and play a disc from track 1
- `command=playDisc&disc=5&track=3` — select and play a disc from a track (1-99; anything else plays track 1). Not available in the web page; untested on hardware
- `command=saveDiscTitle&disc=5&title=MyAlbum` — write the title to the CDP-CX355 and sync it back to EEPROM (`setDiscTitle` is accepted as an alias)
- `command=discoverTitle&disc=8` — read a disc's title from the CDP-CX355 into EEPROM

**Disc queue** (see Disc Queue):
- `command=queueAdd&disc=12` — add a disc to the end of the queue (20 discs at most)
- `command=queueRemove&index=0&disc=12` — remove the item at an index (from 0), only if that item is still that disc
- `command=queueClear` — remove all discs from the queue
- `command=queuePlay` — play the first queued disc now and remove it from the queue

Example automation:
```bash
curl -X POST http://sony-remote.local/ -d "command=playDisc&disc=5"
curl "http://sony-remote.local/discs?page=1&limit=10"
```

## Disc Queue

The player has no queue of its own. In ALL DISCS mode it plays the next full slot when a disc ends. The Arduino keeps a list of up to 20 discs in RAM. When a track starts on a different disc and the Arduino did not ask for that disc, the previous disc has ended: the Arduino removes the first queued disc from the list and sends `playDisc` for it. The next slot plays for a few seconds, then the player loads the queued disc. The logic is in `src/DiscQueue.hpp`.

- A disc change that the Arduino caused (`playDisc`, a queued disc, or `prev` back to the previous disc) does not count as the end of a disc. A `next` on the last track does count, because it skips past the end of the disc.
- A disc change from the front panel or the IR remote looks like the end of a disc, so it also starts the next queued disc.
- In 1 DISC mode the player stops at the end of a disc. That looks the same as a stop from the front panel, so the queue does not start.
- Shuffle across discs can start each track on a new disc, so the queue advances after each track. Do not use shuffle with the queue.
- Slots 201 to 300: the status listener accepts frames from 0x98 (slots 1 to 200) and 0x9B (slots 201 to 300). Playing slot 225, its status, and the queue in slots 201 to 300 were checked on hardware on 2026-12-02.
- The queue is lost when the Arduino restarts.
- Tested on hardware on 2026-11-21: at the end of a disc, the player went to the next slot, and the Arduino started the queued disc. "Play next disc now", and a front-panel disc change are not tested. The queue in slots 201 to 300 was checked on 2026-12-02. The desktop test is in `test/desktop/disc_queue_test.cpp`:

```bash
c++ -std=c++17 -Wall -Wextra -I src test/desktop/disc_queue_test.cpp -o /tmp/disc_queue_test && /tmp/disc_queue_test
```

## Backing Up and Restoring Titles

The player's memo memory is the primary copy of each title; the Arduino's EEPROM is a cache of it. If only the Arduino is replaced, **Discover** can re-read titles from the player. A backup protects against the other cases: the player is replaced, its memory is lost, or you want the list in a file.

Both procedures use the HTTP API, so they run from any machine on the network. Set `HOST` to the IP address rather than `sony-remote.local` if `.local` lookups are slow on your machine; the restore loop does one lookup per disc.

### Export

Writes one line per titled disc, `disc<TAB>title`, to `disc-titles.tsv`:

```bash
HOST=http://sony-remote.local
for p in 1 2 3 4 5 6; do
  curl -s "$HOST/discs?page=$p&limit=50" |
    python3 -c 'import sys, json
for d in json.load(sys.stdin)["discs"]:
    if d["m"]: print(d["d"], d["m"], sep="\t")'
done > disc-titles.tsv
```

### Restore

Writes each title to the player over S-Link and syncs it back into EEPROM, exactly as the **Save** button does. Each title takes several seconds on the bus, so the loop waits 5 seconds between discs; a full 300-disc restore takes about 25 minutes. Keep the player powered on.

```bash
HOST=http://sony-remote.local
while IFS=$'\t' read -r disc title; do
  echo "Disc $disc: $title"
  curl -s -o /dev/null -X POST "$HOST/" \
    --data-urlencode "command=saveDiscTitle" \
    --data-urlencode "disc=$disc" \
    --data-urlencode "title=$title"
  sleep 5
done < disc-titles.tsv
```

Edit `disc-titles.tsv` first to restore only some discs. The serial monitor logs `Setting title for disc N` and `Callback received for disc N: <title>` for each one.

## Storage

```cpp
struct DiscInfo {
    uint16_t discNumber;  // Disc number (1-300)
    char memo[16];        // Title/memo (13 chars used, null-terminated)
    bool isDataCD;        // Reserved; kept for record-layout stability
};
```

- **Record Size**: `sizeof(DiscInfo)` = 20 bytes (2 + 16 + 1, padded to 2-byte alignment)
- **Total**: 300 × 20 = 6,000 bytes of the Uno R4's 8KB emulated EEPROM (RA4M1 data flash)
- **Addressing**: sequential records from address 0; zero-indexed internally, 1-indexed in the UI
- **Robust Reads**: never-written records (erased flash) are normalized on read, so the UI shows clean empty slots

## S-Link Protocol Notes

This project implements Sony's proprietary S-Link (Control-A1) protocol, based on [Ircama's Sony_SLink library](https://github.com/Ircama/Sony_SLink) timings.

### Addressing and Encoding
```
0x90 - CDP unit, discs 1-200
0x93 - CDP unit, discs 201-300
Disc byte for 0x90: 1-99 BCD; 100-200 = value + 54 (100 -> 0x9A, 115 -> 0xA9, 200 -> 0xFE).
Disc byte for 0x93: disc - 200 in binary, not BCD (225 -> 0x19, 300 -> 0x64).
  BCD 0x25 for disc 225 played disc 237 (seen on hardware 2026-12-02).
Replies: 0x98 for discs 1-200, 0x9B for discs 201-300 (status frames checked
  on hardware 2026-12-02). A title query for disc 234 got "98 10" (no memo), so
  a title reply above 200 may come from 0x98 or 0x9B. src/DiscByte.hpp has the code.
```

### Commands Used
- Transport: play `0x00`, stop `0x01`, pause `0x02`, next `0x08`, prev `0x09`
- Power: on `0x2E`, off `0x2F`
- Disc select: `0x50` (disc + track)
- Title query: `0x40` (responds with `98 40 ...` followed by ASCII title bytes)
- Memo write: `0x80` (disc + 13 title bytes, space padded)
- Status query: `0x0F` (responds `98 70 00 SS 00 DD 00`: mode flags and current disc, but not play state)

### Status Frames the Player Broadcasts
Captured on a CDP-CX355; they match BigDave's 1998 notes for the CDP-CX250. First byte `98` = "from CD player 1".

| Frame | Meaning |
|---|---|
| `98 00` / `98 01` / `98 02` | Play / stop / pause (also sent as the ack to our commands) |
| `98 10` | Reply to a title query: no memo. Same for an empty slot and an untitled disc |
| `98 0E` | Reply: command refused, e.g. a memo write for a CD TEXT disc |
| `98 0F` | Reply: unknown command |
| `98 14` | Reply: invalid disc number |
| `98 50 DD TT MM SS` | Track started: disc, track, track length. Sent ~2.5 s after play and on every track change |
| `98 0C` | 29 seconds left in the track (used to correct the elapsed-time estimate) |
| `98 52 DD` / `98 58 DD` | Displaying / loaded disc DD (carousel moves take several seconds) |
| `98 61 FE 6B`, `98 08` | Model id and "ready" after power on |
| `98 2E` / `98 2F` | Power on / off |
| `98 51 TT II MM SS` | Elapsed time, once per second, only after command `0x25` (off with `0x26`); not used, because a frame every second would land in title-query capture windows and next to send-once transport commands. Elapsed time is estimated from `98 50` instead |

Disc byte encoding: 1-99 are BCD; 100-200 are `value - 54` (`0x9A`..`0xFE`). Track and times are BCD.

### Timing and Retry Behavior
- The line runs at roughly 355 bps; every command takes visible time
- Transport commands are sent once (fire-and-forget) so a retry can't double-execute them
- Title queries and disc selection retry up to 5 times, with a short growing delay between send and listen (0.5ms increments) and 100ms between attempts
- Responses are captured with a 0.2s listening window
- Commands are queued and executed one at a time; the queue waits for the bus to be idle

### Serial Monitor
The serial monitor (115200 baud) logs every queued command, raw S-Link responses, parsed titles, and HTTP commands as they arrive — this is the main debugging tool.

### Troubleshooting
- **No response to commands**: confirm the CDP-CX355 is powered on, check the pin 8 connection and shared ground. On a breadboard, a wire one row off looks exactly like this: the serial log shows `Timeout` for every title query and `/status` stays `unknown`
- **Discover blanks the title**: the player answered `98 10`, "no memo". Either the slot is empty or the disc has no memo and no CD TEXT; the player cannot tell these apart, so type the title manually
- **Discover returns blank for a CD TEXT disc**: the player only reads CD TEXT when it loads the disc, so a disc that has not been played since it went into the slot has no title yet. Play it once, then Discover again
- **Save does nothing on a CD TEXT disc**: the player refuses the memo write with `98 0E` and keeps the disc's own title. The UI cannot tell this from a successful save, but the read-back leaves the stored title unchanged
- **A Bonjour resolve never finishes** (`dns-sd -L` waits forever, Android `NsdManager` never calls back): the TXT record has length 0. RFC 6763 requires at least one byte. Register the service with `nullptr` as the TXT text, not with the 3-argument `addServiceRecord`, which passes `""`. Fixed in `WifiManager.cpp`
- **Safari on iPhone says the page cannot be found**: it tries HTTPS first. Type `http://sony-remote.local` in full and bookmark that
- **Line protection**: a 220Ω series resistor and a clamp diode protect the single-wire bus (see Hardware Setup). If the link stops working after adding the diode, check its direction
- **Device unreachable after a router reboot**: it re-joins on its own within about 10 seconds of the network returning; the serial log shows `WiFi link lost. Reconnecting...` followed by the new IP
- **Device rebooted by itself**: the serial banner reappearing without a power cycle means the watchdog fired; the preceding log lines show which phase hung

## Code Structure

- `src/main.cpp` — setup, command handlers, HTTP request routing
- `src/WebUI.hpp` — embedded web interface (HTML/JS) and the `/discs` and `/status` JSON endpoints
- `src/SLinkProtocol.cpp/.hpp` — S-Link protocol implementation and command queue
- `src/PlaybackClock.hpp` — elapsed-time estimate from the player's status frames (no Arduino dependencies)
- `src/WifiManager.cpp/.hpp` — network connection and mDNS
- `src/HttpParser.cpp/.hpp` — HTTP request parsing
- `src/DiscStorage.hpp` — EEPROM-based disc metadata storage
- `src/LedMatrixController.hpp` — LED matrix display control
- `src/Secrets.hpp` — WiFi credentials (not in git)
- `tools/slink-sniffer/` — standalone PlatformIO sketch that logs every frame on the S-Link bus and transmits hex typed over serial; used for the protocol research above (see its README)

### Building
```bash
pio run              # build
pio run --target upload
pio device monitor   # serial output at 115200 baud
```
Behavioral testing requires the actual hardware — the S-Link protocol can't be exercised without a connected CDP unit.

## Technical Specifications

- **Microcontroller**: Renesas RA4M1 (ARM Cortex-M4 @ 48MHz): 256KB flash, 32KB SRAM, 8KB data-flash EEPROM
- **WiFi**: ESP32-S3 module (802.11 b/g/n), HTTP on port 80, mDNS as `sony-remote.local`
- **Bonjour (DNS-SD)**: announces the service `sony-remote._http._tcp.local` on port 80 with an empty TXT record (one `0x00` byte), so apps and phones can find the device by browsing for `_http._tcp`. Tested on hardware on 2026-11-20: `dns-sd -L sony-remote _http._tcp local.` on a Mac returns `sony-remote.local.:80`, and a browse question for `_http._tcp.local` gets SRV, TXT, PTR and A at once. The responder does not answer a direct SRV or TXT question for the service name; resolvers get those records from the browse answer and the announcement every 90 s
- **S-Link**: single-wire bidirectional, 5V logic, ~355 bps
- **Disc capacity**: 300 (CDP-CX355 hardware limit); titles 13 characters

## Known Limitations

- S-Link is slow; saving or discovering a title takes several seconds
- No authentication and HTTP only — intended for trusted local networks
- CD TEXT discs cannot be retitled: the player keeps the disc's own title and refuses memo writes for it, so Save appears to work but changes nothing

## Future Work

- Indicate in the UI whether a title is editable (memo) or read-only (CD TEXT)
- Playback animations on the LED matrix

## License

[Add your preferred license here]

## Credits

- S-Link protocol implementation based on [Ircama's Sony_SLink library](https://github.com/Ircama/Sony_SLink)
- Arduino framework and WiFiS3 library for network connectivity
- PlatformIO for build system and dependency management
