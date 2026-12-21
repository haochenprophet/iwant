#ifndef TIMEPOINT_H
#define TIMEPOINT_H

#include "object/object.h"
#include <ctime>
#include <list>

namespace n_timepoint {

	enum class Etime_scale
	{
		clock = 0, second, decisecond, centisecond, millisecond, microsecond, nanosecond,
		picosecond, femtosecond, attosecond, zeptosecond, yoctosecond, plancktime,
		minute, twelve_min, ten_min, quarter, twenty_min, halfy_hour, three_quarter,
		hour, twelfth_day, eighth_day, quarter_day, half_day, day, hou_day, xun_day,
		solar_terms_day, week, month, quarter_year, eclipse_year, tropical_year,
		sidereal_year, besselian_year, year, decade, century, millennium, galactic_year,
	};

	enum class Etime_orientation
	{
		zero = 0, start, past, origin, now, future,
	};

	class TimePoint
	{
	public:
		time_t timer;
		clock_t clock_start, clock_end, clock_now;
		Etime_orientation status;
		Etime_scale time_scale;
		std::list<void *> object_list;
	public:
		TimePoint() : timer(0), clock_start(0), clock_end(0), clock_now(0),
			status(Etime_orientation::now), time_scale(Etime_scale::second) {}
		~TimePoint() {}
		void add(void *object) { if (object) this->object_list.push_back(object); }
	};

	class Ctimepoint : public Object
	{
	public:
		Ctimepoint() { this->name = "Ctimepoint"; this->alias = "timepoint"; }
		~Ctimepoint() {}
		int my_init(void *p = nullptr) { (void)p; return 0; }
	};
}

using namespace n_timepoint;

#endif
