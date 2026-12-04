# GPP Link for your DAW (desktop plugin)

GPP Link as a plugin for **MPC 3 on your computer**, Logic, Ableton, Studio One, FL Studio,
Cubase and other DAWs. VST3 and AU on Mac (Apple Silicon and Intel), VST3 on Windows.
Free on GitHub, part of GPP Link. By BeatsbyLonza.

## How it works

1. Bounce your beat like normal (in MPC 3: export the song or sequence to a WAV).
2. Put **GPP Link** (by BeatsbyLonza) on any track.
3. Tap **PICK FILE** and choose the beat you just bounced.
4. Tap one:
   - **SEND TO GPP**: goes to Get Producers Paid, up to your store as a draft.
   - **SEND TO FOLDER**: lands in your Beats folder, in **From DAW**.
   - **SEND TO MPC**: goes to an MPC that has GPP Link open (pick it with the arrows).
     It lands in **From Computer** on the MPC.

The plugin talks to the **GPP Link hub** on the same computer, so keep the hub running
(1.3 or newer). The top of the plugin shows whether the hub is running and whether
Get Producers Paid is connected. The sound passes through untouched.

The picked file is saved with your session.

## Install

- **Mac:** open the zip, then double-click **Install GPP Link Desktop.command**.
  If macOS blocks it, open System Settings > Privacy & Security and click Open Anyway.
- **Windows:** open the zip, then double-click **Install GPP Link Desktop (Windows).bat**
  (it asks for permission to copy into `C:\Program Files\Common Files\VST3`).

Then restart your DAW or rescan plugins. In MPC 3, open the plugin browser and rescan if
it doesn't show up.

## Build it yourself

Needs [DPF](https://github.com/DISTRHO/DPF) in `../dpf`:

```
git clone --recursive https://github.com/DISTRHO/DPF ../dpf
make                          # this computer
make macos-universal-10.15    # Mac, Apple Silicon and Intel in one
```

MIT licence. DPF is ISC licensed.
