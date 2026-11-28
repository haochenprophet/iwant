#ifndef DISPLAY_H
#define DISPLAY_H

#include "object/object.h"

namespace n_display {

	enum class DisplayType
	{
		string,
		ascii,
		hex,
		hex_offset,
		decimal,
		decimal_offset,
	};

	class Cdisplay :public Object
	{
	public:
		Cdisplay();
		int my_init(void *p=nullptr);
		static int display(uint8_t * start, uint8_t * end, DisplayType t=DisplayType::string);
	};

}

using namespace n_display;

#endif
