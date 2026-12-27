/*
 * Platform.h
 *
 * The few things that Windows and Linux do differently.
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

#ifndef PLATFORM_H_
#define PLATFORM_H_

#include <string>

/** To be called before any window is made. On Windows, asks for real pixels on
 *  screens set to more than 100%: otherwise Windows enlarges a small window,
 *  and it looks blurred. */
void preparePlatform();

/** The screen's setting for the size of things: 1.0 is 100%. */
double screenScale();

/** The folder the program is in, with a slash at the end ("" if not known). */
std::string programFolder();

/** Where the clock keeps its settings, with a slash at the end. Makes the
 *  folder if there is none; "" if that is not possible. */
std::string settingsFolder();

/** Does this computer show the time with AM and PM? */
bool twelveHourClock();

/** The place found by a GPS receiver, or by Windows' location service. Can
 *  take several seconds: not to be called while drawing. */
bool receiverLocation(double &latitude, double &longitude);

/** A page from a web site, over a secure connection; "" if that fails. Can
 *  take several seconds. */
std::string webPage(const std::string &site, const std::string &path);

/** Tells the user what is wrong. */
void showError(const std::string &message);

// These are about the clock's window, once it has been made.

/** Takes the window's title bar and border away, or puts them back. What is
 *  inside keeps its size and its place on the screen. */
void setBorder(bool border);

/** Makes the window round, so that nothing is seen (or can be clicked) outside
 *  this circle inside it, in pixels from its top left. */
void setRound(double centerX, double centerY, double radius);

/** Makes the window a plain rectangle again. */
void setRectangular();

#ifdef _WIN32
/**
 * Shows one of Windows' own menus at the mouse: unlike freeglut's, its text
 * has the size that is set for the screen. A tab in an item puts what follows
 * at the right.
 * @param whileOpen called often until the menu closes, to keep the clock going
 * @return which item was chosen, counted from 0; -1 for none
 */
int chooseFromMenu(const char *const items[], int count, void (*whileOpen)());
#endif

/** Where the mouse is, and where the window is, on the screen. */
void mousePosition(int &x, int &y);
void windowPosition(int &x, int &y);
void moveWindow(int x, int y);

/** Does the window fill the screen, so that it should not be moved? */
bool isMaximized();

#endif /* PLATFORM_H_ */
