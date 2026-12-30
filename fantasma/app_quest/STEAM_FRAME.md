# NexoVR on Steam Frame

Status: written from Valve's documentation and public reports. **Not tested on a headset yet.**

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

- **Hand tracking is off:** SteamVR makes hands up from the controllers, and the app would take them for bare hands and switch the
  controllers off.
- **Picture:** starts at 2304x2534 per eye and adjusts by measurement. If SteamVR refuses foveated images, it goes on without them.
- **Video:** if Android offers only decoders that run on the CPU, it asks the PS5 for the software encoder and at most 30 Mbps.
- "Your room" is hidden: SteamVR has no `XR_FB_passthrough`.

## Known limits, outside the app

1. **The PS5 may not reach the app.** The PS5 connects to the headset on ports 47360 (UDP and TCP), 47361 and 47362 (TCP). Lepton
   uses its own network, and the only port documented as open from outside is 5555 (adb). If the others are closed, the menu opens
   but stays waiting for the PS5.
2. **Video may be decoded by the CPU.** In October 2026 Lepton did not give Android apps the video chip. Expect stutter until it does.
3. The USB cable mode talks to adb on the headset. On the Frame, adb over USB reaches SteamOS, not Lepton.

## Trying it

1. Turn on Developer Mode on the Frame and start "Lepton Development".
2. `adb connect frame`, then `adb install NexoVR.apk`, and open NexoVR.
3. `adb logcat | grep -iE "nexo|openxr"` shows how far it gets. Good signs: `device: Steam Frame`, `OpenXR: estado 5` (focused),
   and `PS5 ligado por`. `video: ... opens with` names the decoder.

## Sources

- https://partner.steamgames.com/doc/steamhardware/steamframe/input
- https://partner.steamgames.com/doc/steamframe/engines/custom
- https://partner.steamgames.com/doc/steamhardware/steamframe/adb_lepton
- https://github.com/saphid/frame-control/blob/main/docs/vr-apks.md
- https://mixed-news.com/en/valve-steam-frame-lepton-hardware-video-decoder-work-item/
