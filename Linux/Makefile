CXX = g++
CXXFLAGS = -O2 -Wall -Wextra -std=c++11 -pthread
EXECUTABLE = AnalogClock
OUTDIR = Debug
LDFLAGS = -lglut -lGLU -lGL -lX11 -lXext -pthread

SOURCES = main.cpp Sprite.cpp ImageLoader.cpp Complications.cpp Platform.cpp MoonTimes.cpp Location.cpp
OBJECTS = $(addprefix $(OUTDIR)/, $(SOURCES:.cpp=.o))

all: $(OUTDIR)/$(EXECUTABLE)
	@echo built $(EXECUTABLE) successfully!

$(OUTDIR)/$(EXECUTABLE): $(OBJECTS)
	$(CXX) $(OBJECTS) -o $@ $(LDFLAGS)

$(OUTDIR)/%.o: src/%.cpp $(wildcard src/*.h)
	$(CXX) $(CXXFLAGS) -c $< -o $@

# Checks the calendar, the hands and the moon against known dates
test: ../tests/test_complications.cpp $(wildcard src/Complications.*) $(wildcard src/MoonTimes.*)
	$(CXX) $(CXXFLAGS) -Isrc ../tests/test_complications.cpp src/Complications.cpp src/MoonTimes.cpp -o $(OUTDIR)/test_complications
	./$(OUTDIR)/test_complications

clean:
	rm -f $(OUTDIR)/*.o $(OUTDIR)/$(EXECUTABLE) $(OUTDIR)/test_complications

.PHONY: all test clean
