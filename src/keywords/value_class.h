#ifndef VALUE_CLASS_H
#define VALUE_CLASS_H

#include "keyword.h"

namespace n_value_class {
	class Cvalue_class :public n_keyword::Ckeyword
	{
	public:
		Cvalue_class();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_value_class;

#endif
