#ifndef INSTANCEOF_H
#define INSTANCEOF_H

#include "keyword.h"

namespace n_instanceof {
	class Cinstanceof :public n_keyword::Ckeyword
	{
	public:
		Cinstanceof();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_instanceof;

#endif
