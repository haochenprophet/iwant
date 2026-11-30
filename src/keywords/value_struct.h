#ifndef VALUE_STRUCT_H
#define VALUE_STRUCT_H

#include "keyword.h"

namespace n_value_struct {
	class Cvalue_struct :public n_keyword::Ckeyword
	{
	public:
		Cvalue_struct();
		int my_init(void *p=nullptr);
	};
}

using namespace n_value_struct;

#endif
