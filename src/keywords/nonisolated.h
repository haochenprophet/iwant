#ifndef NONISOLATED_H
#define NONISOLATED_H

#include "keyword.h"

namespace n_nonisolated {
	class Cnonisolated :public n_keyword::Ckeyword
	{
	public:
		Cnonisolated();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_nonisolated;

#endif
