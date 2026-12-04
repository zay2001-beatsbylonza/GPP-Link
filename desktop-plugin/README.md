# GPP Link for MPC 3 in controller mode (and other DAWs)

The GPP Link MPC plugin, on your computer: the same cassette, pickers and buttons, the
LINK and RECEIVED tabs, working the same as standalone mode. Use it when your MPC is in
**controller mode** with MPC 3 on your computer (it also works in Logic, Ableton, Studio
One, FL Studio and other DAWs). VST3 and AU on Mac (Apple Silicon and Intel), VST3 on
Windows. Free on GitHub, part of GPP Link. By BeatsbyLonza.

## How it works

Put **GPP Link** (by BeatsbyLonza) on any track in MPC 3. The hub lists it as
**MPC Controller**, right next to your MPCs in standalone mode, so you can send beats to it
from the hub page and your phone.

Everything stays in your Beats folder, next to From MPC and the others:

- **SEND TO MPC**: the Computer Files pick lands in `Beats/MPC Controller/From Computer`.
  Load it from there in MPC 3's browser.
- **SEND TO FOLDER / SEND TO GET PRODUCERS PAID**: the From MPC pick goes to
  `Beats/From MPC/MPC Controller` (like any MPC) or to Get Producers Paid. Export to
  `Beats/MPC Controller/To Computer` in MPC 3, or tap **PICK FILE** to choose a bounce
  from anywhere.
- **SEND STEMS TO GET PRODUCERS PAID**: the Computer Stems pick.
- **RECEIVED** tab: everything this computer received, newest first, with the cassette.
- **CASSETTE PLAY**: hear the picked beat through the track.

Click the arrows, or use the mouse wheel over a picker, to turn it like a Q-Link.

The plugin talks to the **GPP Link hub** on the same computer, so keep the hub running.
(If the hub runs on another computer, put its address in `Documents/GPP Link/GPP Link hub.txt`;
the plugin's folders are then in `Documents/GPP Link`.)

## Install

- **Mac:** open the zip, then double-click **Install GPP Link Desktop.command**.
  If macOS blocks it, open System Settings > Privacy & Security and click Open Anyway.
- **Windows:** open the zip, then double-click **Install GPP Link Desktop (Windows).bat**
  (it asks for permission to copy into `C:\Program Files\Common Files\VST3`).

Then restart MPC 3 (or your DAW) or rescan plugins.

## Build it yourself

Needs [DPF](https://github.com/DISTRHO/DPF) in `../dpf` and Python 3:

```
git clone --recursive https://github.com/DISTRHO/DPF ../dpf
make                          # this computer
make macos-universal-10.15    # Mac, Apple Silicon and Intel in one
```

MIT licence. DPF is ISC licensed. DejaVu fonts: see fonts/DejaVu-LICENSE.txt.
