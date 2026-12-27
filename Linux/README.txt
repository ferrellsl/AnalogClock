Install freeglut and the X11 headers on your system first. On Debian and Ubuntu:
sudo apt install g++ make freeglut3-dev libx11-dev libxext-dev

Execute the MAKE command and if the build was successful run:
./Debug/AnalogClock

This should open up the clock. Its pictures are read from the graphics folder.

To check the calendar, the hands and the moon against known dates: make test

For the location by internet address, curl or wget has to be there; for a GPS receiver, gpsd.
