#ifndef NAMESPACE_H
#define NAMESPACE_H

#include "keyword.h"

namespace n_namespace {
	class Cnamespace :public n_keyword::Ckeyword
	{
	public:
		Cnamespace();
		int my_init(void *p=nullptr);
	};
}

using namespace n_namespace;

#endif
