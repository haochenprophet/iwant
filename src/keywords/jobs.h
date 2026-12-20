#ifndef JOBS_H
#define JOBS_H

#include "keyword.h"

namespace n_jobs {
	class Cjobs :public n_keyword::Ckeyword
	{
	public:
		Cjobs();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_jobs;

#endif
