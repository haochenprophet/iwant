#ifndef INSTANCETYPE_H
#define INSTANCETYPE_H

#include "keyword.h"

namespace n_instancetype {
	class Cinstancetype :public n_keyword::Ckeyword
	{
	public:
		Cinstancetype();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_instancetype;

#endif
