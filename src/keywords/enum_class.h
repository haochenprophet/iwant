#ifndef ENUM_CLASS_H
#define ENUM_CLASS_H

#include "keyword.h"

namespace n_enum_class {
	class Cenum_class :public n_keyword::Ckeyword
	{
	public:
		Cenum_class();
		int my_init(void *p=nullptr);
	};
}

using namespace n_enum_class;

#endif
