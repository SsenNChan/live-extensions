# Live Extensions

A collection of extensions and devices for Ableton Live. Each project has its own directory. Platform requirements are listed per device.

## Devices

| Device | Platform | Download |
| --- | --- | --- |
| [Lyrics Notepad](lyrics-notepad/) | **Windows x64 only** | [Lyrics Notepad.amxd](https://github.com/SsenNChan/Live-Extensions/raw/refs/heads/main/lyrics-notepad/Lyrics%20Notepad.amxd) |

## Lyrics Notepad

Lyrics Notepad is a Max for Live audio effect with a floating lyrics window. It stores lyrics and timing markers in the Live Set and highlights the current line during playback. Follow mode centers the current line and dims earlier lines.

### Install and use

**Requires Ableton Live with Max for Live on Windows x64.** The `.amxd` contains the device and its runtime files.

1. Put `Lyrics Notepad.amxd` in your Live User Library and load it on an audio or instrument track.
2. Click **Open Notepad**. With playback stopped, use the pencil button to paste or edit lyrics.
3. To add timing markers, select a starting line and enable **Record**. Click the return-arrow button when you hear the start of each line. Timing markers are visible in Record mode.
4. Enable **Follow** to center the highlighted line during playback. Save the Live Set to keep the lyrics and timing markers with your project.

### Build from source

Building the Windows device requires Git, Node.js, Visual Studio with the C++ x64 tools, and the Windows SDK. The build script fetches the pinned [Cycling ’74 Max SDK](https://github.com/Cycling74/max-sdk-base).

From the repository root, run these commands in PowerShell.

```powershell
.\lyrics-notepad\build-window.ps1
node .\lyrics-notepad\build-device.mjs
```

The packed device is written to `lyrics-notepad/Lyrics Notepad.amxd`.

## License

[MIT](LICENSE)
