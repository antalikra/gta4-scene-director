# Writing a scene

A scene is a text file in `SceneDirector\scenes`. One line, one thing. Everything after `#` is a comment. When a line is wrong,
the plugin does not guess: it shows the file, the line number and what is wrong, on the screen and in `SceneDirector.log`.
You can change a scene while the game is running and press F9 again.

The whole format is on this page, so you can also give the page to a chatbot and ask it for a scene.

## Where things are

The stage is a point on a road. Every place is written as metres from that point:

`forward,right` or `forward,right,up`

- **forward**: along the road (negative = back)
- **right**: across the road (negative = left). A lane is about 5 m wide
- **up**: above the road. A standing person's head is at 1.7, a car's roof at 1.4

Without a `stage` line the plugin takes the nearest open, straight road around the player (30 to 180 m away) and writes its
place into the log as a ready line. Copy that line into the scene to film at the same place every time:

```
stage -512.3 140.9 9.8 90
```

The four numbers are the game's x, y, z and the direction of the road in degrees.

## The scene line

```
scene length=9 weather=sunny time=17:00 preroll=1.2 traffic=0 people=0
```

| Option | Meaning | Default |
|---|---|---|
| `length` | seconds of finished video (0.5 to 120), must be there | |
| `weather` | `extrasunny` `sunny` `windy` `cloudy` `rain` `drizzle` `fog` `storm` | `sunny` |
| `time` | the time of day | `15:00` |
| `preroll` | seconds that pass before filming starts: cars settle, traffic fills the street | `1.2` |
| `traffic`, `people` | how full the street is with the game's own cars and people: 0 none, 1 normal, 2 double | `0` |

With traffic, use a `preroll` of 10 or more, or the street is still empty.

## Cars and people

```
car red at=-36,0 heading=0 model=sultan colour=27 driver=yes ejects=yes
ped bob at=2,3.5 heading=90 model=m_y_business_01
```

- The name (`red`, `bob`) is yours. The rest of the scene uses it.
- `heading`: degrees from the direction of the road. 0 looks forward, 180 back, 90 left.
- `model`: a model name of the game. Cars: `admiral` `sultan` `banshee` `infernus` `taxi` `willard` `primo` `feltzer` `esperanto` `merit` …
- `colour`: a number of the game's car colour list. Without it the game picks one.
- `driver`: `yes`, `no`, or a person's model name. The driver has a name too: `red.driver`.
- `ejects=yes`: the driver flies out through the windscreen when a `drive` ends in a crash.

## Actions

A line that begins with a number happens at that second of the **video**:

| Line | What happens |
|---|---|
| `0 drive red 30` | The car goes forward at 30 m/s (108 km/h). It is pushed until another car of the scene is 10 m away, then only physics works. `gap=6` changes the distance, `for=2` ends the push after 2 seconds |
| `3 release red` | Stops pushing the car |
| `0 wander red speed=14` | The driver drives through the city by himself |
| `0 lights red` | Headlights on |
| `1 door red 0` | Opens a door: 0 is the driver's |
| `2 explode red` | The car blows up |
| `1 push bob force=2,0 height=0.3` | Physics takes the body over and pushes it: `forward,right`, at this height from its middle. 2 is a shove, 6 throws |
| `1 ragdoll bob` | The body just falls |
| `0 walk bob to=6,2` / `run` | Goes there |
| `2 flee ann from=bob` | Runs away from a person |
| `0 stand bob` / `0 wander bob` | Stands still / walks around by himself |
| `2 explosion at=5,0,0.3 size=4` | An explosion at a point |
| `3 shoot from=-5,1.5,0.8 to=0,0,0.8 damage=50` | One bullet from point to point |
| `1 slow 0.125` | Slow motion: 0.125 is 8 times slower, 1 is real speed. It changes smoothly. The game really computes the frames in between |
| `3 weather rain`, `3 time 21:00` | Changes the weather or the hour |

Remember that seconds are seconds of the video. In 8 times slow motion one second of video is 1/8 second in the game.

Nine `explode` lines are the limit: ten exploding cars in a row unlock the Steam achievement "Chain Reaction".

## The camera

```
camera 0  eye=-9,7.5,1.7       look=@red         fov=55
camera 3  eye=@red:-6,2,1.5    look=3,0,1        fov=45
```

The camera flies smoothly through all `camera` lines. One line is a still camera, two or more are a flight.

- `eye`: where the camera is, `look`: the point it looks at, `fov`: the angle in degrees (55 wide, 25 close).
- `@red` instead of a point: the car or person itself. The camera follows it wherever it goes.
- `@red:-6,2,1.5`: a point 6 m behind it, 2 m to the right, 1.5 m above. The directions are those of the road.

## When a take looks wrong

- **The car jumps or sinks at the start**: the road is not flat there. Go to another street or set another `stage`.
- **Somebody else's car is in the picture**: `traffic=0`, and a longer `preroll`.
- **The crash is weak**: the cars must have at least 25 m each to get to speed, and nothing between them.
- **The same scene differs a little each time**: that is the game's physics. Film it a few times and keep the best.
