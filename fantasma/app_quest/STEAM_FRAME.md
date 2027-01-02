# NexoVR on Steam Frame

Status: tried on a real Frame with a PS5 on 2026-12-30. The app opens, starts NexoVR on the PS5, connects by the way below, and
Resident Evil 4 runs. Open there: cutscenes do not play properly, the controllers point a little too high, and the shotgun's fore-end
cannot be pumped.

The same `NexoVR.apk` serves Quest and Steam Frame. On the Frame it runs inside Lepton, Valve's Android container, and OpenXR is
SteamVR's.

## What the app does there

- **Knows the headset** by `/vendor/etc/openxr/1/active_runtime.json`, which points at SteamVR (`src/aparelho.h`).
- **Controllers:** own bindings for the Frame controller (`src/entrada.c`), with Oculus Touch as the fallback.

  | Touch | Frame |
  |---|---|
  | X / A | D-pad down / A |
  | Y / B | D-pad up, left or right / B, X or Y |
  | Menu (left) | View |

- **Controller offset:** if a game holds the controllers at the wrong angle, tap the menu button, then "Controller offset". Tilt, turn,
  distance and height change while the game shows the result, and are kept for that game only (`src/game_offsets.h`). Quest has it too.
- **Hand tracking is off:** SteamVR makes hands up from the controllers, and the app would take them for bare hands and switch the
  controllers off.
- **Eye tracking:** the game gets where the player looks (`FANG`, `../src/cabeca.h`), through `XR_EXT_eye_gaze_interaction`. It is on
  wherever the runtime says the headset follows the eyes, so a Quest 3 or 3S, which cannot, keeps "straight ahead". Off switch: Settings,
  Advanced. A Quest Pro also needs a permission that the app does not ask for yet.
- **Picture:** starts at 2304x2534 per eye and adjusts by measurement. If SteamVR refuses foveated images, it goes on without them.
- **Video:** if Android offers only decoders that run on the CPU, it asks the PS5 for the software encoder and at most 30 Mbps.
- "Your room" is hidden: SteamVR has no `XR_FB_passthrough`.

## The connection

Normally the PS5 calls the headset on ports 47360 to 47362. Lepton keeps Android apps behind its own network, and the only port
documented as open from outside is 5555 (adb). So on the Frame the app calls the PS5 on TCP port 47365 and leaves three connections
waiting (`src/tunel.c`). When the game or NexoVR on the PS5 connects to its own `127.0.0.1`, as for the USB cable, a waiting connection
carries it to the app (`../residente/tunel.c`). Other headsets do this only after 20 seconds without a word from a known PS5.
Test on a PC: `sh testes/rodar_tunel.sh`.

## The log, without adb

The app writes these while it runs, each line at once, with network addresses removed, in `Android/data/com.nexovr.app/files/`:

- `NexoVR-log.txt`: this run. Past 4 MB it starts again.
- `NexoVR-log-previous.txt`: the run (or the 4 MB) before.
- `NexoVR-log-PS5.txt`: the PS5's own log, about once a minute while connected (Frame only).

Where Lepton keeps that folder in SteamOS depends on how the app was started. In Desktop Mode, this copies them to the desktop:

    find ~ /run/media -path ~/Desktop -prune -o -name 'NexoVR-log*.txt' -exec cp {} ~/Desktop/ \; 2>/dev/null

## Known limits

1. **The PS5 must run the matching PS5 program.** An older one does not know the way below, and the menu stays waiting.
2. **Video may be decoded by the CPU.** In October 2026 Lepton did not give Android apps the video chip. Expect stutter until it does.
3. The USB cable mode talks to adb on the headset. On the Frame, adb over USB reaches SteamOS, not Lepton.

## Trying it

1. Turn on Developer Mode on the Frame and start "Lepton Development".
2. `adb connect frame`, then `adb install NexoVR.apk`, and open NexoVR.
3. `adb logcat | grep -iE "nexo|openxr"` shows how far it gets. Good signs: `device: Steam Frame`, `OpenXR: estado 5` (focused),
   `tunel: the PS5 took the call`, and `PS5 ligado por`. `video: ... opens with` names the decoder.

## Sources

- https://partner.steamgames.com/doc/steamhardware/steamframe/input
- https://partner.steamgames.com/doc/steamframe/engines/custom (also eye tracking)
- https://partner.steamgames.com/doc/steamhardware/steamframe/adb_lepton
- https://github.com/saphid/frame-control/blob/main/docs/vr-apks.md
- https://mixed-news.com/en/valve-steam-frame-lepton-hardware-video-decoder-work-item/
