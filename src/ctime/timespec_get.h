#ifndef TIMESPEC_GET_H
#define TIMESPEC_GET_H

#include "object/object.h"
#include <time.h>

namespace n_timespec_get {
	class Ctimespec_get :public Object
	{
	public:
		Ctimespec_get();
		~Ctimespec_get();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Ctimespec_get); }
		static int timespec_get_c(struct timespec* ts, int base);
	};
}

using namespace n_timespec_get;

#endif
