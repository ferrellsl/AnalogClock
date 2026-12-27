/*
 * Complications.cpp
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

#include "Complications.h"
#include <algorithm>
#include <cmath>

static const double DEGREE = 3.14159265358979323846 / 180.0;

Complications complicationsAt(const std::tm &local, int millisecond, std::time_t now)
{
	Complications c;
	const int second = std::min(local.tm_sec, 59);      // (a leap second is 60)
	c.hourHand = (local.tm_hour % 12) * 30.0 + local.tm_min * 0.5 + second / 120.0;
	c.minuteHand = local.tm_min * 6.0 + second * 0.1;
	c.secondHand = second * 6.0 + secondHandStep(millisecond);

	// The date ring has 31 places, the last of them at the top. The calendar
	// itself (how long each month is, leap years) comes from the computer's
	// clock, so the hand goes from the last day of any month straight to 1.
	c.dateHand = local.tm_mday * 360.0 / 31.0;
	c.day = local.tm_wday;
	c.month = local.tm_mon;

	// Two moons are painted on the disc, half a turn apart, and it turns once
	// in two lunations. At 0 and 180 both are behind the clouds: new moon. At
	// 90 and 270 one of them is in the middle of the opening: full moon.
	c.moonDisc = std::fmod(moonElongation((double) now + millisecond / 1000.0) / 2.0, 360.0);
	if (c.moonDisc < 0)
		c.moonDisc += 360.0;
	return c;
}

double moonElongation(double secondsSince1970)
{
	// The largest terms of the Moon's and the Sun's longitude, from Jean Meeus,
	// "Astronomical Algorithms", chapters 25 and 47. Good to about 0.05 degrees:
	// a few minutes in the time of a new or full moon.
	const double clockCorrection = 69.0;    // Earth's rotation runs this far behind atomic time (s)
	const double T = ((secondsSince1970 + clockCorrection) / 86400.0 - 10957.5) / 36525.0;

	const double D = 297.8501921 + 445267.1114034 * T - 0.0018819 * T * T;      // mean elongation
	const double M = (357.5291092 + 35999.0502909 * T) * DEGREE;                // the Sun's mean anomaly
	const double N = (134.9633964 + 477198.8675055 * T + 0.0087414 * T * T) * DEGREE;   // the Moon's
	const double F = (93.2720950 + 483202.0175233 * T - 0.0036539 * T * T) * DEGREE;    // its latitude argument
	const double d = D * DEGREE;

	const double moon = 6.288774 * sin(N) + 1.274027 * sin(2 * d - N) + 0.658314 * sin(2 * d)
			+ 0.213618 * sin(2 * N) - 0.185116 * sin(M) - 0.114332 * sin(2 * F)
			+ 0.058793 * sin(2 * d - 2 * N) + 0.057066 * sin(2 * d - M - N)
			+ 0.053322 * sin(2 * d + N) + 0.045758 * sin(2 * d - M)
			- 0.040923 * sin(M - N) - 0.034720 * sin(d) - 0.030383 * sin(M + N)
			+ 0.015327 * sin(2 * d - 2 * F) - 0.012528 * sin(N + 2 * F)
			+ 0.010980 * sin(N - 2 * F) + 0.010675 * sin(4 * d - N) + 0.010034 * sin(3 * N);
	const double sun = (1.914602 - 0.004817 * T) * sin(M) + 0.019993 * sin(2 * M)
			+ 0.000289 * sin(3 * M) - 0.00569;      // (the last: its light takes 8 minutes)
	return D + moon - sun;
}

// The seconds hand's movement is the original watch face's own:
//   max(outInExpo(ms, 0, 6, 1000), outInBack(min(500, ms * 7), 0, 6, 1000)) - 3
// using the well-known easing curves of Robert Penner.
double secondHandStep(int millisecond)
{
	const double t = std::min(std::max(millisecond, 0), 999);

	double glide;       // quickly off, then resting in the middle, then quickly on
	if (t < 500)
		glide = 3.0 * 1.001 * (1.0 - std::pow(2.0, -10.0 * t / 500.0));
	else
		glide = 3.0 + 3.0 * (std::pow(2.0, 10.0 * ((t - 500.0) / 500.0 - 1.0)) - 0.001);

	const double overshoot = 1.70158;
	const double u = std::min(500.0, t * 7.0) / 500.0 - 1.0;
	const double rebound = 3.0 * (u * u * ((overshoot + 1.0) * u + overshoot) + 1.0);

	return std::max(glide, rebound) - 3.0;
}

bool secondHandMoving(int millisecond)
{
	return millisecond < 90 || millisecond >= 800;
}
