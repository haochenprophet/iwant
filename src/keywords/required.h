#ifndef REQUIRED_H
#define REQUIRED_H

#include "keyword.h"

namespace n_required {
	class Crequired :public n_keyword::Ckeyword
	{
	public:
		Crequired();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_required;

#endif
