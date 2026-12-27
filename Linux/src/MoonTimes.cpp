/*
 * MoonTimes.cpp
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

#include "MoonTimes.h"
#include <cmath>

static const double DEGREE = 3.14159265358979323846 / 180.0;

/**
 * How far the Moon's upper edge is above the horizon, in degrees, with the
 * bending of its light by the air. Below 0 it cannot be seen.
 */
static double moonAltitude(double secondsSince1970, double latitude, double longitude)
{
	// The largest terms of the Moon's place in the sky, from Jean Meeus,
	// "Astronomical Algorithms", chapter 47.
	const double days = secondsSince1970 / 86400.0 - 10957.5;       // from noon on January 1, 2000
	const double T = (days + 69.0 / 86400.0) / 36525.0;             // (in atomic time)
	const double L = 218.3164477 + 481267.88123421 * T - 0.0015786 * T * T;
	const double D = (297.8501921 + 445267.1114034 * T - 0.0018819 * T * T) * DEGREE;
	const double M = (357.5291092 + 35999.0502909 * T) * DEGREE;
	const double N = (134.9633964 + 477198.8675055 * T + 0.0087414 * T * T) * DEGREE;
	const double F = (93.2720950 + 483202.0175233 * T - 0.0036539 * T * T) * DEGREE;

	const double lon = (L + 6.288774 * sin(N) + 1.274027 * sin(2 * D - N) + 0.658314 * sin(2 * D)
			+ 0.213618 * sin(2 * N) - 0.185116 * sin(M) - 0.114332 * sin(2 * F)
			+ 0.058793 * sin(2 * D - 2 * N) + 0.057066 * sin(2 * D - M - N)
			+ 0.053322 * sin(2 * D + N) + 0.045758 * sin(2 * D - M)
			- 0.040923 * sin(M - N) - 0.034720 * sin(D) - 0.030383 * sin(M + N)
			+ 0.015327 * sin(2 * D - 2 * F) - 0.012528 * sin(N + 2 * F)
			+ 0.010980 * sin(N - 2 * F) + 0.010675 * sin(4 * D - N) + 0.010034 * sin(3 * N)) * DEGREE;
	const double lat = (5.128122 * sin(F) + 0.280602 * sin(N + F) + 0.277693 * sin(N - F)
			+ 0.173237 * sin(2 * D - F) + 0.055413 * sin(2 * D - N + F) + 0.046271 * sin(2 * D - N - F)
			+ 0.032573 * sin(2 * D + F) + 0.017198 * sin(2 * N + F) + 0.009266 * sin(2 * D + N - F)
			+ 0.008822 * sin(2 * N - F) + 0.008216 * sin(2 * D - M - F)
			+ 0.004324 * sin(2 * D - 2 * N - F) + 0.004200 * sin(2 * D + N + F)) * DEGREE;
	const double distance = 385000.56 - 20905.355 * cos(N) - 3699.111 * cos(2 * D - N)
			- 2955.968 * cos(2 * D) - 569.925 * cos(2 * N) + 48.888 * cos(M)
			+ 246.158 * cos(2 * D - 2 * N) - 204.586 * cos(2 * D - M) - 170.733 * cos(2 * D + N)
			- 152.138 * cos(2 * D - M - N) - 129.620 * cos(M - N) + 108.743 * cos(D)
			+ 104.755 * cos(M + N);     // km

	// From the ecliptic to the equator, and to this place's horizon
	const double tilt = (23.4392911 - 0.0130042 * T) * DEGREE;
	const double sinDec = sin(lat) * cos(tilt) + cos(lat) * sin(tilt) * sin(lon);
	const double rightAscension = atan2(sin(lon) * cos(tilt) - tan(lat) * sin(tilt), cos(lon));
	const double hourAngle = (280.46061837 + 360.98564736629 * days + longitude) * DEGREE - rightAscension;
	const double altitude = asin(sin(latitude * DEGREE) * sinDec
			+ cos(latitude * DEGREE) * sqrt(1 - sinDec * sinDec) * cos(hourAngle));

	// That is as seen from the middle of the Earth. From its surface the Moon
	// is lower by its parallax; its edge is higher by its radius (0.2725 of
	// the Earth's), and the air lifts it by 34 minutes of arc.
	const double parallax = asin(6378.14 / distance);
	return (altitude - parallax * cos(altitude) + 0.2725 * parallax) / DEGREE + 34.0 / 60.0;
}

MoonTimes nextMoonTimes(double now, double latitude, double longitude)
{
	static const double STEP = 600.0, FURTHEST = 3 * 86400.0;
	MoonTimes times = { 0, 0, moonAltitude(now, latitude, longitude) > 0 };
	bool above = times.up;
	for (double t = now; t < now + FURTHEST && (times.rise == 0 || times.set == 0); t += STEP)
	{
		if ((moonAltitude(t + STEP, latitude, longitude) > 0) == above)
			continue;
		double before = t, after = t + STEP;
		while (after - before > 0.5)
		{
			const double middle = (before + after) / 2;
			((moonAltitude(middle, latitude, longitude) > 0) == above ? before : after) = middle;
		}
		double &time = above ? times.set : times.rise;
		if (time == 0)
			time = after;
		above = !above;
	}
	return times;
}
