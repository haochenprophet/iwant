#ifndef TRANSPARENT_H
#define TRANSPARENT_H

#include "keyword.h"

namespace n_transparent {
	class Ctransparent :public n_keyword::Ckeyword
	{
	public:
		Ctransparent();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_transparent;

#endif
