/*
 * MoonTimes.h
 *
 * When the Moon next rises and sets, at a place on Earth.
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

#ifndef MOONTIMES_H_
#define MOONTIMES_H_

struct MoonTimes
{
	double rise, set;   // seconds since 1970; 0 if it does not within three days (near the poles)
	bool up;            // is it above the horizon now?
};

/**
 * The next moonrise and moonset after a moment: of the Moon's upper edge, at a
 * level horizon, as almanacs give them.
 *
 * @param now seconds since 1970
 * @param latitude, longitude in degrees, north and east positive
 */
MoonTimes nextMoonTimes(double now, double latitude, double longitude);

#endif /* MOONTIMES_H_ */
