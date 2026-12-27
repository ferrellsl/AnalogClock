/*
 * Checks what the clock shows against known dates and moon phases.
 * Run it with "make test" in the Windows or Linux folder.
 */

#include "Complications.h"
#include "MoonTimes.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>

static int checks = 0, failures = 0;

static void check(bool right, const char *what, const char *when)
{
	checks++;
	if (!right)
	{
		failures++;
		printf("WRONG: %s at %s\n", what, when);
	}
}

static bool near(double a, double b, double within)
{
	return std::fabs(std::remainder(a - b, 360.0)) <= within;
}

/** Days from 1970-01-01, by a rule that does not use the C library. */
static long daysTo(int year, int month, int day)
{
	static const int before[] = { 0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334 };
	long days = day - 1 + before[month - 1];
	if (month > 2 && ((year % 4 == 0 && year % 100 != 0) || year % 400 == 0))
		days++;
	for (int y = 1970; y < year; y++)
		days += (y % 4 == 0 && y % 100 != 0) || y % 400 == 0 ? 366 : 365;
	for (int y = year; y < 1970; y++)
		days -= (y % 4 == 0 && y % 100 != 0) || y % 400 == 0 ? 366 : 365;
	return days;
}

/** What the clock shows, the way main.cpp asks for it, at a local time. */
static Complications shown(int year, int month, int day, int hour, int minute, int second, int later = 0)
{
	tm t = tm();
	t.tm_year = year - 1900;
	t.tm_mon = month - 1;
	t.tm_mday = day;
	t.tm_hour = hour;
	t.tm_min = minute;
	t.tm_sec = second;
	t.tm_isdst = -1;
	const time_t at = mktime(&t) + later;
	return complicationsAt(*localtime(&at), 500, at);
}

/** One second before midnight, then midnight. */
static void rollover(int year, int month, int day, int weekday, int nextMonth, int nextDay)
{
	char when[64];
	snprintf(when, sizeof when, "%04d-%02d-%02d 23:59:59", year, month, day);
	const Complications a = shown(year, month, day, 23, 59, 59);
	check(a.day == weekday, "day", when);
	check(a.month == month - 1, "month", when);
	check(near(a.dateHand, day * 360.0 / 31, 1e-9), "date hand", when);
	check(near(a.secondHand, 354, 0.01), "seconds hand", when);
	check(near(a.minuteHand, 359.9, 1e-6), "minute hand", when);
	check(near(a.hourHand, 359.9917, 1e-3), "hour hand", when);

	const Complications b = shown(year, month, day, 23, 59, 59, 1);
	check(b.day == (weekday + 1) % 7, "day after midnight", when);
	check(b.month == nextMonth - 1, "month after midnight", when);
	check(near(b.dateHand, nextDay * 360.0 / 31, 1e-9), "date hand after midnight", when);
	check(near(b.secondHand, 0, 0.01) && near(b.minuteHand, 0, 1e-6) && near(b.hourHand, 0, 1e-6),
			"hands after midnight", when);
}

/** A new (0) or full (180) moon, at a published time (UTC). */
static void moon(int year, int month, int day, int hour, int minute, double phase)
{
	char when[64];
	snprintf(when, sizeof when, "%04d-%02d-%02d %02d:%02d UTC", year, month, day, hour, minute);
	const time_t at = (time_t) (daysTo(year, month, day) * 86400L + hour * 3600L + minute * 60L);
	// The Moon gains about half a degree an hour on the Sun: this is 10 minutes
	check(near(moonElongation((double) at), phase, 0.085), "phase of the moon", when);
	const double disc = complicationsAt(*localtime(&at), 0, at).moonDisc;
	check(std::fabs(std::remainder(disc - phase / 2, 180.0)) < 0.05, "moon disc", when);
}

/** The next moonrise and moonset after noon UTC, to the minute. Seconds since
 *  that noon; from the Astronomy Engine library. */
static void moonTimes(int year, int month, int day, double latitude, double longitude, long rise, long set, const char *when)
{
	const double noon = daysTo(year, month, day) * 86400.0 + 43200.0;
	const MoonTimes times = nextMoonTimes(noon, latitude, longitude);
	check(std::fabs(times.rise - noon - rise) < 60, "moonrise", when);
	check(std::fabs(times.set - noon - set) < 60, "moonset", when);
	check(times.up == (times.set < times.rise), "moon above the horizon", when);
}

int main()
{
	enum { SUN, MON, TUE, WED, THU, FRI, SAT };

	// February in ordinary years, leap years, and at the turns of centuries
	rollover(2023, 2, 28, TUE, 3, 1);
	rollover(2024, 2, 28, WED, 2, 29);
	rollover(2024, 2, 29, THU, 3, 1);
	rollover(2026, 2, 28, SAT, 3, 1);
	rollover(2028, 2, 28, MON, 2, 29);
	rollover(2028, 2, 29, TUE, 3, 1);
	rollover(2000, 2, 28, MON, 2, 29);
	rollover(2000, 2, 29, TUE, 3, 1);
	if (sizeof(time_t) > 4)
		rollover(2100, 2, 28, SUN, 3, 1);

	// The end of every month
	rollover(2026, 1, 31, SAT, 2, 1);
	rollover(2026, 3, 31, TUE, 4, 1);
	rollover(2026, 4, 30, THU, 5, 1);
	rollover(2026, 5, 31, SUN, 6, 1);
	rollover(2026, 6, 30, TUE, 7, 1);
	rollover(2026, 7, 31, FRI, 8, 1);
	rollover(2026, 8, 31, MON, 9, 1);
	rollover(2026, 9, 30, WED, 10, 1);
	rollover(2026, 10, 31, SAT, 11, 1);
	rollover(2026, 11, 30, MON, 12, 1);
	rollover(2026, 12, 31, THU, 1, 1);
	rollover(2027, 12, 31, FRI, 1, 1);
	rollover(2024, 4, 30, TUE, 5, 1);       // (and in the middle of a month)
	rollover(2026, 12, 27, SUN, 12, 28);

	// Noon: the hands go round, the calendar does not move
	const Complications morning = shown(2026, 12, 27, 11, 59, 59), noon = shown(2026, 12, 27, 12, 0, 0);
	check(near(morning.hourHand, 359.9917, 1e-3) && near(noon.hourHand, 0, 1e-6), "hour hand", "noon");
	check(morning.day == SUN && noon.day == SUN && morning.month == 11 && noon.month == 11, "calendar", "noon");
	check(morning.dateHand == noon.dateHand, "date hand", "noon");
	const Complications three = shown(2026, 12, 27, 15, 30, 15);
	check(near(three.hourHand, 105.125, 1e-6) && near(three.minuteHand, 181.5, 1e-6)
			&& near(three.secondHand, 90, 0.01), "hands", "15:30:15");

	// Every day from 1971 to 2037
	static const int lengths[] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
	for (int year = 1971; year < 2038; year++)
		for (int month = 1; month <= 12; month++)
			for (int day = 1; day <= lengths[month - 1] + (month == 2 && year % 4 == 0); day++)
			{
				char when[32];
				snprintf(when, sizeof when, "%d-%02d-%02d", year, month, day);
				const Complications c = shown(year, month, day, 12, 0, 0);
				check(c.day == (daysTo(year, month, day) + THU) % 7 && c.month == month - 1
						&& near(c.dateHand, day * 360.0 / 31, 1e-9), "calendar", when);
			}

	// New and full moons (published times, among them those of eclipses)
	moon(2000, 1, 6, 18, 14, 0);
	moon(2000, 1, 21, 4, 40, 180);
	moon(2017, 8, 21, 18, 30, 0);
	moon(2019, 1, 21, 5, 16, 180);
	moon(2024, 4, 8, 18, 21, 0);
	moon(2024, 4, 23, 23, 49, 180);
	moon(2025, 3, 14, 6, 55, 180);
	moon(2025, 3, 29, 10, 58, 0);
	moon(2026, 8, 12, 17, 37, 0);
	moon(2026, 8, 28, 4, 18, 180);

	// Moonrise and moonset
	const long H = 3600, M = 60;
	moonTimes(2026, 12, 27, 33.4484, -112.0740, 17 * H + 0 * M + 18, 5 * H + 31 * M + 43, "Phoenix, 2026-12-27");
	moonTimes(2024, 2, 29, 51.5074, -0.1278, 11 * H + 22 * M + 11, 20 * H + 26 * M + 44, "London, 2024-02-29");
	moonTimes(2025, 6, 11, -33.8688, 151.2093, 19 * H + 20 * M + 7, 9 * H + 48 * M + 8, "Sydney, 2025-06-11");

	// The disc only ever turns forward, a little at a time, for ten years
	const time_t start = (time_t) (daysTo(2024, 1, 1) * 86400L);
	double last = complicationsAt(*localtime(&start), 0, start).moonDisc;
	for (int hour = 1; hour < 10 * 366 * 24; hour++)
	{
		const time_t at = start + hour * 3600L;
		const double disc = complicationsAt(*localtime(&at), 0, at).moonDisc;
		const double turned = std::remainder(disc - last, 360.0);
		check(disc >= 0 && disc < 360 && turned > 0.2 && turned < 0.32, "moon disc's turning", "2024 to 2034");
		last = disc;
	}

	// The seconds hand: at rest at the second, and no jump from one to the next
	check(std::fabs(secondHandStep(500)) < 0.01, "seconds hand at rest", "500 ms");
	check(std::fabs(6 + secondHandStep(0) - secondHandStep(999)) < 0.1, "seconds hand", "the next second");

	printf("%d checks, %d wrong\n", checks, failures);
	return failures ? 1 : 0;
}
