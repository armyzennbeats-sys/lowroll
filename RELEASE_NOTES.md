## Install on Mac (recommended, no Apple warning)

Quit your DAW, open **Terminal** and paste:

```
curl -fsSL https://raw.githubusercontent.com/armyzennbeats-sys/lowroll/main/install.sh | bash
```

This installs or updates **LowRoll**, **LowFlow** and **Cordz**. Then rescan plugins in your DAW
(FL Studio: Options > Manage plugins > Find installed plugins).

## Manual download

If you download `LowRoll-macOS.zip` below with a web browser, macOS will say it
"can't be opened because Apple cannot check it for malicious software".
After copying `LowRoll.vst3` into `~/Library/Audio/Plug-Ins/VST3/`, run this in Terminal to allow it:

```
xattr -cr ~/Library/Audio/Plug-Ins/VST3/LowRoll.vst3
```
