#ifndef NAMESPACE_H
#define NAMESPACE_H

#include "keyword.h"

namespace n_namespace {
	class Cnamespace :public n_keyword::Ckeyword
	{
	public:
		Cnamespace();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_namespace;

#endif
