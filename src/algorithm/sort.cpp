#include "sort.h"

namespace
{
	void swap_value(int &left, int &right)
	{
		int temp = left;

		left = right;
		right = temp;
	}

	//recursive helper of Csort::quick , sort range [left,right)
	void quick_sort(std::vector<int> &a, size_t left, size_t right)
	{
		size_t i, j, middle;
		int pivot;

		if (right - left < 2) return;
		middle = left + (right - left) / 2;
		swap_value(a[middle], a[right - 1]);//move pivot to the end
		pivot = a[right - 1];
		i = left;
		for (j = left; j + 1 < right; j++)
		{
			if (a[j] <= pivot)
			{
				swap_value(a[i], a[j]);
				i++;
			}
		}
		swap_value(a[i], a[right - 1]);//put pivot in place
		quick_sort(a, left, i);
		quick_sort(a, i + 1, right);
	}

	//recursive helper of Csort::merge , sort range [left,right)
	void merge_sort(std::vector<int> &a, std::vector<int> &buffer, size_t left, size_t right)
	{
		size_t middle, i, j, k;

		if (right - left < 2) return;
		middle = left + (right - left) / 2;
		merge_sort(a, buffer, left, middle);
		merge_sort(a, buffer, middle, right);
		i = left;
		j = middle;
		k = left;
		while (i < middle && j < right)
		{
			buffer[k++] = (a[i] <= a[j]) ? a[i++] : a[j++];//stable merge
		}
		while (i < middle) buffer[k++] = a[i++];
		while (j < right) buffer[k++] = a[j++];
		for (k = left; k < right; k++) a[k] = buffer[k];
	}

	//sift down in range [root,count) of a max heap
	void sift_down(std::vector<int> &a, size_t root, size_t count)
	{
		size_t child;

		while (true)
		{
			child = root * 2 + 1;
			if (child >= count) return;
			if (child + 1 < count && a[child] < a[child + 1]) child++;
			if (a[root] >= a[child]) return;
			swap_value(a[root], a[child]);
			root = child;
		}
	}
}

int Csort::my_init(void *p)
{
	this->name = "Csort";
	this->alias = "sort";
	return 0;
}

Csort::Csort()
{
	this->my_init();
}

Csort::~Csort()
{
}

void Csort::insertion(std::vector<int>& a)
{
	size_t i, j;
	int key;

	if (a.size() < 2) return;
	for (i = 1; i < a.size(); i++)
	{
		key = a[i];
		for (j = i; j > 0 && a[j - 1] > key; j--)
		{
			a[j] = a[j - 1];
		}
		a[j] = key;
	}
}

void Csort::selection(std::vector<int>& a)
{
	size_t i, j, min_index;

	if (a.size() < 2) return;
	for (i = 0; i + 1 < a.size(); i++)
	{
		min_index = i;
		for (j = i + 1; j < a.size(); j++)
		{
			if (a[j] < a[min_index]) min_index = j;
		}
		if (min_index != i) swap_value(a[i], a[min_index]);
	}
}

void Csort::bubble(std::vector<int>& a)
{
	size_t i, j, n = a.size();
	bool swapped;

	if (n < 2) return;
	for (i = 0; i + 1 < n; i++)
	{
		swapped = false;
		for (j = 0; j + 1 < n - i; j++)
		{
			if (a[j] > a[j + 1])
			{
				swap_value(a[j], a[j + 1]);
				swapped = true;
			}
		}
		if (!swapped) break;//already sorted
	}
}

void Csort::shell(std::vector<int>& a)
{
	size_t n = a.size(), gap, i, j;
	int key;

	if (n < 2) return;
	for (gap = n / 2; gap > 0; gap /= 2)
	{
		for (i = gap; i < n; i++)
		{
			key = a[i];
			for (j = i; j >= gap && a[j - gap] > key; j -= gap)
			{
				a[j] = a[j - gap];
			}
			a[j] = key;
		}
	}
}

void Csort::quick(std::vector<int>& a)
{
	if (a.size() < 2) return;
	quick_sort(a, 0, a.size());
}

void Csort::merge(std::vector<int>& a)
{
	std::vector<int> buffer;

	if (a.size() < 2) return;
	buffer.resize(a.size());
	merge_sort(a, buffer, 0, a.size());
}

void Csort::heap(std::vector<int>& a)
{
	size_t i, end, n = a.size();

	if (n < 2) return;
	for (i = n / 2; i > 0; i--) sift_down(a, i - 1, n);//build max heap
	for (end = n; end > 1; end--)
	{
		swap_value(a[0], a[end - 1]);
		sift_down(a, 0, end - 1);
	}
}

void Csort::counting(std::vector<int>& a, int max_value)
{
	size_t i, k, value;
	int index;

	if (a.size() < 2 || max_value < 0) return;

	std::vector<size_t> count((size_t)max_value + 1, 0);
	for (i = 0; i < a.size(); i++)
	{
		index = a[i] < 0 ? 0 : a[i];//negative value is treated as 0
		if (index > max_value) index = max_value;//keep the bucket in range
		count[(size_t)index]++;
	}

	k = 0;
	for (value = 0; value <= (size_t)max_value; value++)
	{
		for (i = 0; i < count[value]; i++) a[k++] = (int)value;
	}
}

bool Csort::is_sorted(const std::vector<int>& a)
{
	size_t i;

	for (i = 0; i + 1 < a.size(); i++)
	{
		if (a[i] > a[i + 1]) return false;
	}
	return true;
}

#ifndef SORT_TEST
#define SORT_TEST 0//1
#endif

#if SORT_TEST
#include "all/all_h_include.h"
int main(int argc,char*argv[]){ WHERE_I; return 0; }
#endif
