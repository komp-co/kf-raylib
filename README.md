# kf_raylib

2D games in KFlat on [raylib](https://www.raylib.com): a window, drawing,
keyboard and mouse, textures, sound and music. Ownership does the bookkeeping:
a frame is shown when it goes out of scope, and a texture, sound or track is
freed when dropped. A game written against it needs no `unsafe`.

```kflat
import std.io.eprintln

fun main(): int32 {
    var window = when (Window.open("Starter", 960, 540)) {
        Ok(opened) => opened
        Err(problem) => {
            eprintln("${problem}")
            return 1
        }
    }

    var player = Rect.new(100, 100, 40, 40)
    while window.is_open() {
        val step = 300.0 * window.delta_time()
        if Key.Left.is_down() { player.x = player.x - step }
        if Key.Right.is_down() { player.x = player.x + step }

        val frame = window.begin_frame()
        frame.clear(Color.black())
        frame.rect(player, Color.sky_blue())
    }
    return 0
}
```

## Examples

| Example | Run it with |
|---|---|
| `examples/starter`: the program above | `komp run examples/starter` |
| `examples/ponk`: two-player Pong. W and S move the left paddle, Up and Down the right; first to 7 wins. | `komp run examples/ponk` |

## Setting up

raylib 5.5 or newer must be installed as a shared library (`libraylib.so`),
from your system's packages or built from source. The wrapper opens it when
the first window does, so a program builds without it, and `Window.open`
returns `RaylibError.NotInstalled` where it is missing.

Name it as a dependency, by path or from git:

```toml
[project]
kflat = "0.30"

[dependencies]
kf_raylib = { git = "https://github.com/komp-co/kf-raylib" }
# or, from a checkout: kf_raylib = { path = "../kf-raylib" }
```

kflat 0.30 is the oldest release it builds with.

## What it has

| Type | For |
|---|---|
| `Window` | the one window: open, frame rate, size, title, fullscreen. Closed when dropped. |
| `Frame` | one frame's drawing, from `window.begin_frame()`: shapes, text, textures, sprites. Shown when dropped. |
| `Camera` | which part of the world the window shows; `frame.set_camera` draws through it. |
| `Key`, `MouseButton`, `Mouse` | input: `is_down`, `is_pressed` (the frame it went down), `is_released`, the mouse's position and wheel. |
| `Texture` | an image loaded from a file, drawn whole or as a sprite from a sheet. |
| `Sound`, `Music` | a short effect held in memory, and a long looping track streamed from its file. |
| `Vec2`, `Rect`, `Color` | the values the rest takes: points and sizes, areas with overlap tests, colors by name or by number. |
| `Circle`, `Segment`, `Triangle` | the other shapes things collide as: a ball, a laser, a wall drawn as a line, a ramp or a ship. |
| `RaylibError` | why something could not be had: no raylib, no window, a file that would not load. |

Every coordinate is a `float32`, in pixels, with y growing downward.

A shape is drawn as itself: `frame.rect(paddle, color)`,
`frame.circle(ball, color)`, `frame.line(wall, color)` and
`frame.triangle(ship, color)` take the same `Rect`, `Circle`, `Segment` and
`Triangle` the collision tests do, so what a thing
collides as is what is drawn.

## Collisions

Every shape answers whether it meets another, without a window and without
raylib loaded:

| Test | Answers |
|---|---|
| `rect.contains(point)`, `circle.contains(point)` | whether a point is inside |
| `rect.overlaps(other)`, `circle.overlaps(other)` | whether two of a kind share any area |
| `circle.overlaps_rect(rect)`, `rect.overlaps_circle(circle)` | the same across the two, measured to the rect's nearest point |
| `circle.overlaps_segment(line)` | whether a line passes through a circle |
| `triangle.contains(point)`, `triangle.overlaps_circle(circle)`, `triangle.overlaps_segment(line)` | the same for a triangle, whose corners may come in either order |
| `rect.overlap(other)` | the area two rects share, or null |
| `line.intersection(other)` | where two lines cross, or null |
| `line.distance_to(point)`, `line.nearest_to(point)` | how far a point is from a line, and the closest point on it |

Touching is not overlapping: two shapes that only share an edge or a point do
not overlap, so a ball resting against a wall is not inside it.

`overlap` says which way two rects met. A tall, thin overlap is a hit from the
side and a wide, flat one a hit from above or below, which is how a ball knows
whether to bounce back or up:

```kotlin
when (paddle.overlap(ball.bounds())) {
    Some(hit) => if hit.width < hit.height { velocity.x = -velocity.x } else { velocity.y = -velocity.y }
    None => {}
}
```

## The rules ownership keeps

- **One window at a time.** A second `Window.open` while one is open returns
  `RaylibError.WindowAlreadyOpen`.
- **A frame borrows the window.** While a `Frame` lives the window cannot be
  changed, and the next frame cannot begin; let it go out of scope at the end
  of the loop body.
- **A texture belongs to its window.** It needs an open window to load, and
  draws nothing once that window has closed.
- **Music has to be fed.** Call `music.update()` once a frame, or it runs dry.

## Tests

`komp test` runs them. The ones that need a window open a hidden one, and pass
without checking anything on a machine with no display.
