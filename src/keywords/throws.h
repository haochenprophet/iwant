#ifndef THROWS_H
#define THROWS_H

#include "keyword.h"

namespace n_throws {
	class Cthrows :public n_keyword::Ckeyword
	{
	public:
		Cthrows();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_throws;

#endif
