#ifndef GROUP_H
#define GROUP_H

#include "keyword.h"

namespace n_group {
	class Cgroup :public n_keyword::Ckeyword
	{
	public:
		Cgroup();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_group;

#endif
