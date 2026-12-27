/*
 * main.cpp
 *
 * An analog clock with a perpetual calendar: day, date, month and moon phase.
 *
 *  Created on: 2010-12-26
 *      Author: Michael Yagudaev
 *      Copyright: yagudaev.com
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License Version 3 as
 * published by the Free Software Foundation;
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 675 Mass Ave, Cambridge, MA 02139, USA.
 *
 */

#include <GL/glut.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <string>
#include "Complications.h"
#include "Location.h"
#include "MoonTimes.h"
#include "Platform.h"
#include "Sprite.h"

#define ESCAPE_KEY 27

// The dial is designed on this many units across, and drawn at whatever size
// fits the window. A little more than the bezel, which is 586 units.
static const double DIAL_UNITS = 592.0;

static const int INITIAL_WINDOW_SIZE = 640;     // on a screen set to 100%

static const int FRAME_MS = 16;             // while the seconds hand is moving
static const int RESIZE_SETTLED_MS = 120;   // how long after the last change of size

// The outer edge of the bezel
static const double CLOCK_RADIUS = 293.0;
static const double CLOCK_CENTER_Y = 2.0;   // (down)

static bool bordered = true;                // no border: the window is as round as the clock
static int window;                          // (its number: the menu is a window too)
static int windowWidth, windowHeight;
static int resizes = 0;                     // how many times the size has changed
static long long clockOffsetMs = 0;         // from the computer's clock (--time)

// ---------------------------------------------------------------------------
// The parts of the clock, from the bottom up. Places, sizes, tints and
// opacities are the original watch face's own (its x and y are from the
// center of the dial, y down; its sizes are those of the untrimmed pictures,
// see tools/make_graphics.py). Every hand's picture has its pivot at its
// center. Each shadow lies a little to the lower right of its hand.
// ---------------------------------------------------------------------------
enum Part
{
	DAY, MONTH, DIAL_SHADOW, MOON_DISC, MOON_SHADOW, DIAL,
	SECOND_HAND_SHADOW, SECOND_HAND, DATE_HAND_SHADOW, DATE_HAND,
	HOUR_HAND_SHADOW, HOUR_HAND, MINUTE_HAND_SHADOW, MINUTE_HAND,
	BEZEL, PARTS
};

struct Layer
{
	const char *file;
	double x, y;
	double width, height;
	int frames;
	bool turns;
	unsigned tint;
	double opacity;
};

static const Layer LAYERS[PARTS] =
{
	{ "days.bmp",               -162,  -24,  56,       22,       7, false, 0xffffff, 1.00 },
	{ "months.bmp",              165,  -24,  56,       22,      12, false, 0xffffff, 1.00 },
	{ "dial_shadow.bmp",           5,    5, 530,      522,       1, false, 0xefeeed, 0.75 },
	{ "moon_disc.bmp",             0, -126, 151,      151,       1, true,  0xffffff, 1.00 },
	{ "moon_shadow.bmp",           0,  -26, 197.579,  401.953,   1, false, 0xefeeed, 0.75 },
	{ "dial.bmp",                  0,    0, 530,      522,       1, false, 0xffffff, 1.00 },
	{ "second_hand_shadow.bmp",    4,  109,  34.688,  150.312,   1, true,  0xffffff, 0.80 },
	{ "second_hand.bmp",           0,  107,  24.570,  141.641,   1, true,  0xcfcfcf, 1.00 },
	{ "date_hand_shadow.bmp",      5,  110,  37.969,  182.812,   1, true,  0xffffff, 0.80 },
	{ "date_hand.bmp",             0,  107,  28.125,  174.375,   1, true,  0xffffff, 1.00 },
	{ "hour_hand_shadow.bmp",      7,    5,  75.533,  381.787,   1, true,  0xffffff, 0.80 },
	{ "hour_hand.bmp",             0,    0,  65.920,  373.547,   1, true,  0xffffff, 1.00 },
	{ "minute_hand_shadow.bmp",    7,    5,  42.667,  461.333,   1, true,  0xffffff, 0.80 },
	{ "minute_hand.bmp",           0,    0,  33.333,  452.000,   1, true,  0xffffff, 1.00 },
	{ "bezel.bmp",                 0,    2, 586,      586,       1, false, 0x9d6c06, 1.00 },
};

static Sprite *sprites[PARTS];

/** The largest square that fits the window; even, so that the dial's center
 *  is always between two pixels. */
static int dialPixels()
{
	return std::max(2, std::min(windowWidth, windowHeight) & ~1);
}

static void prepareSprites()
{
	for (int i = 0; i < PARTS; i++)
		sprites[i]->prepare(dialPixels() / DIAL_UNITS);
}

/** What is behind the dial, seen in the day and month windows. */
static void drawBackplate()
{
	static const int CORNERS = 180;
	static const double RADIUS = 280.0;
	glColor3ub(0xd2, 0xd2, 0xd2);
	glBegin(GL_TRIANGLE_FAN);
	for (int i = 0; i < CORNERS; i++)
	{
		const double turn = i * 2 * 3.14159265358979323846 / CORNERS;
		glVertex2d(RADIUS * cos(turn), RADIUS * sin(turn));
	}
	glEnd();
}

static long long shownTime();

// ---------------------------------------------------------------------------
// The title bar: when the Moon next rises and sets. It is also where a
// location is typed in, after the L key.
// ---------------------------------------------------------------------------
static bool typing = false;
static bool typedWrong = false;
static std::string typed;

/** "8:14 PM", with the day before it if that is not today. */
static std::string clockTime(double seconds, time_t now)
{
	static const bool twelveHours = twelveHourClock();
	static const char *const DAYS[] = { "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat" };
	const time_t at = (time_t) (floor(seconds / 60 + 0.5) * 60);    // (to the nearest minute)
	const int today = localtime(&now)->tm_yday;
	const tm t = *localtime(&at);
	char text[32];
	if (twelveHours)
		snprintf(text, sizeof text, "%d:%02d %s", (t.tm_hour + 11) % 12 + 1, t.tm_min, t.tm_hour < 12 ? "AM" : "PM");
	else
		snprintf(text, sizeof text, "%d:%02d", t.tm_hour, t.tm_min);
	return t.tm_yday == today ? text : std::string(DAYS[t.tm_wday]) + " " + text;
}

static std::string titleText()
{
	const Location place = currentLocation();
	if (typing)
		return (typedWrong ? "Not a location, try again: " : "Latitude, longitude (then Enter): ") + typed + "_";
	if (!place.known)
		return "Analog Clock - press L to enter your location";

	const time_t now = (time_t) (shownTime() / 1000);
	const MoonTimes moon = nextMoonTimes((double) now, place.latitude, place.longitude);
	const std::string rise = "Moonrise " + clockTime(moon.rise, now), set = "Moonset " + clockTime(moon.set, now);
	std::string text;
	if (moon.rise == 0 && moon.set == 0)
		text = moon.up ? "The Moon does not set" : "The Moon does not rise";
	else if (moon.rise == 0)
		text = set;
	else if (moon.set == 0)
		text = rise;
	else
		text = moon.rise < moon.set ? rise + ", " + set : set + ", " + rise;
	return text + " - Analog Clock";
}

/** Puts the title right if the minute, the location or what is typed changed. */
static void updateTitle()
{
	static std::string shown, reason;
	const Location place = currentLocation();
	const std::string now = std::to_string(shownTime() / 60000) + (place.known ? locationText(place) : "")
			+ (typing ? "typing" : "") + (typedWrong ? "wrong" : "") + typed;
	if (now == reason)
		return;
	reason = now;
	const std::string title = titleText();
	if (title != shown)
		glutSetWindowTitle(title.c_str());
	shown = title;
}

/** Milliseconds since 1970, on the clock that is shown. */
static long long shownTime()
{
	using namespace std::chrono;
	return duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count() + clockOffsetMs;
}

static void display()
{
	const long long now = shownTime();
	const time_t seconds = (time_t) (now / 1000);
	const Complications c = complicationsAt(*localtime(&seconds), (int) (now % 1000), seconds);

	sprites[DAY]->setFrame(c.day);
	sprites[MONTH]->setFrame(c.month);
	sprites[MOON_DISC]->setAngle(c.moonDisc);
	sprites[SECOND_HAND_SHADOW]->setAngle(c.secondHand);
	sprites[SECOND_HAND]->setAngle(c.secondHand);
	sprites[DATE_HAND_SHADOW]->setAngle(c.dateHand);
	sprites[DATE_HAND]->setAngle(c.dateHand);
	sprites[HOUR_HAND_SHADOW]->setAngle(c.hourHand);
	sprites[HOUR_HAND]->setAngle(c.hourHand);
	sprites[MINUTE_HAND_SHADOW]->setAngle(c.minuteHand);
	sprites[MINUTE_HAND]->setAngle(c.minuteHand);

	if (bordered)
		glClearColor(1.0, 1.0, 1.0, 1.0);
	else
		glClearColor(0.0, 0.0, 0.0, 0.0);
	glClear(GL_COLOR_BUFFER_BIT);
	drawBackplate();
	for (int i = 0; i < PARTS; i++)
		sprites[i]->draw();
	glutSwapBuffers();
}

/** The window has had the same size for a moment: fit the pictures to it.
 *  (Until then the ones for the old size are stretched.) */
static void resizeSettled(int resize)
{
	glutSetWindow(window);
	if (resize == resizes)
	{
		prepareSprites();
		glutPostRedisplay();
	}
}

/** Gives the window its shape: that of the clock, when it has no border. */
static void shapeWindow()
{
	const double scale = dialPixels() / DIAL_UNITS;
	if (bordered)
		setRectangular();
	else
		setRound((windowWidth - dialPixels()) / 2 + dialPixels() / 2.0,
				windowHeight - (windowHeight - dialPixels()) / 2 - dialPixels() / 2.0 + CLOCK_CENTER_Y * scale,
				CLOCK_RADIUS * scale);
}

static void reshape(int w, int h)
{
	if (w <= 0 || h <= 0)
		return;     // (minimized)

	windowWidth = w;
	windowHeight = h;

	// The clock takes the largest square that fits, in the middle of the
	// window, so it is never stretched into an oval.
	const int size = dialPixels();
	glViewport((w - size) / 2, (h - size) / 2, size, size);
	glMatrixMode(GL_PROJECTION);
	glLoadIdentity();
	glOrtho(-DIAL_UNITS / 2, DIAL_UNITS / 2, -DIAL_UNITS / 2, DIAL_UNITS / 2, -1.0, 1.0);
	glMatrixMode(GL_MODELVIEW);
	glLoadIdentity();

	if (!bordered)
		shapeWindow();
	glutTimerFunc(RESIZE_SETTLED_MS, resizeSettled, ++resizes);
}

static void init()
{
	glDisable(GL_DEPTH_TEST);
	glDisable(GL_LIGHTING);
	glDisable(GL_DITHER);
	glShadeModel(GL_FLAT);

	// The pictures can be beside the program, or in the graphics folder.
	const std::string program = programFolder();
	const std::string places[] = { program, program + "graphics/", program + "../graphics/", "", "graphics/" };
	std::string folder;
	bool found = false;
	for (const std::string &place : places)
		if (!found)
			if (FILE *file = fopen((place + LAYERS[DIAL].file).c_str(), "rb"))
			{
				fclose(file);
				folder = place;
				found = true;
			}

	for (int i = 0; i < PARTS; i++)
	{
		const Layer &layer = LAYERS[i];
		sprites[i] = new Sprite(folder + layer.file, layer.width, layer.height, layer.frames);
		if (!sprites[i]->isLoaded())
		{
			showError(std::string("The clock cannot read its picture ") + layer.file
					+ ".\nThe .bmp files have to be in the same folder as the program.");
			exit(1);
		}
		sprites[i]->setPosition(layer.x, -layer.y);
		sprites[i]->setTurns(layer.turns);
		sprites[i]->setTint((layer.tint >> 16) / 255.0, (layer.tint >> 8 & 255) / 255.0, (layer.tint & 255) / 255.0);
		sprites[i]->setOpacity(layer.opacity);
	}
	prepareSprites();
}

/**
 * Draws the clock again and says when to do so next. The program sleeps in
 * between, so the clock takes next to no processor time: it only draws often
 * for the short while in which the seconds hand moves to the next second.
 */
static void clockAnimation(int)
{
	glutSetWindow(window);
	glutPostRedisplay();
	updateTitle();
	const int millisecond = (int) (shownTime() % 1000);
	int wait = FRAME_MS;
	if (!secondHandMoving(millisecond))
		while (wait + millisecond < 1000 && !secondHandMoving(millisecond + wait))
			wait++;
	glutTimerFunc(wait, clockAnimation, 0);
}

static void switchBorder()
{
	bordered = !bordered;
	if (bordered)
		shapeWindow();
	display();          // (first, so that no white shows for a moment)
	setBorder(bordered);
	if (!bordered)
		shapeWindow();
}

static void typeLocation()
{
	if (!bordered)
		switchBorder();     // (it is typed in the title bar)
	typing = true;
	typedWrong = false;
	typed = "";
	updateTitle();
}

static void keyboard(unsigned char key, int, int)
{
	static const unsigned char ENTER = 13, BACKSPACE = 8, DELETE_KEY = 127;
	if (typing)
	{
		Location place;
		if (key == ESCAPE_KEY || (key == ENTER && typed.empty()))
			typing = false;
		else if (key == ENTER && readLocation(typed, place))
		{
			setLocation(place);
			typing = false;
		}
		else if (key == ENTER)
			typedWrong = true;
		else if ((key == BACKSPACE || key == DELETE_KEY) && !typed.empty())
			typed.erase(typed.size() - 1);
		else if (key >= ' ' && key < 127 && typed.size() < 40)
			typed += (char) key;
		if (!typing)
			typed = "";
		if (key != ENTER)
			typedWrong = false;
		updateTitle();
	}
	else if (key == 'l' || key == 'L')
		typeLocation();
	else if (key == 'a' || key == 'A')
		setLocationAutomatic();
	else if (key == ESCAPE_KEY)
	{
		for (int i = 0; i < PARTS; i++)
			delete sprites[i];
		exit(0);
	}
}

/** The menu of the right mouse button does what the keys do. */
static const char MENU_KEYS[] = { 'L', 'A' };

#ifdef _WIN32
static void showMenu()
{
	static const char *const ITEMS[] = { "&Enter location...\tL", "&Find location automatically\tA" };
	const int chosen = chooseFromMenu(ITEMS, 2, display);
	if (chosen >= 0)
		keyboard(MENU_KEYS[chosen], 0, 0);
}
#else
static void menu(int chosen)
{
	glutSetWindow(window);
	keyboard(MENU_KEYS[chosen], 0, 0);
}
#endif

// A click on the clock takes the window's border away, and the next one puts
// it back. Without a border there is no title bar to move the window by, so
// then it can be dragged by the clock itself.
static const int DRAG_PIXELS = 5;           // moving less than this is still a click

static bool pressed = false, dragging = false;
static int pressX, pressY;                  // where the mouse button went down, on the screen
static int startX, startY;                  // where the window was then

static void mouse(int button, int state, int x, int y)
{
#ifdef _WIN32
	if (button == GLUT_RIGHT_BUTTON && state == GLUT_UP)
		showMenu();
#endif
	if (button != GLUT_LEFT_BUTTON)
		return;
	if (state == GLUT_DOWN)
	{
		const double units = DIAL_UNITS / dialPixels();
		pressed = hypot((x - windowWidth / 2.0) * units, (y - windowHeight / 2.0) * units) <= CLOCK_RADIUS;
		dragging = false;
		mousePosition(pressX, pressY);
		windowPosition(startX, startY);
	}
	else if (pressed)
	{
		pressed = false;
		if (!dragging)
			switchBorder();
	}
}

static void motion(int, int)
{
	if (!pressed)
		return;
	int x, y;
	mousePosition(x, y);
	if (abs(x - pressX) >= DRAG_PIXELS || abs(y - pressY) >= DRAG_PIXELS)
		dragging = true;
	if (dragging && !bordered && !isMaximized())
		moveWindow(startX + x - pressX, startY + y - pressY);
}

/**
 * --time "2028-02-29 23:59:50" starts the clock at that local date and time
 * instead of the computer's, to see what it does then.
 * --location "55.68, 12.57" gives moonrise and moonset for that place, until
 * the clock is closed.
 */
static bool readOptions(int argc, char *argv[])
{
	for (int i = 1; i < argc; i++)
	{
		Location place;
		if (std::string(argv[i]) == "--location" && i + 1 < argc && readLocation(argv[i + 1], place))
		{
			setLocationForNow(place);
			i++;
			continue;
		}
		tm t = tm();
		int rest = 0;
		if (std::string(argv[i]) != "--time" || i + 1 == argc
				|| sscanf(argv[++i], "%d-%d-%d%*1[ T]%d:%d:%d%n", &t.tm_year, &t.tm_mon, &t.tm_mday,
						&t.tm_hour, &t.tm_min, &t.tm_sec, &rest) != 6
				|| argv[i][rest] != '\0')
			return false;
		const tm asked = t;
		t.tm_year -= 1900;
		t.tm_mon -= 1;
		t.tm_isdst = -1;
		const time_t start = mktime(&t);
		if (start == (time_t) -1 || t.tm_mday != asked.tm_mday || t.tm_mon + 1 != asked.tm_mon)
			return false;       // (there is no such date)
		clockOffsetMs = 0;
		clockOffsetMs = start * 1000LL - shownTime();
	}
	return true;
}

int main(int argc, char *argv[])
{
	preparePlatform();
	glutInit(&argc, argv);
	if (!readOptions(argc, argv))
	{
		showError("Usage: AnalogClock [--time \"YYYY-MM-DD hh:mm:ss\"] [--location \"latitude, longitude\"]");
		return 1;
	}

	int size = (int) (INITIAL_WINDOW_SIZE * screenScale());
	const int screenHeight = glutGet(GLUT_SCREEN_HEIGHT);
	if (screenHeight > 0)
		size = std::min(size, screenHeight * 8 / 10);
	windowWidth = windowHeight = size;

	glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGBA | GLUT_ALPHA);
	glutInitWindowSize(windowWidth, windowHeight);
	glutInitWindowPosition(100, 100);
	window = glutCreateWindow("Analog Clock");
	init();
	glutDisplayFunc(display);
	glutReshapeFunc(reshape);
	glutKeyboardFunc(keyboard);
	glutMouseFunc(mouse);
	glutMotionFunc(motion);
#ifndef _WIN32
	glutCreateMenu(menu);
	glutAddMenuEntry("Enter location...    L", 0);
	glutAddMenuEntry("Find location automatically    A", 1);
	glutAttachMenu(GLUT_RIGHT_BUTTON);
#endif
	startLocation();
	clockAnimation(0);
	glutMainLoop();

	return 0;
}
