/*
 * Complications.h
 *
 * What the hands, the two windows and the moon disc show at a given moment.
 * No drawing in here, so that it can be tested by itself (see tests/).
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

#ifndef COMPLICATIONS_H_
#define COMPLICATIONS_H_

#include <ctime>

struct Complications
{
	// Hands and moon disc: degrees clockwise from 12
	double hourHand;
	double minuteHand;
	double secondHand;
	double dateHand;
	double moonDisc;

	int day;        // in the left window: 0 = Sunday ... 6 = Saturday
	int month;      // in the right window: 0 = January ... 11 = December
};

/**
 * @param local the computer's local date and time
 * @param millisecond 0 to 999
 * @param now the same moment as the count of seconds since 1970, for the moon
 */
Complications complicationsAt(const std::tm &local, int millisecond, std::time_t now);

/**
 * How far the Moon is ahead of the Sun in the sky, in degrees. At new moon it
 * is a multiple of 360, at full moon 180 more than that. It keeps on counting
 * from one lunation to the next.
 */
double moonElongation(double secondsSince1970);

/**
 * How the small seconds hand moves within a second: it rests at the second,
 * and steps to the next one with a slight rebound. From -3 to +3 degrees.
 */
double secondHandStep(int millisecond);

/** Is the seconds hand in the middle of a step, so that it needs drawing often? */
bool secondHandMoving(int millisecond);

#endif /* COMPLICATIONS_H_ */
