/*
 * Platform.cpp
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

#include "Platform.h"
#include <cstdio>

#ifdef _WIN32

#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <dwmapi.h>

void preparePlatform()
{
	SetProcessDPIAware();
}

double screenScale()
{
	HDC screen = GetDC(NULL);
	const int dpi = GetDeviceCaps(screen, LOGPIXELSX);
	ReleaseDC(NULL, screen);
	return dpi > 96 ? dpi / 96.0 : 1.0;
}

std::string programFolder()
{
	char path[MAX_PATH];
	const DWORD length = GetModuleFileNameA(NULL, path, MAX_PATH);
	const std::string file(path, length < MAX_PATH ? length : 0);
	return file.substr(0, file.find_last_of("\\/") + 1);
}

void showError(const std::string &message)
{
	fprintf(stderr, "%s\n", message.c_str());
	MessageBoxA(NULL, message.c_str(), "Analog Clock", MB_OK | MB_ICONERROR);
}

static HWND clockWindow()
{
	return WindowFromDC(wglGetCurrentDC());
}

void setBorder(bool border)
{
	static LONG_PTR borderedStyle = 0;
	static RECT maximizedPlace;
	const LONG_PTR PARTS_OF_BORDER = WS_CAPTION | WS_THICKFRAME;

	HWND window = clockWindow();
	const LONG_PTR style = GetWindowLongPtr(window, GWL_STYLE);
	if (window == NULL || border == ((style & WS_CAPTION) == WS_CAPTION))
		return;

	RECT place;     // the inside of the window, on the screen
	GetClientRect(window, &place);
	MapWindowPoints(window, NULL, (POINT *) &place, 2);
	if (!border)
	{
		borderedStyle = style;
		GetWindowRect(window, &maximizedPlace);
		SetWindowLongPtr(window, GWL_STYLE, style & ~PARTS_OF_BORDER);
	}
	else
	{
		SetWindowLongPtr(window, GWL_STYLE, style | (borderedStyle & PARTS_OF_BORDER));
		if (IsZoomed(window))
			place = maximizedPlace;
		else
			AdjustWindowRectEx(&place, (DWORD) borderedStyle, FALSE, (DWORD) GetWindowLongPtr(window, GWL_EXSTYLE));
	}
	SetWindowPos(window, NULL, place.left, place.top, place.right - place.left, place.bottom - place.top,
			SWP_FRAMECHANGED | SWP_NOZORDER | SWP_NOACTIVATE);
}

/** Should Windows let what is behind the window show through, as far as the
 *  picture's own alpha says? (An empty "blur" region is how to ask for that.) */
static void setSeeThrough(HWND window, bool on)
{
	DWM_BLURBEHIND blur = DWM_BLURBEHIND();
	blur.dwFlags = DWM_BB_ENABLE | DWM_BB_BLURREGION;
	blur.fEnable = on;
	blur.hRgnBlur = CreateRectRgn(0, 0, -1, -1);
	DwmEnableBlurBehindWindow(window, &blur);
	DeleteObject(blur.hRgnBlur);
}

void setRound(double centerX, double centerY, double radius)
{
	// The alpha gives the clock a smooth edge. The region is a little wider:
	// it lets clicks outside the clock go to what is behind it.
	HWND window = clockWindow();
	const double r = radius + 1.5;
	setSeeThrough(window, true);
	SetWindowRgn(window, CreateEllipticRgn((int) (centerX - r), (int) (centerY - r),
			(int) (centerX + r) + 2, (int) (centerY + r) + 2), TRUE);     // (Windows keeps the region)
}

void setRectangular()
{
	HWND window = clockWindow();
	SetWindowRgn(window, NULL, TRUE);
	setSeeThrough(window, false);
}

void mousePosition(int &x, int &y)
{
	POINT at = { 0, 0 };
	GetCursorPos(&at);
	x = at.x;
	y = at.y;
}

void windowPosition(int &x, int &y)
{
	RECT place = { 0, 0, 0, 0 };
	GetWindowRect(clockWindow(), &place);
	x = place.left;
	y = place.top;
}

void moveWindow(int x, int y)
{
	SetWindowPos(clockWindow(), NULL, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}

bool isMaximized()
{
	return IsZoomed(clockWindow());
}

#else

#include <unistd.h>
#include <GL/glx.h>
#include <X11/Xatom.h>
#include <X11/Xlib.h>
#include <X11/extensions/shape.h>
#include <cmath>
#include <vector>

void preparePlatform()
{
}

double screenScale()
{
	return 1.0;
}

std::string programFolder()
{
	char path[4096];
	const ssize_t length = readlink("/proc/self/exe", path, sizeof path);
	const std::string file(path, length > 0 ? length : 0);
	return file.substr(0, file.find_last_of('/') + 1);
}

void showError(const std::string &message)
{
	fprintf(stderr, "%s\n", message.c_str());
}

void setBorder(bool border)
{
	// Window managers go by this property, from the days of Motif.
	Display *display = glXGetCurrentDisplay();
	const Window window = glXGetCurrentDrawable();
	if (display == NULL || window == None)
		return;
	const Atom property = XInternAtom(display, "_MOTIF_WM_HINTS", False);
	const long ONLY_DECORATIONS = 2, ALL = 1;
	const long hints[5] = { ONLY_DECORATIONS, 0, border ? ALL : 0, 0, 0 };
	XChangeProperty(display, window, property, property, 32, PropModeReplace, (const unsigned char *) hints, 5);
	XFlush(display);
}

void setRound(double centerX, double centerY, double radius)
{
	// One strip for each row of pixels. Just inside the clock's edge, so that
	// no background shows in the pixels along it.
	Display *display = glXGetCurrentDisplay();
	const double r = radius - 0.75;
	std::vector<XRectangle> rows;
	for (int y = (int) std::ceil(centerY - r - 0.5); y + 0.5 <= centerY + r; y++)
	{
		const double half = std::sqrt(r * r - (y + 0.5 - centerY) * (y + 0.5 - centerY));
		const int from = (int) std::ceil(centerX - half - 0.5), to = (int) std::floor(centerX + half - 0.5);
		if (to < from)
			continue;
		XRectangle row;
		row.x = (short) from;
		row.y = (short) y;
		row.width = (unsigned short) (to - from + 1);
		row.height = 1;
		rows.push_back(row);
	}
	if (rows.empty())
		return;
	XShapeCombineRectangles(display, glXGetCurrentDrawable(), ShapeBounding, 0, 0,
			&rows[0], (int) rows.size(), ShapeSet, YXBanded);
	XFlush(display);
}

void setRectangular()
{
	Display *display = glXGetCurrentDisplay();
	XShapeCombineMask(display, glXGetCurrentDrawable(), ShapeBounding, 0, 0, None, ShapeSet);
	XFlush(display);
}

void mousePosition(int &x, int &y)
{
	Display *display = glXGetCurrentDisplay();
	Window root, child;
	int insideX, insideY;
	unsigned buttons;
	x = y = 0;
	XQueryPointer(display, glXGetCurrentDrawable(), &root, &child, &x, &y, &insideX, &insideY, &buttons);
}

void windowPosition(int &x, int &y)
{
	Display *display = glXGetCurrentDisplay();
	Window child;
	x = y = 0;
	XTranslateCoordinates(display, glXGetCurrentDrawable(), DefaultRootWindow(display), 0, 0, &x, &y, &child);
}

void moveWindow(int x, int y)
{
	Display *display = glXGetCurrentDisplay();
	XMoveWindow(display, glXGetCurrentDrawable(), x, y);
	XFlush(display);
}

bool isMaximized()
{
	Display *display = glXGetCurrentDisplay();
	const Atom wide = XInternAtom(display, "_NET_WM_STATE_MAXIMIZED_HORZ", False);
	const Atom high = XInternAtom(display, "_NET_WM_STATE_MAXIMIZED_VERT", False);
	const Atom full = XInternAtom(display, "_NET_WM_STATE_FULLSCREEN", False);
	Atom type;
	int format;
	unsigned long count = 0, rest;
	unsigned char *data = NULL;
	bool isWide = false, isHigh = false, isFull = false;
	if (XGetWindowProperty(display, glXGetCurrentDrawable(), XInternAtom(display, "_NET_WM_STATE", False),
			0, 64, False, XA_ATOM, &type, &format, &count, &rest, &data) == Success && data != NULL)
	{
		for (unsigned long i = 0; i < count; i++)
		{
			const Atom state = ((const Atom *) data)[i];
			isWide = isWide || state == wide;
			isHigh = isHigh || state == high;
			isFull = isFull || state == full;
		}
		XFree(data);
	}
	return isFull || (isWide && isHigh);
}

#endif
