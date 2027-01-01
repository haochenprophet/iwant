#ifndef LOG_H
#define LOG_H

#include "object/object.h"
#include <math.h>

namespace n_log {
	class Clog :public Object
	{
	public:
		Clog();
		~Clog();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Clog); }
		static double log_c(double x);
		static float logf_c(float x);
		static long double logl_c(long double x);
	};
}

using namespace n_log;

#endif
