/*
 * Location.cpp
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

#include "Location.h"
#include "Platform.h"
#include <chrono>
#include <cmath>
#include <cctype>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <thread>

namespace
{
	enum Choice { AUTOMATIC, TYPED, FOR_NOW };

	struct State
	{
		std::mutex lock;
		std::condition_variable changed;
		Choice choice;
		Location location;
		bool started;
	};

	/** Never deleted: the thread that finds the location may still be using
	 *  it while the program ends. */
	State &state()
	{
		static State *only = new State();
		return *only;
	}

	std::string settingsFile()
	{
		const std::string folder = settingsFolder();
		return folder.empty() ? "" : folder + "location.txt";
	}

	/** (with the lock held) */
	void save()
	{
		const std::string name = settingsFile();
		FILE *file = name.empty() ? NULL : fopen(name.c_str(), "w");
		if (file == NULL)
			return;
		if (state().location.known)
			fprintf(file, "%s %s\n", state().choice == TYPED ? "typed" : "automatic",
					locationText(state().location).c_str());
		fclose(file);
	}

	/** (with the lock held) */
	void load()
	{
		const std::string name = settingsFile();
		FILE *file = name.empty() ? NULL : fopen(name.c_str(), "r");
		if (file == NULL)
			return;
		char line[200] = "";
		if (fgets(line, sizeof line, file) != NULL)
		{
			const std::string text = line;
			const size_t space = text.find(' ');
			Location location;
			if (space != std::string::npos && readLocation(text.substr(space), location))
			{
				state().location = location;
				state().choice = text.substr(0, space) == "typed" ? TYPED : AUTOMATIC;
			}
		}
		fclose(file);
	}

	/** From a line like  "loc": "55.68,12.57"  in the web site's answer. */
	bool readAnswer(const std::string &answer, Location &location)
	{
		const size_t name = answer.find("\"loc\"");
		if (name == std::string::npos)
			return false;
		const size_t from = answer.find('"', name + 5);
		const size_t to = from == std::string::npos ? from : answer.find('"', from + 1);
		return to != std::string::npos && readLocation(answer.substr(from + 1, to - from - 1), location);
	}

	void findLocation()
	{
		State &s = state();
		std::unique_lock<std::mutex> hold(s.lock);
		for (;;)
		{
			while (s.choice != AUTOMATIC)
				s.changed.wait(hold);

			hold.unlock();
			Location found = Location();
			const bool success = receiverLocation(found.latitude, found.longitude)
					|| readAnswer(webPage("ipinfo.io", "/json"), found);
			hold.lock();

			if (s.choice != AUTOMATIC)
				continue;       // (one was typed in meanwhile)
			if (success)
			{
				found.known = true;
				s.location = found;
				save();
			}
			// A computer can travel; and it may not have been online yet.
			s.changed.wait_for(hold, success ? std::chrono::hours(6) : std::chrono::minutes(5));
		}
	}

	void choose(Choice choice, const Location &location)
	{
		State &s = state();
		std::lock_guard<std::mutex> hold(s.lock);
		s.choice = choice;
		s.location = location;
		if (choice != FOR_NOW)
			save();
		s.changed.notify_all();
	}
}

bool readLocation(const std::string &text, Location &location)
{
	const char *at = text.c_str();
	double values[2];
	for (int i = 0; i < 2; i++)
	{
		while (isspace((unsigned char) *at) || (i == 1 && *at == ','))
			at++;
		char *end;
		values[i] = strtod(at, &end);
		if (end == at || !std::isfinite(values[i]))
			return false;
		at = end;
		while (isspace((unsigned char) *at))
			at++;
		const char side = (char) toupper((unsigned char) *at);
		if (side == (i == 0 ? 'N' : 'E') || side == (i == 0 ? 'S' : 'W'))
		{
			if (values[i] < 0)
				return false;
			if (side == 'S' || side == 'W')
				values[i] = -values[i];
			at++;
		}
	}
	while (isspace((unsigned char) *at))
		at++;
	if (*at != '\0' || std::fabs(values[0]) > 90 || std::fabs(values[1]) > 180)
		return false;
	location.known = true;
	location.latitude = values[0];
	location.longitude = values[1];
	return true;
}

std::string locationText(const Location &location)
{
	char text[64];
	snprintf(text, sizeof text, "%.4f, %.4f", location.latitude, location.longitude);
	return text;
}

void startLocation()
{
	State &s = state();
	std::lock_guard<std::mutex> hold(s.lock);
	if (s.started || s.choice == FOR_NOW)
		return;
	s.started = true;
	load();
	std::thread(findLocation).detach();
}

Location currentLocation()
{
	std::lock_guard<std::mutex> hold(state().lock);
	return state().location;
}

void setLocation(const Location &location)
{
	choose(TYPED, location);
}

void setLocationAutomatic()
{
	choose(AUTOMATIC, currentLocation());
}

void setLocationForNow(const Location &location)
{
	choose(FOR_NOW, location);
}
