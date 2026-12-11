#ifndef SORT_H
#define SORT_H

#include "object/object.h"
#include <vector>

namespace n_sort {
	class Csort :public Object
	{
	public:
		Csort();
		~Csort();
		int my_init(void *p=nullptr);
		size_t my_size(){return sizeof(Csort);}
		static void insertion(std::vector<int>& a);
		static void selection(std::vector<int>& a);
		static void bubble(std::vector<int>& a);
		static void shell(std::vector<int>& a);
		static void quick(std::vector<int>& a);
		static void merge(std::vector<int>& a);
		static void heap(std::vector<int>& a);
		static void counting(std::vector<int>& a, int max_value);
		static bool is_sorted(const std::vector<int>& a);
	};
}

using namespace n_sort;

#endif
