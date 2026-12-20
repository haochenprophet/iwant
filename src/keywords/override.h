#ifndef OVERRIDE_H
#define OVERRIDE_H

#include "keyword.h"

namespace n_override {
	class Coverride :public n_keyword::Ckeyword
	{
	public:
		Coverride();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_override;

#endif
