#ifndef CLASSDEF_H
#define CLASSDEF_H

#include "keyword.h"

namespace n_classdef {
	class Cclassdef :public n_keyword::Ckeyword
	{
	public:
		Cclassdef();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_classdef;

#endif
