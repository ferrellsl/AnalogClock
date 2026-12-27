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
#include <initguid.h>
#include <roapi.h>
#include <winstring.h>
#include <windows.devices.geolocation.h>
#include <winhttp.h>
#include <cstdlib>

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

std::string settingsFolder()
{
	const char *settings = getenv("APPDATA");
	if (settings == NULL)
		return "";
	const std::string folder = std::string(settings) + "\\AnalogClock\\";
	return CreateDirectoryA(folder.c_str(), NULL) || GetLastError() == ERROR_ALREADY_EXISTS ? folder : "";
}

bool twelveHourClock()
{
	char value[4] = "";
	GetLocaleInfoA(LOCALE_USER_DEFAULT, LOCALE_ITIME, value, sizeof value);
	return value[0] == '0';
}

/** Something that has to be released after use. */
template <class T> struct Held
{
	T *it;
	Held() : it(NULL) {}
	~Held() { if (it != NULL) it->Release(); }
	T *operator->() const { return it; }
	T **operator&() { return &it; }
private:
	Held(const Held &);
	Held &operator=(const Held &);
};

/** Asks Windows' location service (Windows 8 and later). */
static bool askLocationService(HMODULE library, double &latitude, double &longitude)
{
	using namespace ABI::Windows::Devices::Geolocation;
	using namespace ABI::Windows::Foundation;
	static const int LONGEST_WAIT_MS = 15000, STEP_MS = 100;
	static const wchar_t NAME[] = L"Windows.Devices.Geolocation.Geolocator";

	// (looked up by name, so that the clock still starts on older Windows)
	typedef HRESULT (WINAPI *Activate)(HSTRING, IInspectable **);
	typedef HRESULT (WINAPI *MakeString)(PCNZWCH, UINT32, HSTRING *);
	typedef HRESULT (WINAPI *DropString)(HSTRING);
	const Activate activate = (Activate) (void *) GetProcAddress(library, "RoActivateInstance");
	const MakeString makeString = (MakeString) (void *) GetProcAddress(library, "WindowsCreateString");
	const DropString dropString = (DropString) (void *) GetProcAddress(library, "WindowsDeleteString");
	HSTRING name = NULL;
	if (activate == NULL || makeString == NULL || dropString == NULL
			|| FAILED(makeString(NAME, sizeof NAME / sizeof NAME[0] - 1, &name)))
		return false;

	Held<IInspectable> object;
	const HRESULT made = activate(name, &object);
	dropString(name);
	Held<IGeolocator> locator;
	Held<IAsyncOperation<Geoposition *> > question;
	Held<IAsyncInfo> progress;
	if (FAILED(made) || FAILED(object->QueryInterface(IID___x_ABI_CWindows_CDevices_CGeolocation_CIGeolocator, (void **) &locator)))
		return false;
	locator->put_DesiredAccuracy(PositionAccuracy_High);        // (use a GPS receiver if there is one)
	if (FAILED(locator->GetGeopositionAsync(&question))
			|| FAILED(question->QueryInterface(IID_IAsyncInfo, (void **) &progress)))
		return false;       // (switched off, or not allowed)

	AsyncStatus status = AsyncStatus::Started;
	for (int waited = 0; waited < LONGEST_WAIT_MS && SUCCEEDED(progress->get_Status(&status))
			&& status == AsyncStatus::Started; waited += STEP_MS)
		Sleep(STEP_MS);
	if (status != AsyncStatus::Completed)
	{
		progress->Cancel();
		return false;
	}
	Held<IGeoposition> position;
	Held<IGeocoordinate> place;
	return SUCCEEDED(question->GetResults(&position)) && position.it != NULL
			&& SUCCEEDED(position->get_Coordinate(&place)) && place.it != NULL
			&& SUCCEEDED(place->get_Latitude(&latitude)) && SUCCEEDED(place->get_Longitude(&longitude));
}

bool receiverLocation(double &latitude, double &longitude)
{
	typedef HRESULT (WINAPI *Start)(RO_INIT_TYPE);
	typedef void (WINAPI *Stop)();
	const HMODULE library = LoadLibraryA("combase.dll");
	if (library == NULL)
		return false;
	const Start start = (Start) (void *) GetProcAddress(library, "RoInitialize");
	const Stop stop = (Stop) (void *) GetProcAddress(library, "RoUninitialize");
	if (start == NULL || stop == NULL || FAILED(start(RO_INIT_MULTITHREADED)))
		return false;
	const bool found = askLocationService(library, latitude, longitude);
	stop();
	return found;
}

std::string webPage(const std::string &site, const std::string &path)
{
	const std::wstring wideSite(site.begin(), site.end()), widePath(path.begin(), path.end());
	std::string page;
	HINTERNET session = WinHttpOpen(L"clock/1.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, NULL, NULL, 0);
	HINTERNET connection = NULL, request = NULL;
	if (session != NULL)
	{
		WinHttpSetTimeouts(session, 10000, 10000, 10000, 10000);
		connection = WinHttpConnect(session, wideSite.c_str(), INTERNET_DEFAULT_HTTPS_PORT, 0);
	}
	if (connection != NULL)
		request = WinHttpOpenRequest(connection, L"GET", widePath.c_str(), NULL, WINHTTP_NO_REFERER,
				WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
	if (request != NULL && WinHttpSendRequest(request, NULL, 0, NULL, 0, 0, 0)
			&& WinHttpReceiveResponse(request, NULL))
	{
		DWORD status = 0, size = sizeof status;
		WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, NULL, &status, &size, NULL);
		char part[1024];
		DWORD count = 0;
		while (status == 200 && page.size() < 65536 && WinHttpReadData(request, part, sizeof part, &count) && count > 0)
			page.append(part, count);
	}
	if (request != NULL)
		WinHttpCloseHandle(request);
	if (connection != NULL)
		WinHttpCloseHandle(connection);
	if (session != NULL)
		WinHttpCloseHandle(session);
	return page;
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

static void (*keepGoing)() = NULL;

static void CALLBACK menuTimer(HWND, UINT, UINT_PTR, DWORD)
{
	keepGoing();
}

int chooseFromMenu(const char *const items[], int count, void (*whileOpen)())
{
	HWND window = clockWindow();
	HMENU menu = CreatePopupMenu();
	for (int i = 0; i < count; i++)
		AppendMenuA(menu, MF_STRING, i + 1, items[i]);
	POINT at = { 0, 0 };
	GetCursorPos(&at);
	SetForegroundWindow(window);    // (or a click elsewhere would not close it)
	keepGoing = whileOpen;
	const UINT_PTR timer = SetTimer(NULL, 0, 30, menuTimer);    // (freeglut's timers wait meanwhile)
	const int chosen = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_NONOTIFY | TPM_RIGHTBUTTON, at.x, at.y, 0, window, NULL);
	KillTimer(NULL, timer);
	DestroyMenu(menu);
	return chosen - 1;
}

bool isMaximized()
{
	return IsZoomed(clockWindow());
}

#else

#include <langinfo.h>
#include <netdb.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <unistd.h>
#include <clocale>
#include <cstdlib>
#include <ctime>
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

std::string settingsFolder()
{
	const char *settings = getenv("XDG_CONFIG_HOME"), *home = getenv("HOME");
	std::string folder;
	if (settings != NULL && settings[0] == '/')
		folder = settings;
	else if (home != NULL)
		folder = std::string(home) + "/.config";
	else
		return "";
	mkdir(folder.c_str(), 0700);
	folder += "/AnalogClock/";
	mkdir(folder.c_str(), 0700);
	return access(folder.c_str(), W_OK) == 0 ? folder : "";
}

bool twelveHourClock()
{
	setlocale(LC_TIME, "");
	const std::string format = nl_langinfo(T_FMT);
	return format.find("%r") != std::string::npos || format.find("%I") != std::string::npos
			|| format.find("%l") != std::string::npos;
}

/** A number from gpsd's answer, such as  "lat":55.68  */
static bool numberFrom(const std::string &report, const char *name, double &value)
{
	const size_t at = report.find(name);
	if (at == std::string::npos)
		return false;
	const char *from = report.c_str() + at + std::string(name).size();
	char *end;
	value = strtod(from, &end);
	return end != from;
}

bool receiverLocation(double &latitude, double &longitude)
{
	// gpsd looks after GPS receivers, and tells programs on the same computer
	// what they say, one report on a line. Without gpsd this fails at once.
	static const int LONGEST_WAIT = 15;     // seconds
	addrinfo hints = addrinfo(), *addresses = NULL;
	hints.ai_socktype = SOCK_STREAM;
	if (getaddrinfo("localhost", "2947", &hints, &addresses) != 0)
		return false;
	int connection = -1;
	for (addrinfo *a = addresses; a != NULL && connection < 0; a = a->ai_next)
	{
		connection = socket(a->ai_family, a->ai_socktype, a->ai_protocol);
		if (connection >= 0 && connect(connection, a->ai_addr, a->ai_addrlen) != 0)
		{
			close(connection);
			connection = -1;
		}
	}
	freeaddrinfo(addresses);
	if (connection < 0)
		return false;

	timeval wait = timeval();
	wait.tv_sec = 1;
	setsockopt(connection, SOL_SOCKET, SO_RCVTIMEO, &wait, sizeof wait);
	const std::string ask = "?WATCH={\"enable\":true,\"json\":true}\n";
	bool found = false, open = send(connection, ask.data(), ask.size(), MSG_NOSIGNAL) == (ssize_t) ask.size();
	std::string text;
	const time_t until = time(NULL) + LONGEST_WAIT;
	while (open && !found && time(NULL) < until)
	{
		char part[2048];
		const ssize_t count = recv(connection, part, sizeof part, 0);
		if (count == 0)
			open = false;
		if (count > 0)
			text.append(part, count);
		size_t end;
		while (!found && (end = text.find('\n')) != std::string::npos)
		{
			const std::string report = text.substr(0, end);
			text.erase(0, end + 1);
			double mode;        // 2 or 3 once it knows where it is
			found = report.find("\"class\":\"TPV\"") != std::string::npos
					&& numberFrom(report, "\"mode\":", mode) && mode >= 2
					&& numberFrom(report, "\"lat\":", latitude) && numberFrom(report, "\"lon\":", longitude);
		}
	}
	close(connection);
	return found;
}

std::string webPage(const std::string &site, const std::string &path)
{
	// (curl or wget, whichever there is: they bring secure connections along)
	const std::string address = "https://" + site + path;
	const std::string command = "curl -fsS --max-time 10 '" + address + "' 2>/dev/null"
			" || wget -q -T 10 -t 1 -O - '" + address + "' 2>/dev/null";
	std::string page;
	if (FILE *output = popen(command.c_str(), "r"))
	{
		char part[1024];
		size_t count;
		while (page.size() < 65536 && (count = fread(part, 1, sizeof part, output)) > 0)
			page.append(part, count);
		pclose(output);
	}
	return page;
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
