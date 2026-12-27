# AnalogClock
Analog Clock using OpenGL and FreeGlut for Windows and Linux


I've always been fascinated by analog clocks and found one that I liked very much at: https://github.com/yagudaev/analog-clock
The code there hasn't been maintained in 1.5 decades and it had two major problems and another minor problem.  Firstly, it had a memory leak and would cause ~300KB of system memory to be allocated every second causing a total system crash if you left the clock running for several hours.  Second, it spiked CPU utilization at 100%.  And lastly, when resizing the clock's window, the clock wouldn't resize/rescale with the window.  I've fixed these problems and provided versions for Windows using MSYS2 and Linux.

![The clock, with moonrise and moonset in its title bar](docs/clock.png)

## The dial

The clock has the dial, hands and moon disc of the Urban Jürgensen Perpetual Calendar watch face for WatchMaker. Baris Kazak captured the images and wrote the WatchMaker code; Stephen Ferrell added its real moon phase and its magnification. Everything on it follows the computer's local date and time:

- **Hours and minutes** in the middle.
- **Small seconds**: the blue hand of the lower dial.
- **Date**: the golden hand of the lower dial, from 1 to 31. It knows how long each month is, leap years included.
- **Day of the week** in the left window, and **month** in the right one.
- **Moon phase** at the top. The moon is in the middle of the opening at full moon and behind the clouds at new moon. It is worked out from the positions of the Moon and the Sun, and is right to within a few minutes.

## Moonrise and moonset

The title bar says when the Moon next rises and sets where you are, to the minute, for a level horizon. The day is given if it is not today.

The clock finds its location by itself. It asks Windows' location service, which uses a GPS receiver if there is one; on Linux it asks gpsd, the usual program for GPS receivers. If those have no answer, it looks up roughly where your internet address is at [ipinfo.io](https://ipinfo.io), which is near enough to be right within a few minutes in most places. Nothing else is sent anywhere.

To give the location yourself, press L, type the latitude and longitude in the title bar, such as `55.68, 12.57` or `55.68 N 12.57 E`, and press Enter. The clock remembers it, and does not look it up any more. Press A to have it found automatically again. Both are in the menu of the right mouse button too.

## Using it

- Resize the window as you like: the pictures are fitted again to every size, so they stay sharp.
- Click the clock to take the window's border away and leave only the round clock, and click it again to bring the border back. Without the border, drag the clock to move it.
- Press Esc to quit.
- To see what the clock shows at another time, start it with one: `AnalogClock --time "2028-02-29 23:59:50"`
- To see moonrise and moonset somewhere else: `AnalogClock --location "51.51, -0.13"`

## Building it

See the README in the [Windows](Windows/README.txt) and [Linux](Linux/README.txt) folders. `make test` in either one checks the calendar, the hands, the moon phase, and moonrise and moonset against known dates.

The pictures were made from the watch face's own by [tools/make_graphics.py](tools/make_graphics.py).
