# SceneDirector for GTA IV

A free plugin that films short scenes inside GTA IV for you. You write in a text file which cars and people you want, what
happens and where the camera flies. You press F9. The plugin plays the scene in the game and saves a smooth 60 fps video.

![Two drivers in the air after a crash, their skeletons drawn from the saved positions](docs/crash.jpg)

*Two drivers in the air after a crash, filmed eight times slower. The yellow skeletons are drawn from the positions the plugin saved.*

## What is it for

- **Videos.** Crashes, chases, explosions and camera flights, set up exactly the way you want, without driving and recording by hand.
- **Slow motion.** The game computes every frame in between, nothing is stretched or blended.
- **Graphics on top of the picture.** The plugin also saves where every car and every person was in each frame, so you can draw
  arrows, labels or skeletons that stay exactly on them (as in the picture above). You need this only if you want such graphics.

It does not add missions, cars or anything else to normal play. It only films.

## What a scene looks like

This is the crash from the picture. Two cars drive at each other, the drivers fly out, the camera follows one of them:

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

After F9 you find two files in the folder `plugins\SceneDirector\out`:

- `crash.mp4`: the video, an even 60 fps even if your PC draws the game at 15.
- `crash.track.txt`: the positions, for every frame the camera, every car (place, rotation, speed) and every person (place and 16 bones), in metres.

You do not have to write anything to try it: six ready scenes are included.

## What you need

Three things. The last two are free:

1. **GTA IV: The Complete Edition, version 1.2.0.59.** That is the current Steam version. To check yours: right click on `GTAIV.exe` →
   Properties → Details. The plugin works with this version only, because it looks for certain places in the game's code and they are
   different in every version. In any other version it does nothing and writes that into its log.
2. **An ASI loader.** The game cannot load plugins by itself, this small file does it: [Ultimate ASI Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader).
   If you use [FusionFix](https://github.com/ThirteenAG/GTAIV.EFLC.FusionFix), you have one already.
3. **[ffmpeg](https://ffmpeg.org/download.html).** The program that turns the frames into a video file.

## Install

1. Download `SceneDirector.zip` from [Releases](../../releases/latest).
2. Open the folder of the game, the one with `GTAIV.exe` (Steam: right click on the game → Manage → Browse local files, then `GTAIV`).
3. Unpack the zip into the `plugins` folder there. Create the folder if there is none. It should look like this:

   ```
   GTAIV.exe
   dinput8.dll                     the ASI loader
   plugins\SceneDirector.asi
   plugins\SceneDirector.ini
   plugins\SceneDirector\scenes\crash.txt …
   ```
4. Tell the plugin where ffmpeg is: open `SceneDirector.ini` in Notepad and write the full path, for example `ffmpeg = C:\ffmpeg\bin\ffmpeg.exe`.

To remove the plugin, delete these files. It changes nothing else in the game's folder.

## Your first video

1. Start the game, load a save and stand on foot near an open, straight road.
2. Press **F9** and wait. The plugin hides you and the HUD and films three of the ready scenes: `orbit`, `push` and `crash`.
   The game may look slow while it films. That is normal: the finished video is smooth.
3. When the screen says the scenes are ready, open `plugins\SceneDirector\out`. You stand where you stood before. **F10** stops at any time.

## Your own scene

1. Copy one of the files in `plugins\SceneDirector\scenes`, for example `crash.txt`, and call it `my.txt`.
2. Change something: another `model`, another speed, another camera. Everything you can write is on one page: **[SCENES.md](SCENES.md)**.
   You can also give that page to a chatbot and describe the scene in your own words, it is written so that this works.
3. Write `scenes = my` in `SceneDirector.ini` and press F9. If a line is wrong, the screen shows which one and why.

Once the scene is in the list, you can edit its file and press F9 again without restarting the game.

For programmers: `python read_track.py crash.track.txt` reads the positions and shows how to turn a bone into a pixel of the video.

## If something does not work

| What you see | What to do |
|---|---|
| F9 does nothing and there is no `SceneDirector.log` | The ASI loader is missing, or the files are not in `plugins` |
| F9 does nothing and the log says "This is not GTA IV Complete Edition 1.2.0.59" | Another version of the game: the plugin cannot work there |
| "ffmpeg was not found" | Write the full path of `ffmpeg.exe` into `SceneDirector.ini` |
| "no open straight road within 180 m" | Go to another street and press F9 again |
| Something else | Open an [issue](../../issues) with `SceneDirector.log` and your scene file |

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
