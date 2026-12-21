#ifndef TIMELINE_H_H
#define TIMELINE_H_H

#include "object/object.h"
#include "time/timepoint.h"
#include <list>

namespace n_timeline {

	class Ctimeline : public Object
	{
	public:
		TimePoint origin;
		std::list<TimePoint *> time_point_list;
	public:
		Ctimeline() { this->name = "Ctimeline"; this->alias = "timeline"; }
		~Ctimeline() {}
		int my_init(void *p = nullptr) { (void)p; return 0; }
		void add(TimePoint *tp) { if (tp) this->time_point_list.push_back(tp); }
	};
}

using namespace n_timeline;

#endif
