CXX = g++
CXXFLAGS = -O2 -Wall -Wextra -std=c++11
EXECUTABLE = AnalogClock
OUTDIR = Debug
# (the compiler's own libraries go into the program: only freeglut's DLL is needed beside it)
LDFLAGS = -s -mwindows -static -l:libfreeglut.dll.a -lglu32 -lopengl32 -lgdi32 -ldwmapi -lwinhttp -luuid

SOURCES = main.cpp Sprite.cpp ImageLoader.cpp Complications.cpp Platform.cpp MoonTimes.cpp Location.cpp
OBJECTS = $(addprefix $(OUTDIR)/, $(SOURCES:.cpp=.o) app.o)
GRAPHICS = $(patsubst graphics/%, $(OUTDIR)/%, $(wildcard graphics/*.bmp))

all: $(OUTDIR)/$(EXECUTABLE).exe $(GRAPHICS)
	@echo built $(EXECUTABLE) successfully!

$(OUTDIR)/$(EXECUTABLE).exe: $(OBJECTS)
	$(CXX) $(OBJECTS) -o $@ $(LDFLAGS)

$(OUTDIR)/%.o: src/%.cpp $(wildcard src/*.h)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(OUTDIR)/app.o: app.rc graphics/clock.ico
	windres app.rc $@

$(OUTDIR)/%.bmp: graphics/%.bmp
	cp $< $@

# Checks the calendar, the hands and the moon against known dates
test: ../tests/test_complications.cpp $(wildcard src/Complications.*) $(wildcard src/MoonTimes.*)
	$(CXX) $(CXXFLAGS) -static -Isrc ../tests/test_complications.cpp src/Complications.cpp src/MoonTimes.cpp -o $(OUTDIR)/test_complications.exe
	./$(OUTDIR)/test_complications.exe

clean:
	rm -f $(OUTDIR)/*.o $(OUTDIR)/$(EXECUTABLE).exe $(OUTDIR)/test_complications.exe

.PHONY: all test clean
