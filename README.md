# SceneDirector for GTA IV

A plugin that sets up any scene you like inside GTA IV, films it perfectly smoothly, and saves where every car and every bone
was, frame by frame.

![Two drivers in the air after a crash, their skeletons drawn from the saved positions](docs/crash.jpg)

*Two drivers in the air after a crash, filmed eight times slower. The yellow skeletons are drawn from the positions the plugin saved.*

You write a scene as a short text file:

```
scene length=6.6 weather=sunny time=17:00

car red  at=-20,0              model=sultan  ejects=yes
car blue at=20,0.8 heading=180 model=admiral ejects=yes

0    drive red 30
0    drive blue 30
0.42 slow 0.125

camera 0   eye=1,9,1.6   look=0,0.4,1.0    fov=60
camera 3.2 eye=5,8.5,2   look=@red.driver  fov=50
camera 6.6 eye=14,8,2.6  look=@red.driver  fov=45
```

Press F9 in the game. You get:

- `crash.mp4`: an even 60 fps video, even if your PC draws the game at 15 fps. Slow motion is real: the game computes every frame in between.
- `crash.track.txt`: for every frame the camera, every car (place, rotation, speed) and every person (place and 16 bones) in the game's metres. With it you can draw arrows, skeletons or labels that sit exactly on the picture.

## What you need

- **GTA IV: The Complete Edition, version 1.2.0.59** (the current Steam version). In any other version the plugin finds out at the start, writes that into its log and does nothing.
- **An ASI loader**, the usual way to load plugins into GTA IV: [Ultimate ASI Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader). If you have [FusionFix](https://github.com/ThirteenAG/GTAIV.EFLC.FusionFix), you have it already.
- **[ffmpeg](https://ffmpeg.org/download.html)** for the video. Without it set `video = 0` and you still get the positions.

## Install

1. Download `SceneDirector.zip` from [Releases](../../releases/latest).
2. Open the folder of the game, the one with `GTAIV.exe` (Steam: right click on the game → Manage → Browse local files, then `GTAIV`).
3. Unpack the zip into its `plugins` folder. Create the folder if there is none. It should look like this:

   ```
   GTAIV.exe
   dinput8.dll                     the ASI loader
   plugins\SceneDirector.asi
   plugins\SceneDirector.ini
   plugins\SceneDirector\scenes\crash.txt …
   ```
4. Open `SceneDirector.ini` and write the path of your `ffmpeg.exe`: `ffmpeg = C:\ffmpeg\bin\ffmpeg.exe`.

To remove the plugin, delete these files. It changes nothing else in the game's folder.

## Use

1. Start the game, load a save, stand on foot near an open, straight road.
2. Press **F9**. The plugin hides you and the HUD, plays all scenes named in `SceneDirector.ini` and films them. The game looks slow while it films. That is fine, the video is not.
3. When it says so on the screen, the files are in `plugins\SceneDirector\out`. You stand where you stood before. **F10** stops at any time.

Write your own scenes: **[SCENES.md](SCENES.md)**. There are six examples in the folder `scenes`: `orbit`, `push`, `crash`, `follow`, `weather`, `explosion`.

Read the positions: `python read_track.py crash.track.txt`. The script also shows how to turn a bone into a pixel of the video.

## Is it safe?

You should not trust a file from a stranger just because he says so. Here is what you can check yourself:

- **The zip is built by GitHub, not on my PC.** The [workflow](.github/workflows/build.yml) compiles the source you see here, and GitHub signs a statement about it. To check that your file really came from this source: `gh attestation verify SceneDirector.zip --repo antalikra/gta4-scene-director` (with the [GitHub CLI](https://cli.github.com)).
- **VirusTotal**: the link to the report is in the notes of every release. Its page shows the SHA-256 of the file. Compare it with yours: `Get-FileHash SceneDirector.zip` in PowerShell. Better still, upload your copy yourself.
- **Or build it yourself**, see below. The source is under 900 short lines.

What the plugin does on your PC:

- It lives inside the game's process and works only in single player. It has no network code at all.
- It writes only into its own folder: the log, the videos, the positions. The only program it starts is the ffmpeg you name.
- It does not save the game and does not touch your saves. A copy of your saves is still a good idea with any mod (`Documents\Rockstar Games\GTA IV\Profiles`).
- It changes four calls and one number of the game **in memory**, never in the files.

Plugins like this one hook into another program, and a few antivirus engines dislike that by itself. One or two exotic names out of seventy are normal for game mods. Many are not.

## Good to know

- The video has no sound: the game's sound runs in real time and the film does not.
- Do not use it online.
- Ten cars exploding in a row unlock the Steam achievement "Chain Reaction". The plugin allows nine per scene, but several scenes one after another add up.
- GTA IV itself sometimes crashes at the start in its own `MTLX.dll`, before any plugin is loaded. Start it again.
- Something does not work? Open an issue with `SceneDirector.log` and the scene file.

## Build it yourself

Install Visual Studio or the free [Build Tools for Visual Studio](https://visualstudio.microsoft.com/downloads/) with "Desktop development with C++", then run `build.bat`. The result is `build\SceneDirector.asi`.

| File | What is in it |
|---|---|
| `src/plugin.cpp` | the start, the keys, one scene after another, giving everything back |
| `src/scene.h` | reads the scene files |
| `src/stage.h` | plays a scene: cars, people, actions, camera |
| `src/camera.h` | camera flights |
| `src/film.h` | the fixed clock and the video |
| `src/track.h` | the positions file |
| `src/natives.h`, `src/hashes.h` | calling the game's own script functions |

To add a new action: a word in `Reader::act()` (scene.h) and what it does in `Do()` (stage.h). New natives need a new `hashes.h`: `python tools/make_hashes.py <native list> <GTAIV.exe>`.

## Licence

[MIT](LICENSE). Do what you like with it, a link back is welcome. Work of others that made this possible: [THIRD-PARTY.md](THIRD-PARTY.md).
