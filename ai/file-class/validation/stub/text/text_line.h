#ifndef TEXT_LINE_H
#define TEXT_LINE_H

#include "object/object.h"

namespace n_text_line {

	class Ctext_line :public Object
	{
	public:
		size_t split_line(char* start, char* end);
		int diff(Ctext_line * text_line, char * out_file=(char*)"diff.log");
	};

}

using namespace n_text_line;

#endif
