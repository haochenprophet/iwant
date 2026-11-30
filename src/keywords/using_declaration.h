#ifndef USING_DECLARATION_H
#define USING_DECLARATION_H

#include "keyword.h"

namespace n_using_declaration {
	class Cusing_declaration :public n_keyword::Ckeyword
	{
	public:
		Cusing_declaration();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_using_declaration;

#endif
