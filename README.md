# PlayerQV

**Windows x64 · v0.4.2** · [Руководство на русском](README.ru.md)

PlayerQV is a lightweight media player for Windows 10 and 11. Drop a video, an album, or a folder into the window to start playback. The controls appear when a file opens. The interface is currently in Russian.

**[Download PlayerQV for Windows x64](https://github.com/qviqliq/PlayerQV/releases/latest/download/PlayerQV-Setup-x64.exe)** · [Release notes and SHA-256](https://github.com/qviqliq/PlayerQV/releases/latest)

Run the unsigned installer and choose your Desktop and Start menu shortcuts. Setup downloads about 50 MB from GitHub for LAV Filters, xy-VSFilter and FFmpeg and checks each archive against its pinned SHA-256 digest. Use a current Windows 10 or 11 x64 installation with Windows tar.exe. Local playback works offline.

![PlayerQV home screen with file, folder and URL controls](docs/PlayerQV.png)

## New in 0.4.2

The title bar shows a single square to maximize the window and two overlapping squares to restore it. The icon follows the window state even when you double-click the header or use Windows shortcuts.

## New in 0.4.1

- The player now uses a single title bar. Drag the header to move the window or double-click it to maximize and restore.
- Setup paints each button in one pass, with no rectangular borders. Keyboard focus uses a change in brightness.

## New in 0.4.0

- Press F1 to browse the redesigned [keyboard guide](docs/shortcuts.png). File details, update messages and [confirmation dialogs](docs/prompt.png) share the same dark theme.
- PlayerQV picks one of [20 wallpapers](docs/wallpapers.jpg) at launch and skips the last one. The artwork is upscaled to 3840 × 2160. The player releases the decoded image while video is playing.
- In **Настройки → Ещё**, use **Проверить сейчас** to check GitHub Releases or turn **Автопроверка** off. Background checks are enabled by default, at most once every 24 hours while the player runs. No media paths or playback history are sent. Only you can open the release page and run an update.
- For future releases, publish a stable GitHub Release as Latest using a tag like `v0.4.3`. Keep the asset named `PlayerQV-Setup-x64.exe` and update the matching version in `updates.h` and the build metadata.

## Playback

- Open local media, M3U and M3U8 playlists, or a direct HTTP(S) link. Save the local items in your queue as an M3U8 playlist.
- Preview the time on the seek bar. Release to seek or press Esc to cancel. Drag the speed control to adjust playback from 0.5× to 2× in 0.05× steps on supported streams.
- Switch audio tracks and embedded subtitles. Load an external SRT file or place it next to the video with the same base name.
- Repeat a section with A–B markers, save a PNG frame, or export up to five seconds as a silent GIF.
- Resume local files and optionally register PlayerQV with Windows. You choose file associations in Windows Settings.

## Keyboard controls

| Action | Shortcut |
| --- | --- |
| Open files, a folder, or a URL from the clipboard | Ctrl+O, Ctrl+Shift+O, Ctrl+V |
| Play or pause | Space |
| Seek backward or forward | ← / → |
| Volume and mute | ↑ / ↓ and M |
| Previous or next item | P / N |
| Queue and save playlist | Q and Ctrl+S |
| Playback speed, repeat mode, A–B markers | X, R, B |
| Audio track or embedded subtitles | A / T |
| Load SRT and adjust timing | L and [ / ] |
| Save a frame or export a GIF | C / G |
| Settings, fullscreen, help | S, F, F1 |

## Build from source

The repository contains the application, artwork, tests and installer source. **Playback requires additional runtime files.** Compiled binaries and third-party codecs are excluded. See [NOTICE.txt](NOTICE.txt) for component versions and upstream projects.

Install Blood 0.0.28 with the matching std-store, LLVM with Clang and lld-link, Visual Studio C++ x64 tools with vswhere, the Windows SDK and PowerShell. Put Blood and LLVM on PATH, then run this command from the project root.

~~~powershell
.\build.cmd
~~~

The build writes `out\PlayerQV.exe`. Place the x64 Visual C++ runtime files `msvcp140.dll`, `vcruntime140.dll` and `vcruntime140_1.dll` beside it. The local `out\codecs` folder must contain LAV Filters 0.83 x64 and xy-VSFilter 3.2.0.810 x64 with their dependencies. GIF export and the integration test also require `out\codecs\ffmpeg.exe`. Copy the `wallpapers` directory into `out` to enable background rotation. KMPlayer is not required.

Run `.\test.ps1` to build the test executable, run the Blood tests and check playback and seeking against a generated two-track MKV. The script writes its results under `out`.

### Build the web installer

From a PowerShell session with the Visual Studio x64 Native Tools environment, prepare `out\payload` with the executable, PlayerQV.ico, the three runtime DLLs, README.md, NOTICE.txt and the wallpapers folder. Setup fetches the dependencies specified in [setup/online.h](setup/online.h). You can also place the three original archives next to the installer to use them offline. The same hash checks apply.

~~~powershell
.\setup\build.ps1 -Online -Payload .\out\payload -BuildDir .\out\setup
~~~

The output is `out\setup\PlayerQV-Setup-x64.exe`. Setup installs for the current user under `%LOCALAPPDATA%\Programs\PlayerQV`. Desktop and Start menu shortcuts are independent options. Run `Uninstall.exe` from that folder to remove the application.

## Project layout

[main.blood](main.blood) handles layout, input, playback state, settings and the queue. [platform.cpp](platform.cpp) connects Blood to Win32. [media.h](media.h), [audio.h](audio.h) and [tools.h](tools.h) handle DirectShow playback, audio processing, subtitles and export. The [setup](setup) directory contains the native installer. [checks.cpp](checks.cpp) exercises release parsing, preferences, timing and wallpaper rotation.

The seek and speed controls draw on interaction patterns documented in [Open UI](https://github.com/21ar/open-ui). The artwork and interface were created for PlayerQV.

## Compatibility

Local tests covered H.264/AAC, HEVC/AC-3, VP9/Opus, AV1, MP3, FLAC, WAV and Ogg/Vorbis. Results depend on the filters and hardware. The audio tests used silence. Network streams, HDR and high-resolution GPU decoding have not been verified. External subtitles do not appear in exported frames or GIFs.
