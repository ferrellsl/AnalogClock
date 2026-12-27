/*
 * Location.h
 *
 * Where the clock is, for the times of moonrise and moonset.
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

#ifndef LOCATION_H_
#define LOCATION_H_

#include <string>

struct Location
{
	bool known;
	double latitude, longitude;     // degrees, north and east positive
};

/** Reads "55.68, 12.57", "55.68 12.57" or "55.68 N 12.57 E". */
bool readLocation(const std::string &text, Location &location);

/** The other way round: "55.68, 12.57" */
std::string locationText(const Location &location);

/**
 * Starts finding out where the clock is, in the background. A location that
 * was typed in counts before all others. Otherwise it asks, in this order:
 *   1. Windows' own location service, which uses a GPS receiver if there is
 *      one; on Linux gpsd, the usual program for GPS receivers.
 *   2. the web site ipinfo.io, which knows roughly where an internet address is.
 * If nothing answers, the location from the last time is used.
 */
void startLocation();

/** The location as far as it is known now. */
Location currentLocation();

/** Uses this location from now on, also the next time the clock is started. */
void setLocation(const Location &location);

/** Forgets a location that was typed in, and finds it automatically again. */
void setLocationAutomatic();

/** Uses this location until the clock is closed, without finding or saving any. */
void setLocationForNow(const Location &location);

#endif /* LOCATION_H_ */
