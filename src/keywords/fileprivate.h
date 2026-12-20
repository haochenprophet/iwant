#ifndef FILEPRIVATE_H
#define FILEPRIVATE_H

#include "keyword.h"

namespace n_fileprivate {
	class Cfileprivate :public n_keyword::Ckeyword
	{
	public:
		Cfileprivate();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_fileprivate;

#endif
