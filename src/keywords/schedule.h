#ifndef SCHEDULE_H
#define SCHEDULE_H

#include "keyword.h"

namespace n_schedule {
	class Cschedule :public n_keyword::Ckeyword
	{
	public:
		Cschedule();
		int my_init(void *p=nullptr);
	};
}

using namespace n_schedule;

#endif
