#ifndef PROVIDES_H
#define PROVIDES_H

#include "keyword.h"

namespace n_provides {
	class Cprovides :public n_keyword::Ckeyword
	{
	public:
		Cprovides();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_provides;

#endif
